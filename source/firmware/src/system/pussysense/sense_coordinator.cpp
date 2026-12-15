#include "sense_coordinator.h"
#ifdef PUSSYSENSE_HOST_TEST
#include "sense_platform_stub.h"
#else
#include "../../ui/ui_wifi_bridge.h"
#include "../../bsp/config.h"
#include <Arduino.h>
#include <WiFi.h>
#include <BLEDevice.h>
#include "../ble_owner.h"
static int pkSenseOwner;
static pkble::Lease pkSenseLease=0;
#include <esp_gap_ble_api.h>
#include <freertos/queue.h>
#include <IRrecv.h>
#include <IRutils.h>
#endif
#include <atomic>
#include <new>
#include <cstring>
namespace PussySense {
namespace {
Coordinator* owner=nullptr;
constexpr unsigned MaxFrame=768;
struct Raw { uint32_t at; uint16_t size; uint8_t medium,channel,address[6],addressType; int8_t rssi; uint8_t data[MaxFrame]; WifiRxMetadata metadata{}; };
static_assert(sizeof(Raw)<=800,"WiFi queue item exceeds approved metadata budget");
portMUX_TYPE mux=portMUX_INITIALIZER_UNLOCKED;
QueueHandle_t queue=nullptr;
bool acceptWifi=false,acceptBle=false;
std::atomic<uint32_t> lost{0},oversized{0};
struct BeaconRx { uint32_t received,dropped; };
BeaconRx beaconRx[15]{};
uint32_t channelDrops[15]{};
std::atomic<int> bleState{0}; // 0 stopped, 1 starting, 2 scanning, 3 stopping, -1 failed
std::atomic<int> params{0};
std::atomic<uint32_t> bleStarted{0},bleStopped{0};
void push(const Raw& r,bool beacon=false){portENTER_CRITICAL(&mux);
    if(queue&&((r.medium==1&&acceptWifi)||(r.medium==2&&acceptBle))){
        auto* rx=beacon&&r.channel&&r.channel<15?&beaconRx[r.channel]:nullptr;
        if(rx&&rx->received!=UINT32_MAX)++rx->received;
        if(xQueueSend(queue,&r,0)!=pdTRUE){
            ++lost;
            if(r.medium==1&&r.channel&&r.channel<15&&channelDrops[r.channel]!=UINT32_MAX)++channelDrops[r.channel];
            if(rx&&rx->dropped!=UINT32_MAX)++rx->dropped;
        }
    }
    portEXIT_CRITICAL(&mux);
}
void wifiCallback(void* data,wifi_promiscuous_pkt_type_t type){
    if(type!=WIFI_PKT_MGMT||!data)return;
    auto* p=static_cast<wifi_promiscuous_pkt_t*>(data);
    if(p->rx_ctrl.rx_state!=0)return;
    size_t n=p->rx_ctrl.sig_len;if(n<4)return;n-=4; // ESP-IDF sig_len includes FCS.
    unsigned sub=p->payload[0]>>4;if(sub!=8&&sub!=5&&sub!=4&&sub!=10&&sub!=12)return;
    if(n>MaxFrame){++oversized;return;}
    Raw r{};r.medium=1;r.at=millis();r.channel=p->rx_ctrl.channel;r.rssi=p->rx_ctrl.rssi;r.size=n;
#ifndef PUSSYSENSE_HOST_TEST
    r.metadata.valid=true;r.metadata.timestampUs=p->rx_ctrl.timestamp;
    r.metadata.noiseFloor=p->rx_ctrl.noise_floor;r.metadata.rate=p->rx_ctrl.rate;
    r.metadata.sigMode=p->rx_ctrl.sig_mode;r.metadata.mcs=p->rx_ctrl.mcs;
    r.metadata.secondary=p->rx_ctrl.secondary_channel;
    r.metadata.flags=(p->rx_ctrl.cwb?1:0)|(p->rx_ctrl.sgi?2:0)|(p->rx_ctrl.aggregation?4:0);
#endif
    std::memcpy(r.data,p->payload,n);push(r,sub==8);
}
void gap(esp_gap_ble_cb_event_t event,esp_ble_gap_cb_param_t* p){
    if(!p)return;
    if(event==ESP_GAP_BLE_SCAN_PARAM_SET_COMPLETE_EVT)params=p->scan_param_cmpl.status==ESP_BT_STATUS_SUCCESS?1:-1;
    if(event==ESP_GAP_BLE_SCAN_START_COMPLETE_EVT&&bleState==1){
        if(p->scan_start_cmpl.status==ESP_BT_STATUS_SUCCESS){bleStarted=millis();bleState=2;}else bleState=-1;
    }
    if(event==ESP_GAP_BLE_SCAN_STOP_COMPLETE_EVT&&bleState==3){bleStopped=millis();bleState=p->scan_stop_cmpl.status==ESP_BT_STATUS_SUCCESS?0:-1;}
    if(event!=ESP_GAP_BLE_SCAN_RESULT_EVT||p->scan_rst.search_evt!=ESP_GAP_SEARCH_INQ_RES_EVT)return;
    size_t n=p->scan_rst.adv_data_len;if(n>31){++oversized;return;}
    Raw r{};r.medium=2;r.at=millis();r.rssi=p->scan_rst.rssi;r.size=n;r.addressType=p->scan_rst.ble_addr_type;
    std::memcpy(r.address,p->scan_rst.bda,6);std::memcpy(r.data,p->scan_rst.ble_adv,n);push(r);
}
void gates(bool wifi,bool ble){portENTER_CRITICAL(&mux);acceptWifi=wifi;acceptBle=ble;portEXIT_CRITICAL(&mux);}
}
uint32_t Coordinator::drops()const{return lostTotal+(owned?lost.load():0);}
uint32_t Coordinator::truncated()const{return oversizedTotal+(owned?oversized.load():0);}
const char* Coordinator::listening()const{
    if(failure[0])return "Receiver error";
    if(!active)return owned?"Paused":"Ready";
    switch(phase){case Phase::Wifi:return "Wi-Fi + IR";case Phase::Ble:return "BLE + IR";
        case Phase::Quiet:return "IR / radio rest";default:return "IR / radio switching";}
}
void Coordinator::fail(const char* msg){snprintf(failure,sizeof(failure),"%s",msg);stop();}
bool Coordinator::start(){
    if(active)return true;
    failure[0]=0;
    if(!owned){
        bool promiscuous=false;esp_wifi_get_promiscuous(&promiscuous);
        oldMode=WiFi.getMode();
        if((owner&&owner!=this)||promiscuous||BLEDevice::getInitialized()||ui_wifi_bridge_radio_busy()||oldMode==WIFI_MODE_AP||oldMode==WIFI_MODE_APSTA){
            snprintf(failure,sizeof(failure),"Radio busy. Finish Wi-Fi/BLE activity first.");return false;
        }
        QueueHandle_t q=xQueueCreate(24,sizeof(Raw));if(!q){snprintf(failure,sizeof(failure),"Not enough queue memory");return false;}
        portENTER_CRITICAL(&mux);queue=q;std::memset(beaconRx,0,sizeof(beaconRx));std::memset(channelDrops,0,sizeof(channelDrops));portEXIT_CRITICAL(&mux);owned=true;owner=this;lost=0;oversized=0;
        restoreConnection=WiFi.isConnected();oldAuto=WiFi.getAutoReconnect();
        esp_wifi_get_ps(&oldPS);esp_wifi_get_channel(&oldChannel,&oldSecondary);esp_wifi_get_promiscuous_filter(&oldFilter);
        WiFi.setAutoReconnect(false);wifiOwned=true;
        if(!WiFi.mode(WIFI_STA)){fail("Wi-Fi initialization failed");return false;}
        WiFi.disconnect(false,false);
        // NULL mode keeps the receiver driver running without a station/AP interface.
        if(esp_wifi_set_mode(WIFI_MODE_NULL)!=ESP_OK){fail("Cannot enter receive-only mode");return false;}
        wifi_country_t country{};
        if(esp_wifi_get_country(&country)==ESP_OK&&country.schan>=1&&country.schan+country.nchan<=15){firstCh=country.schan;lastCh=country.schan+country.nchan-1;}
        // ESP32-S3 coexistence aborts BLE enable when Wi-Fi modem sleep is disabled.
        if(esp_wifi_set_ps(WIFI_PS_MIN_MODEM)!=ESP_OK){fail("Wi-Fi coexistence setup failed");return false;}
        if(!wifiOnly)ir=new(std::nothrow) IRrecv(HAL_PIN_IR_RX,512,50,true);
        irAvailable=ir!=nullptr;
    }
    if(!bleOwned&&!wifiOnly){
#ifdef PUSSYSENSE_HOST_TEST
        BLEDevice::init("");bleOwned=BLEDevice::getInitialized();
#else
        pkSenseLease=pkble::begin(&pkSenseOwner,"PussyKit");bleOwned=pkSenseLease!=0;
#endif
        if(!bleOwned){fail("BLE initialization failed");return false;}
        params=0;bleState=0;BLEDevice::setCustomGapHandler(gap);
        esp_ble_scan_params_t cfg{};cfg.scan_type=BLE_SCAN_TYPE_PASSIVE;cfg.own_addr_type=BLE_ADDR_TYPE_PUBLIC;
        cfg.scan_filter_policy=BLE_SCAN_FILTER_ALLOW_ALL;cfg.scan_interval=0x50;cfg.scan_window=0x50;cfg.scan_duplicate=BLE_SCAN_DUPLICATE_DISABLE;
        if(esp_ble_gap_set_scan_params(&cfg)!=ESP_OK){fail("BLE scan setup failed");return false;}
    }
    if(bleState==1||bleState==3){snprintf(failure,sizeof(failure),"Receiver still stopping; retry");return false;}
    if(ir)ir->enableIRIn();
    active=true;ch=firstCh;return wifiOn(millis());
}
bool Coordinator::wifiOn(uint32_t now){
    accountAt=now;
    const Entry* e=model.find(focusId);
    if(e&&e->obs.medium==Medium::Ble){phase=Phase::StartBle;phaseAt=now;return true;}
    if(e&&e->obs.medium==Medium::Ir){phase=Phase::Quiet;phaseAt=accountAt=now;return true;}
    if(e&&e->obs.medium==Medium::Wifi)ch=e->obs.channel;
    wifi_promiscuous_filter_t filter{};filter.filter_mask=WIFI_PROMIS_FILTER_MASK_MGMT;
    if(esp_wifi_set_promiscuous_filter(&filter)!=ESP_OK||esp_wifi_set_promiscuous_rx_cb(wifiCallback)!=ESP_OK||
        esp_wifi_set_channel(ch,WIFI_SECOND_CHAN_NONE)!=ESP_OK||esp_wifi_set_promiscuous(true)!=ESP_OK){fail("Wi-Fi receiver start failed");return false;}
    gates(true,false);phase=Phase::Wifi;phaseAt=hopAt=accountAt=now;
    beaconListenAt=millis();beaconListening=true;model.noteBeaconChannel(ch,beaconListenAt,true);
    return true;
}
void Coordinator::beaconCoverage(uint32_t now,uint32_t tickPause){
    if(!beaconListening)return;
    model.noteBeaconDwell(ch,now-beaconListenAt,tickPause);
    beaconListenAt=now;
}
void Coordinator::endBeaconDwell(){
    if(!beaconListening)return;
    const auto now=millis();
    beaconCoverage(now,0);
    model.noteBeaconChannel(ch,now,false);
    beaconListening=false;
}
bool Coordinator::hop(uint8_t next,uint32_t now){
    endBeaconDwell();
    ch=next;hopAt=now;
    if(esp_wifi_set_channel(ch,WIFI_SECOND_CHAN_NONE)!=ESP_OK){fail("Channel switch failed");return false;}
    beaconListenAt=millis();beaconListening=true;model.noteBeaconChannel(ch,beaconListenAt,true);
    return true;
}
bool Coordinator::wifiOff(){endBeaconDwell();gates(false,false);return esp_wifi_set_promiscuous(false)==ESP_OK;}
void Coordinator::receiveDropTotals(uint32_t (&totals)[15])const{
    portENTER_CRITICAL(&mux);std::memcpy(totals,channelDrops,sizeof(channelDrops));portEXIT_CRITICAL(&mux);
}
void Coordinator::drain(){
    Raw r{};for(unsigned i=0;queue&&i<24&&xQueueReceive(queue,&r,0)==pdTRUE;++i){
        if(r.medium==1&&frameObserver)frameObserver(frameContext,r.data,r.size,r.at,r.channel,r.rssi);
        Observation o;bool ok=r.medium==1?parseWifi(r.data,r.size,r.channel,r.rssi,r.at,o):parseBle(r.data,r.size,r.address,r.addressType,r.rssi,r.at,o);
        if(ok){Entry* accepted=ingest(o);if(accepted&&r.medium==1&&o.kind==Kind::AP&&wifiDetailsObserver)
            wifiDetailsObserver(wifiDetailsContext,*accepted,r.data,r.size,r.metadata);
        }else ++model.malformed;
    }
    BeaconRx snapshot[15];
    portENTER_CRITICAL(&mux);
    std::memcpy(snapshot,beaconRx,sizeof(snapshot));
    std::memset(beaconRx,0,sizeof(beaconRx));
    portEXIT_CRITICAL(&mux);
    for(uint8_t channel=1;channel<15;++channel)
        if(snapshot[channel].received)model.noteBeaconRx(channel,snapshot[channel].received,snapshot[channel].dropped);
}
void Coordinator::tick(){
    if(!active)return;uint32_t now=millis(),dt=now-accountAt;accountAt=now;
    if(ir)model.account(Medium::Ir,0,dt);
    if(phase==Phase::Wifi)model.account(Medium::Wifi,ch,dt);
    beaconCoverage(now,dt);
    if(phase==Phase::Ble)model.account(Medium::Ble,0,dt);
    drain();
    if(ir){decode_results result;if(ir->decode(&result)){
        if(result.overflow)++oversized;else{Observation o;o.medium=Medium::Ir;o.kind=Kind::Infrared;o.at=now;
            o.protocol=uint16_t(result.decode_type);o.code=result.value;o.bits=result.bits;o.repeat=result.repeat;
            String label=typeToString(result.decode_type);sanitize(o.name,sizeof(o.name),(const uint8_t*)label.c_str(),label.length());ingest(o);
        }ir->resume();
    }}
    model.evaluate(now);
    const uint8_t warning=model.warningChannel;
    model.warningChannel=0;
    const Entry* focused=model.find(focusId);
    if(smartFocus&&!wifiOnly&&phase==Phase::Wifi&&!focused){
        if(!focusUsedThisSweep&&warning==ch){
            autoFocused=focusUsedThisSweep=true;autoFocusAt=now;model.noteFocus(ch,now,true);
        }
        if(autoFocused&&uint32_t(now-autoFocusAt)<1200)return;
    }
    if(autoFocused)model.noteFocus(ch,now,false);
    autoFocused=false;
    if(phase==Phase::Wifi&&now-hopAt>=450){
        if(focused&&focused->obs.medium==Medium::Wifi){hopAt=now;return;}
        if(ch<lastCh&&!focused)hop(ch+1,now);
        else if(wifiOnly)hop(firstCh,now);
        else{if(!wifiOff()){fail("Wi-Fi receiver stop failed");return;}phase=Phase::StartBle;phaseAt=now;}
    }else if(phase==Phase::StartBle){
        if(params<0||bleState<0){fail("BLE setup failed");return;}
        if(params==1&&bleState==0){bleState=1;gates(false,true);if(esp_ble_gap_start_scanning(0)!=ESP_OK){fail("BLE start request failed");return;}}
        if(bleState==2){phase=Phase::Ble;phaseAt=now;accountAt=now;model.account(Medium::Ble,0,now-bleStarted.load());}
        else if(now-phaseAt>2000)fail("BLE start timed out");
    }else if(phase==Phase::Ble&&now-phaseAt>=3000&&!(focused&&focused->obs.medium==Medium::Ble)){
        gates(false,false);bleState=3;if(esp_ble_gap_stop_scanning()!=ESP_OK){fail("BLE stop request failed");return;}
        phase=Phase::StopBle;phaseAt=now;
    }else if(phase==Phase::StopBle){
        if(bleState==0){ // Gap until STOP_COMPLETE is deliberately excluded from useful listening time.
            phase=Phase::Quiet;phaseAt=now;
        }else if(bleState<0||now-phaseAt>2000)fail("BLE stop failed");
    }else if(phase==Phase::Quiet&&!(focused&&focused->obs.medium==Medium::Ir)&&now-phaseAt>=(quiet?2000u:50u)){
        focusUsedThisSweep=false;ch=firstCh;wifiOn(now);
    }
}
void Coordinator::pause(){
    if(!owned)return;
    endBeaconDwell();
    if(active){uint32_t now=millis(),dt=now-accountAt;if(phase==Phase::Wifi)model.account(Medium::Wifi,ch,dt);if(phase==Phase::Ble)model.account(Medium::Ble,0,dt);if(ir)model.account(Medium::Ir,0,dt);}
    if(autoFocused)model.noteFocus(ch,millis(),false);
    autoFocused=focusUsedThisSweep=false;
    active=false;gates(false,false);if(wifiOwned)esp_wifi_set_promiscuous(false);
    // Deinitialize our BLE stack on stop, including a pending start; no delayed callback can restart it.
    if(bleOwned){esp_ble_gap_stop_scanning();BLEDevice::setCustomGapHandler(nullptr);
#ifdef PUSSYSENSE_HOST_TEST
BLEDevice::deinit(false);
#else
pkble::end(pkSenseLease);pkSenseLease=0;
#endif
bleOwned=false;bleState=0;params=0;}
    if(ir)ir->disableIRIn();drain();phase=Phase::Idle;
}
void Coordinator::stop(){
    wifiDetailsObserver=nullptr;wifiDetailsContext=nullptr;
    if(!owned)return;pause();
    if(wifiOwned){esp_wifi_set_promiscuous_rx_cb(nullptr);esp_wifi_set_promiscuous_filter(&oldFilter);
        // Raw NULL capture mode still has a running driver. Arduino skips equal modes.
        // Transition through STA so restoring OFF executes its stop/deinit lifecycle.
        if(oldMode==WIFI_MODE_NULL)WiFi.mode(WIFI_STA);
        WiFi.mode(oldMode);if(oldMode!=WIFI_MODE_NULL){esp_wifi_set_ps(oldPS);esp_wifi_set_channel(oldChannel,oldSecondary);}
        WiFi.setAutoReconnect(oldAuto);if(restoreConnection)ui_wifi_bridge_restore_connection();wifiOwned=false;
    }
    if(ir){delete ir;ir=nullptr;}irAvailable=false;
    portENTER_CRITICAL(&mux);QueueHandle_t q=queue;queue=nullptr;portEXIT_CRITICAL(&mux);if(q)vQueueDelete(q);
    lostTotal+=lost.load();oversizedTotal+=oversized.load();
    owned=false;if(owner==this)owner=nullptr;
}
}

void pussysense_prepare_sleep(){
#ifndef PUSSYSENSE_HOST_TEST
extern void pussysense_alarm_prepare_sleep();pussysense_alarm_prepare_sleep();
#endif
 if(PussySense::owner) PussySense::owner->pause(); }
