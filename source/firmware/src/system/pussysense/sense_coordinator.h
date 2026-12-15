#pragma once
#include "sense_model.h"
#include <esp_wifi.h>
class IRrecv;
namespace PussySense {
struct WifiRxMetadata {
 uint32_t timestampUs=0;
 int8_t noiseFloor=0;
 uint8_t rate=0,sigMode=0,mcs=0,flags=0,secondary=0;
 bool valid=false;
};
static_assert(sizeof(WifiRxMetadata)<=16,"WiFi RX metadata queue budget");
class Coordinator {
public:
    explicit Coordinator(Model& m):model(m){}
    ~Coordinator(){stop();}
    using Observer=void(*)(void*,const Observation&);
    // Foreground tick/drain only. Observer must not retain the reference or reenter scanner.
    void observe(Observer callback,void* context){observer=callback;observerContext=context;}
    using FrameObserver=void(*)(void*,const uint8_t*,size_t,uint32_t,uint8_t,int8_t);
    void observeFrames(FrameObserver callback,void* context){frameObserver=callback;frameContext=context;}
    bool wifiListening()const{return active&&phase==Phase::Wifi;}
    bool bleListening()const{return active&&phase==Phase::Ble;}
    bool start();
    void tick();
    void pause();
    void stop();
    void focus(uint32_t id){focusId=id;}
    bool running() const{return active;}
    bool isOpen() const{return owned;}
    bool quiet=false;
    bool smartFocus=false;
    using WifiDetailsObserver=void(*)(void*,const Entry&,const uint8_t*,size_t,const WifiRxMetadata&);
    void observeWifiDetails(WifiDetailsObserver cb,void* ctx){wifiDetailsObserver=cb;wifiDetailsContext=ctx;}
    bool wifiOnly=false; // Existing passive receiver, no BLE/IR acquisition.
    bool irAvailable=false;
    // All queued Wi-Fi management frames, including non-beacon drops.
    void receiveDropTotals(uint32_t (&totals)[15])const;
    uint32_t drops()const;
    uint32_t truncated()const;
    void resetStatistics(){if(!owned){lostTotal=oversizedTotal=0;}}
    uint8_t channel()const{return ch;}
    const char* listening()const;
    const char* error()const{return failure;}
private:
    enum class Phase { Idle, Wifi, StartBle, Ble, StopBle, Quiet };
    Model& model;
    WifiDetailsObserver wifiDetailsObserver=nullptr;void* wifiDetailsContext=nullptr;
    FrameObserver frameObserver=nullptr;void* frameContext=nullptr;
    Observer observer=nullptr;void* observerContext=nullptr;
    Entry* ingest(const Observation& o){Entry* entry=model.ingest(o);if(observer)observer(observerContext,o);return entry;}
    Phase phase=Phase::Idle;
    bool active=false,owned=false,bleOwned=false,wifiOwned=false,restoreConnection=false;
    bool oldAuto=false;
    wifi_mode_t oldMode=WIFI_MODE_NULL; wifi_ps_type_t oldPS=WIFI_PS_MIN_MODEM;
    uint8_t oldChannel=1,ch=1,firstCh=1,lastCh=11;
    wifi_second_chan_t oldSecondary=WIFI_SECOND_CHAN_NONE;
    wifi_promiscuous_filter_t oldFilter{};
    uint32_t phaseAt=0,hopAt=0,accountAt=0,focusId=0;
    uint32_t autoFocusAt=0;
    uint32_t beaconListenAt=0;
    bool beaconListening=false;
    bool autoFocused=false,focusUsedThisSweep=false;
    uint32_t lostTotal=0,oversizedTotal=0;
    IRrecv* ir=nullptr;
    char failure[80]{};
    void fail(const char* msg);
    bool wifiOn(uint32_t now);
    bool wifiOff();
    bool hop(uint8_t next,uint32_t now);
    void beaconCoverage(uint32_t now,uint32_t tickPause);
    void endBeaconDwell();
    void drain();
};
}

// Main-loop hook: release capture activity before an explicit device sleep.
void pussysense_prepare_sleep();
