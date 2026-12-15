// PussyKit's bounded HID transport. No per-app server task or heap-owned HID objects.
// Existing input semantics only; motion/UI/script execution stay in their apps.
#include "ble_hid.h"
#include "ble_owner.h"
#include "hid_reports.h"
#ifdef PK_HID_TRANSPORT_HOST_TEST
#include "ble_hid_sdk.h"
#else
#include <Arduino.h>
#include <BLEDevice.h>
#include <esp_gap_ble_api.h>
#include <esp_gatts_api.h>
#endif
#include <atomic>
#include <cstring>
namespace pkble {
namespace {
constexpr uint16_t AppId=0x650;
constexpr unsigned Count=11,Input=6,Cccd=7;
const uint8_t keyboardMap[]={
 0x05,1,0x09,6,0xa1,1,0x85,1,0x05,7,0x19,0xe0,0x29,0xe7,
 0x15,0,0x25,1,0x75,1,0x95,8,0x81,2,0x75,8,0x95,1,0x81,1,
 0x19,0,0x29,0x65,0x15,0,0x25,0x65,0x75,8,0x95,6,0x81,0,0xc0};
const uint8_t mouseMap[]={
 0x05,1,0x09,2,0xa1,1,0x09,1,0xa1,0,0x05,9,0x19,1,0x29,5,
 0x15,0,0x25,1,0x75,1,0x95,5,0x81,2,0x75,3,0x95,1,0x81,1,
 0x05,1,0x09,0x30,0x09,0x31,0x09,0x38,0x15,0x81,0x25,0x7f,
 0x75,8,0x95,3,0x81,6,0x05,0x0c,0x0a,0x38,2,0x95,1,0x81,6,0xc0,0xc0};
std::atomic<Lease> lease{0};std::atomic<HidKind> kind{HidKind::Keyboard};
std::atomic<unsigned> interfaceId{ESP_GATT_IF_NONE},connection{0};
std::atomic<bool> failed{false},initialized{false};uint32_t started=0;
pk_hid::LinkState state;pk_hid::KeyboardReport keys;
portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
uint16_t handles[Count]={};uint8_t report[8]={},subscription[2]={},reference[2]={1,1};
uint8_t peer[6]={};
uint8_t info[]={0x11,1,0,2},control=0,readProperty=ESP_GATT_CHAR_PROP_BIT_READ;
uint8_t inputProperty=ESP_GATT_CHAR_PROP_BIT_READ|ESP_GATT_CHAR_PROP_BIT_NOTIFY,writeProperty=ESP_GATT_CHAR_PROP_BIT_WRITE_NR;
uint16_t primary=ESP_GATT_UUID_PRI_SERVICE,characteristic=ESP_GATT_UUID_CHAR_DECLARE,service=0x1812;
uint16_t mapUuid=0x2a4b,infoUuid=0x2a4a,inputUuid=0x2a4d,cccdUuid=0x2902,referenceUuid=0x2908,controlUuid=0x2a4c;
esp_gatts_attr_db_t attributes[Count],batteryAttributes[4],deviceAttributes[5];
uint16_t batteryService=0x180f,batteryUuid=0x2a19,deviceService=0x180a,manufacturerUuid=0x2a29,pnpUuid=0x2a50;
// Preserve the legacy HID-profile identity and static compatibility battery
// value. This is not a measurement of the MeowKit battery or a new sensor.
uint8_t battery=100,batterySubscription[2]={},pnp[]={2,2,0xe5,0x11,0xa1,0x10,2};
char manufacturer[]="PussyKit";uint16_t serviceHandles[3]={};std::atomic<unsigned> servicesStarted{0};
esp_ble_adv_params_t advertising={0x30,0x60,ADV_TYPE_IND,BLE_ADDR_TYPE_PUBLIC,{0},BLE_ADDR_TYPE_PUBLIC,ADV_CHNL_ALL,ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY};
bool owned(){return owns(lease.load());}
void attr(unsigned i,uint16_t* uuid,unsigned permission,unsigned capacity,unsigned length,const void* value,esp_gatts_attr_db_t* db=attributes){
 db[i]={};db[i].attr_control.auto_rsp=ESP_GATT_AUTO_RSP;
 db[i].att_desc.uuid_length=ESP_UUID_LEN_16;db[i].att_desc.uuid_p=reinterpret_cast<uint8_t*>(uuid);
 db[i].att_desc.perm=permission;db[i].att_desc.max_length=capacity;db[i].att_desc.length=length;
 db[i].att_desc.value=const_cast<uint8_t*>(static_cast<const uint8_t*>(value));
}
void buildAttributes(){
 servicesStarted=0;std::memset(serviceHandles,0,sizeof(serviceHandles));
 bool keyboard=kind.load()==HidKind::Keyboard;info[3]=keyboard?1:2;
 pnp[1]=keyboard?0xac:2;pnp[2]=keyboard?5:0xe5;pnp[3]=keyboard?0x0a:0x11;pnp[4]=keyboard?0x82:0xa1;const auto* map=keyboard?keyboardMap:mouseMap;unsigned mapSize=keyboard?sizeof(keyboardMap):sizeof(mouseMap);
 std::memset(report,0,sizeof(report));std::memset(subscription,0,sizeof(subscription));reference[0]=keyboard?1:0;control=0;
 attr(0,&primary,ESP_GATT_PERM_READ,2,2,&service);
 attr(1,&characteristic,ESP_GATT_PERM_READ,1,1,&readProperty);attr(2,&mapUuid,ESP_GATT_PERM_READ,mapSize,mapSize,map);
 attr(3,&characteristic,ESP_GATT_PERM_READ,1,1,&readProperty);attr(4,&infoUuid,ESP_GATT_PERM_READ,4,4,info);
 attr(5,&characteristic,ESP_GATT_PERM_READ,1,1,&inputProperty);attr(6,&inputUuid,ESP_GATT_PERM_READ_ENCRYPTED,8,keyboard?8:5,report);
 attr(7,&cccdUuid,ESP_GATT_PERM_READ_ENCRYPTED|ESP_GATT_PERM_WRITE_ENCRYPTED,2,2,subscription);attr(8,&referenceUuid,ESP_GATT_PERM_READ_ENCRYPTED,2,2,reference);
 attr(9,&characteristic,ESP_GATT_PERM_READ,1,1,&writeProperty);attr(10,&controlUuid,ESP_GATT_PERM_WRITE_ENCRYPTED,1,1,&control);
 std::memset(batterySubscription,0,sizeof(batterySubscription));
 attr(0,&primary,ESP_GATT_PERM_READ,2,2,&batteryService,batteryAttributes);
 attr(1,&characteristic,ESP_GATT_PERM_READ,1,1,&inputProperty,batteryAttributes);
 attr(2,&batteryUuid,ESP_GATT_PERM_READ,1,1,&battery,batteryAttributes);
 attr(3,&cccdUuid,ESP_GATT_PERM_READ|ESP_GATT_PERM_WRITE,2,2,batterySubscription,batteryAttributes);
 attr(0,&primary,ESP_GATT_PERM_READ,2,2,&deviceService,deviceAttributes);
 attr(1,&characteristic,ESP_GATT_PERM_READ,1,1,&readProperty,deviceAttributes);
 attr(2,&manufacturerUuid,ESP_GATT_PERM_READ,sizeof(manufacturer)-1,sizeof(manufacturer)-1,manufacturer,deviceAttributes);
 attr(3,&characteristic,ESP_GATT_PERM_READ,1,1,&readProperty,deviceAttributes);
 attr(4,&pnpUuid,ESP_GATT_PERM_READ,sizeof(pnp),sizeof(pnp),pnp,deviceAttributes);
}
void gap(esp_gap_ble_cb_event_t event,esp_ble_gap_cb_param_t* p){
 if(!owned())return;
 if(event==ESP_GAP_BLE_ADV_DATA_RAW_SET_COMPLETE_EVT){
  if(p->adv_data_raw_cmpl.status!=ESP_BT_STATUS_SUCCESS||esp_ble_gap_start_advertising(&advertising)!=ESP_OK)failed=true;
 }else if(event==ESP_GAP_BLE_ADV_START_COMPLETE_EVT){
  if(p->adv_start_cmpl.status!=ESP_BT_STATUS_SUCCESS)failed=true;else initialized=true;
 }else if(event==ESP_GAP_BLE_AUTH_CMPL_EVT){
  portENTER_CRITICAL(&lock);if(state.linked&&!std::memcmp(peer,p->ble_security.auth_cmpl.bd_addr,6))state.secure=p->ble_security.auth_cmpl.success;portEXIT_CRITICAL(&lock);
 }else if(event==ESP_GAP_BLE_SEC_REQ_EVT){
  portENTER_CRITICAL(&lock);bool match=state.linked&&!std::memcmp(peer,p->ble_security.ble_req.bd_addr,6);portEXIT_CRITICAL(&lock);
  esp_ble_gap_security_rsp(p->ble_security.ble_req.bd_addr,match);
 }
}
void gatts(esp_gatts_cb_event_t event,esp_gatt_if_t iface,esp_ble_gatts_cb_param_t* p){
 if(!owned())return;
 if(event==ESP_GATTS_REG_EVT){
  if(p->reg.app_id!=AppId)return;
  if(p->reg.status!=ESP_GATT_OK){failed=true;return;}interfaceId=iface;
  if(esp_ble_gatts_create_attr_tab(attributes,iface,Count,0)!=ESP_OK||
     esp_ble_gatts_create_attr_tab(batteryAttributes,iface,4,1)!=ESP_OK||
     esp_ble_gatts_create_attr_tab(deviceAttributes,iface,5,2)!=ESP_OK)failed=true;return;
 }
 if(iface!=interfaceId.load())return;
 if(event==ESP_GATTS_CREAT_ATTR_TAB_EVT){
  unsigned id=p->add_attr_tab.svc_inst_id;unsigned expected=id==0?Count:id==1?4:5;
  if(id>2||p->add_attr_tab.status!=ESP_GATT_OK||p->add_attr_tab.num_handle!=expected){failed=true;return;}
  if(id==0)std::memcpy(handles,p->add_attr_tab.handles,sizeof(handles));
  serviceHandles[id]=p->add_attr_tab.handles[0];if(esp_ble_gatts_start_service(serviceHandles[id])!=ESP_OK)failed=true;
 }else if(event==ESP_GATTS_START_EVT){
  if(p->start.status!=ESP_GATT_OK){failed=true;return;}
  unsigned id=0;while(id<3&&serviceHandles[id]!=p->start.service_handle)++id;if(id==3)return;
  unsigned bit=1u<<id,previous=servicesStarted.fetch_or(bit);if((previous&bit)||((previous|bit)!=7))return;
  const char* name=kind.load()==HidKind::Keyboard?"PussyKit BadUSB":"PussyKit AirMouse";
  uint8_t data[31]={2,1,6,3,3,0x12,0x18};size_t n=std::strlen(name);data[7]=uint8_t(n+1);data[8]=9;std::memcpy(data+9,name,n);
  if(esp_ble_gap_config_adv_data_raw(data,n+9)!=ESP_OK)failed=true;
 }else if(event==ESP_GATTS_CONNECT_EVT){
  portENTER_CRITICAL(&lock);bool occupied=state.linked;if(!occupied){state.connect();keys.clear();std::memcpy(peer,p->connect.remote_bda,6);connection=p->connect.conn_id;}portEXIT_CRITICAL(&lock);
  if(occupied){esp_ble_gap_disconnect(p->connect.remote_bda);return;}
  if(esp_ble_set_encryption(p->connect.remote_bda,ESP_BLE_SEC_ENCRYPT)!=ESP_OK)failed=true;
 }else if(event==ESP_GATTS_DISCONNECT_EVT){
  if(p->disconnect.conn_id!=connection.load())return;
  portENTER_CRITICAL(&lock);state.disconnect();keys.clear();portEXIT_CRITICAL(&lock);
  if(esp_ble_gap_start_advertising(&advertising)!=ESP_OK)failed=true;
 }else if(event==ESP_GATTS_WRITE_EVT){
  if(p->write.conn_id!=connection.load())return;
  portENTER_CRITICAL(&lock);
  if(p->write.handle==handles[Cccd]&&p->write.len==2)state.subscribed=p->write.value[0]==1&&p->write.value[1]==0;
  if(p->write.handle==handles[10]&&p->write.len==1)state.suspended=p->write.value[0]==0;
  portEXIT_CRITICAL(&lock);
 }else if(event==ESP_GATTS_CONGEST_EVT&&p->congest.conn_id==connection.load()){portENTER_CRITICAL(&lock);state.congested=p->congest.congested;portEXIT_CRITICAL(&lock);}
}
bool ready(){portENTER_CRITICAL(&lock);bool result=state.ready();portEXIT_CRITICAL(&lock);return owned()&&result;}
void send(const uint8_t* bytes,unsigned size){
 if(!ready())return;auto iface=esp_gatt_if_t(interfaceId.load());
 esp_ble_gatts_set_attr_value(handles[Input],size,bytes);
 esp_ble_gatts_send_indicate(iface,connection.load(),handles[Input],size,const_cast<uint8_t*>(bytes),false);
}
}
bool hidBegin(HidKind requested){
 if(owned())return kind.load()==requested;
 kind=requested;failed=false;initialized=false;started=millis();interfaceId=ESP_GATT_IF_NONE;
 Lease next=begin(&state,requested==HidKind::Keyboard?"PussyKit BadUSB":"PussyKit AirMouse");if(!next)return false;
 lease=next;portENTER_CRITICAL(&lock);state.open();keys.clear();portEXIT_CRITICAL(&lock);buildAttributes();
 BLEDevice::setCustomGapHandler(gap);BLEDevice::setCustomGattsHandler(gatts);
 esp_ble_auth_req_t auth=ESP_LE_AUTH_BOND;uint8_t capabilities=ESP_IO_CAP_NONE;
 if(esp_ble_gap_set_security_param(ESP_BLE_SM_AUTHEN_REQ_MODE,&auth,sizeof(auth))!=ESP_OK||
    esp_ble_gap_set_security_param(ESP_BLE_SM_IOCAP_MODE,&capabilities,sizeof(capabilities))!=ESP_OK||
    esp_ble_gatts_app_register(AppId)!=ESP_OK){hidEnd(requested);return false;}
 return true;
}
void hidEnd(HidKind requested){
 if(kind.load()!=requested)return;
 if(ready()){if(requested==HidKind::Keyboard)keysClear();else{uint8_t zero[5]={};send(zero,5);}}
 portENTER_CRITICAL(&lock);state.close();keys.clear();portEXIT_CRITICAL(&lock);
 Lease old=lease.exchange(0);if(owns(old)){if(interfaceId.load()!=ESP_GATT_IF_NONE)esp_ble_gatts_app_unregister(esp_gatt_if_t(interfaceId.load()));end(old);}
 interfaceId=ESP_GATT_IF_NONE;
}
bool hidReady(HidKind requested){
 if(kind.load()!=requested)return false;
 if(owned()&&(failed.load()||(!initialized.load()&&uint32_t(millis()-started)>5000))){hidEnd(requested);return false;}
 return ready();
}
void keyPress(uint8_t c){if(kind.load()!=HidKind::Keyboard)return;uint8_t data[8];portENTER_CRITICAL(&lock);bool ok=keys.press(c);std::memcpy(data,keys.bytes.data(),8);portEXIT_CRITICAL(&lock);if(ok)send(data,8);}
void keyRelease(uint8_t c){if(kind.load()!=HidKind::Keyboard)return;uint8_t data[8];portENTER_CRITICAL(&lock);keys.release(c);std::memcpy(data,keys.bytes.data(),8);portEXIT_CRITICAL(&lock);send(data,8);}
void keysClear(){uint8_t data[8]={};portENTER_CRITICAL(&lock);keys.clear();portEXIT_CRITICAL(&lock);if(kind.load()==HidKind::Keyboard)send(data,8);}
void mouseReport(uint8_t buttons,int8_t x,int8_t y,int8_t wheel,int8_t pan){if(kind.load()!=HidKind::Mouse)return;uint8_t data[]={uint8_t(buttons&31),uint8_t(x),uint8_t(y),uint8_t(wheel),uint8_t(pan)};send(data,5);}
}
