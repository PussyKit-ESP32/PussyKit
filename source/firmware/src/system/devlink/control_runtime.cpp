#include "control_runtime.h"
#include "browser_authorization.h"
#include "browser_sas.h"
#include "devlink.h"
#include "../usb_manager.h"
#include "control_policy.h"
#include "remote_input.h"
#include "../input/screenlock_runtime.h"
#include "../settings_bridge.h"
#include "../firmware_update.h"
#include "../usb_msc.h"
#include "../../ui/ui.h"
#include "../../bsp/config.h"
#include <Preferences.h>
#include <WiFi.h>
#include <SD_MMC.h>
#include <esp_system.h>
#include <esp_heap_caps.h>
#include <algorithm>
#include "../../app/snatcher/endpoint_model.h"
#include <esp_bt.h>
#include <mbedtls/base64.h>
#include <mbedtls/md.h>
#include <mbedtls/sha256.h>
#include <mbedtls/platform_util.h>
#include <vector>
namespace pkcontrol { namespace {
bool(*backgroundBusyFn)()=nullptr;
Policy policy;
pkbrowser::SAS browserSas;bool browserSASMode=false,browserSASReady=false;size_t browserKeyBytes=16;
pkbrowser::Authorization browser;bool browserPrivateView=false;
String browserContext;uint32_t browserOwner=0;uint32_t browserOpenedAt=0;bool browserOpened=false;
void cancelBrowser(){if(browser.stage()==pkbrowser::Stage::Prepared)firmware_download_cancel_pending();browser.cancel();browserContext="";browserOwner=0;browserSas.clear();browserSASMode=browserSASReady=false;browserKeyBytes=16;}
Preferences prefs;bool storage=false,devEnabled=false,isPaired=false,mountedBefore=false,connectedBefore=false;
uint32_t pairUntil=0,bootAt=0,epoch=1,treeRevision=1,lastId=0,sessionNumber=0,windowAt=0,windowCount=0;
String bootId,challenge,sessionToken,app="Launcher";int appId=-1;bool renderer=true,contextInput=true;
uint8_t labBssid[6]{};String labOrigin;bool lab=false;
Navigator navigator=nullptr;Catalog catalog=nullptr;AppObserver appObserver=nullptr;AppExport appExport=nullptr;AppCancel appCancel=nullptr;void* appOwner=nullptr;bool networkOwned=false;uint32_t authAt=0;unsigned authCount=0;
lv_obj_t* lastScreen=nullptr;uint32_t lastTreeHash=0;
struct Action {uint32_t id=0,started=0,finished=0,duration=0;uint8_t kind=0,mask=0,down=0,up=0;Stage stage=Stage::Unknown;char error[40]{};};
Action actions[16]{};unsigned actionSlot=0;
struct Nav {bool pending=false;uint32_t id=0,at=0;int appId=-1;char operation[16]{};} pendingNav;
String hex(const uint8_t* b,size_t n){static const char* digits="0123456789abcdef";String s;s.reserve(n*2);for(size_t i=0;i<n;++i){s+=digits[b[i]>>4];s+=digits[b[i]&15];}return s;}
bool unhex(const String& s,uint8_t* out,size_t n){if(s.length()!=n*2)return false;for(size_t i=0;i<n;++i){unsigned v=0;for(unsigned k=0;k<2;++k){char c=s[i*2+k];unsigned d=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:16;if(d==16)return false;v=v*16+d;}out[i]=uint8_t(v);}return true;}
String randomHex(size_t bytes){uint8_t b[32]{};if(bytes>sizeof(b))return {};esp_fill_random(b,bytes);String result=hex(b,bytes);mbedtls_platform_zeroize(b,sizeof(b));return result;}
String quote(const String& text,size_t limit=256){String s="\"";size_t n=std::min(size_t(text.length()),limit);for(size_t i=0;i<n;++i){unsigned char c=text[i];if(c=='"'||c=='\\'){s+='\\';s+=char(c);}else if(c=='\n')s+="\\n";else if(c=='\r')s+="\\r";else if(c<32){char b[7];snprintf(b,sizeof(b),"\\u%04x",c);s+=b;}else s+=char(c);}return s+'"';}
String encode(const String& s){size_t n=0;std::vector<unsigned char> out((s.length()+2)/3*4+1);if(mbedtls_base64_encode(out.data(),out.size(),&n,reinterpret_cast<const unsigned char*>(s.c_str()),s.length()))return {};return String(reinterpret_cast<const char*>(out.data()));}
bool decode(const String& s,String& out,size_t limit){if(s.length()>(limit+2)/3*4)return false;std::vector<unsigned char> buf(limit+1);size_t n=0;if(mbedtls_base64_decode(buf.data(),limit,&n,reinterpret_cast<const unsigned char*>(s.c_str()),s.length()))return false;for(size_t i=0;i<n;++i)if(!buf[i]||buf[i]<32||buf[i]==127)return false;buf[n]=0;out=String(reinterpret_cast<const char*>(buf.data()));return true;}
bool number(const String& s,uint32_t& n){if(!s.length()||s.length()>9)return false;n=0;for(unsigned i=0;i<s.length();++i){if(s[i]<'0'||s[i]>'9')return false;n=n*10+s[i]-'0';}return true;}
bool integer(const String& s,int& n){uint32_t u=0;if(!number(s,u)||u>1000000)return false;n=int(u);return true;}
String json(const String& s){return "JSON2 "+encode(s);}
String err(const char* code){return String("ERR CONTROL ")+code;}
std::vector<String> split(const String& s){std::vector<String> out;unsigned p=0;while(p<s.length()&&out.size()<12){unsigned e=s.indexOf(' ',p);if(e==unsigned(-1))e=s.length();if(e==p)return {};out.push_back(s.substring(p,e));p=e+1;}if(p<s.length())out.clear();return out;}
String deviceId(){uint64_t m=ESP.getEfuseMac();return hex(reinterpret_cast<const uint8_t*>(&m),6);}
bool auth(const String& nonce,const String& tag){uint8_t key[32]{},provided[32]{},digest[32]{};bool okay=storage&&isPaired&&nonce==challenge&&unhex(tag,provided,32)&&prefs.getBytes("key",key,32)==32;
 if(okay){String message="PKDEV2|"+deviceId()+"|"+bootId+"|"+challenge;auto* info=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);okay=info&&mbedtls_md_hmac(info,key,32,reinterpret_cast<const unsigned char*>(message.c_str()),message.length(),digest)==0;unsigned diff=0;for(unsigned i=0;i<32;++i)diff|=digest[i]^provided[i];okay=okay&&!diff;}
 mbedtls_platform_zeroize(key,sizeof(key));mbedtls_platform_zeroize(provided,sizeof(provided));mbedtls_platform_zeroize(digest,sizeof(digest));challenge=randomHex(16);return okay;}
String browserField(const String& value){return String(value.length())+":"+value;}
String browserMessage(const String& operation,uint32_t seq=0,const String& value=String()){return browserContext+browserField(operation)+browserField(String(seq))+browserField(value);}
String browserTag(const String& message){uint8_t digest[32]{};auto* info=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);if(!info||mbedtls_md_hmac(info,browser.key(),browserKeyBytes,reinterpret_cast<const unsigned char*>(message.c_str()),message.length(),digest))return {};String result=hex(digest,32);mbedtls_platform_zeroize(digest,sizeof digest);return result;}
bool browserProof(const String& message,const String& tag){uint8_t supplied[32]{},actual[32]{};bool okay=unhex(tag,supplied,32)&&unhex(browserTag(message),actual,32);unsigned diff=0;for(unsigned i=0;i<32;++i)diff|=supplied[i]^actual[i];mbedtls_platform_zeroize(supplied,sizeof supplied);mbedtls_platform_zeroize(actual,sizeof actual);return okay&&!diff;}
String browserReply(uint32_t seq,const String& body){return json("{\"payload\":"+quote(encode(body),1800)+",\"tag\":"+quote(browserTag(browserMessage("reply",seq,body)))+"}");}
bool browserSafe(){return devEnabled&&!active()&&!pairWindow()&&downloadIdle()&&!usb_msc_is_active()&&usb_manager_get_active()==USB_MODE_NONE&&!pk_dev_pulse_active();}
Action* find(uint32_t id){if(!id)return nullptr;for(auto& a:actions)if(a.id==id)return &a;return nullptr;}
Action& remember(uint32_t id,uint8_t kind,uint32_t duration=0,uint8_t mask=0){auto& a=actions[actionSlot++%16];a=Action{};a.id=id;a.kind=kind;a.stage=Stage::Queued;a.duration=duration;a.mask=mask;lastId=id;return a;}
const char* stage(Stage s){switch(s){case Stage::Queued:return "QUEUED";case Stage::Running:return "RUNNING";case Stage::Done:return "DONE";case Stage::Cancelled:return "CANCELLED";default:return "UNKNOWN";}}
String receiptJson(const Action& a){return "{\"id\":"+String(a.id)+",\"stage\":"+quote(stage(a.stage))+",\"kind\":"+String(a.kind)+",\"started_ms\":"+String(a.started)+",\"finished_ms\":"+String(a.finished)+",\"down_seen\":"+String(a.down)+",\"up_seen\":"+String(a.up)+",\"error\":"+quote(a.error)+",\"effect\":\"REQUIRES_INDEPENDENT_OBSERVATION\"}";}
bool session(const String& token){return devEnabled&&token==sessionToken&&token.length()==32&&policy.authorized(sessionNumber,millis())&&!PussyKit::screenlock().locked();}
uint32_t treeHash(lv_obj_t* obj,unsigned depth,unsigned& count){if(!obj||depth>8||count++>=256)return 0;lv_area_t a;lv_obj_get_coords(obj,&a);uint32_t h=uint32_t(reinterpret_cast<uintptr_t>(obj))^uint32_t(a.x1*31+a.y1*17+a.x2*7+a.y2)^uint32_t(lv_obj_has_state(obj,LV_STATE_DISABLED));h=h*16777619u+lv_obj_get_child_cnt(obj);h=h*16777619u+uint32_t(lv_obj_has_flag(obj,LV_OBJ_FLAG_HIDDEN));for(unsigned i=0;i<lv_obj_get_child_cnt(obj)&&count<256;++i)h=(h^treeHash(lv_obj_get_child(obj,i),depth+1,count))*16777619u;return h;}
void updateTree(){auto* root=lv_scr_act();unsigned count=0;uint32_t h=treeHash(root,0,count);if(root!=lastScreen||h!=lastTreeHash){lastScreen=root;lastTreeHash=h;++treeRevision;}}
const char* role(lv_obj_t* o){if(lv_obj_check_type(o,&lv_textarea_class))return "textarea";if(lv_obj_check_type(o,&lv_label_class))return "label";if(lv_obj_check_type(o,&lv_btn_class))return "button";if(lv_obj_check_type(o,&lv_slider_class))return "slider";if(lv_obj_check_type(o,&lv_keyboard_class))return "keyboard";return "object";}
lv_obj_t* node(lv_obj_t* obj,unsigned wanted,unsigned& index,unsigned depth){if(!obj||depth>8||index>=256)return nullptr;if(index++==wanted)return obj;for(unsigned i=0;i<lv_obj_get_child_cnt(obj)&&index<256;++i)if(auto* found=node(lv_obj_get_child(obj,i),wanted,index,depth+1))return found;return nullptr;}
void treePage(lv_obj_t* o,unsigned depth,unsigned& index,unsigned skip,unsigned& emitted,String& out){if(!o||depth>8||index>=256||emitted>=8)return;unsigned id=index++;if(id>=skip){if(emitted++)out+=',';lv_area_t area;lv_obj_get_coords(o,&area);String text;bool redacted=lv_obj_check_type(o,&lv_textarea_class);if(lv_obj_check_type(o,&lv_label_class)){auto* parent=lv_obj_get_parent(o);for(unsigned k=0;parent&&k<8;++k,parent=lv_obj_get_parent(parent))if(lv_obj_check_type(parent,&lv_textarea_class)){redacted=true;break;}if(!redacted)text=lv_label_get_text(o);}
 out+="{\"id\":"+String(id)+",\"role\":"+quote(role(o))+",\"text\":"+quote(text,64)+",\"redacted\":"+(redacted?"true":"false")+",\"hidden\":"+(lv_obj_has_flag(o,LV_OBJ_FLAG_HIDDEN)?"true":"false")+",\"disabled\":"+(lv_obj_has_state(o,LV_STATE_DISABLED)?"true":"false")+",\"clickable\":"+(lv_obj_has_flag(o,LV_OBJ_FLAG_CLICKABLE)?"true":"false")+",\"rect\":["+String(area.x1)+","+String(area.y1)+","+String(area.x2)+","+String(area.y2)+"]}";}
 for(unsigned i=0;i<lv_obj_get_child_cnt(o)&&index<256&&emitted<8;++i)treePage(lv_obj_get_child(o,i),depth+1,index,skip,emitted,out);}
String controlStatus(){return "{\"active\":"+String(active()?"true":"false")+",\"lab_bound\":"+(lab?"true":"false")+",\"bssid\":"+quote(lab?hex(labBssid,6):String())+",\"origin\":"+quote(labOrigin)+"}";}
String settings(){return "{\"brightness\":"+String(sys_get_brightness())+",\"volume\":"+String(sys_get_volume())+",\"led\":"+String(sys_get_led())+",\"timeout\":"+String(settings_get_disp_timeout())+",\"key_sound\":"+String(sys_get_key_sound()?1:0)+",\"sleep_mode\":"+String(settings_get_sleep_mode())+",\"wifi_enabled\":"+String(settings_get_wifi_en()?1:0)+",\"ble_enabled\":"+String(settings_get_ble_en()?1:0)+"}";}
bool set(const String& key,int value){if((key=="brightness"&&value>=10&&value<=100)){settings_set_brightness(value);return true;}if(key=="volume"&&value>=0&&value<=100){settings_set_volume(value);return true;}if(key=="led"&&value>=0&&value<=100){settings_set_led_bright(value);return true;}if(key=="timeout"&&value>=0&&value<=3600){settings_set_disp_timeout(value);return true;}if(key=="key_sound"&&value<=1){settings_set_key_sound(value);return true;}if(key=="sleep_mode"&&value<=1){settings_set_sleep_mode(value);return true;}return false;}
}
void backgroundBusy(bool(*fn)()){backgroundBusyFn=fn;}
void initialize(){bootId=randomHex(16);challenge=randomHex(16);bootAt=millis();storage=prefs.begin("pk-control",false);isPaired=storage&&prefs.getBytesLength("key")==32;}
void revoke(){cancelBrowser();firmware_download_cancel_pending();const bool cancelNetwork=networkOwned;policy.cancel(millis());pkremote::clear();sessionToken="";sessionNumber=0;lab=false;labOrigin="";pendingNav.pending=false;if(cancelNetwork&&appCancel)appCancel(appOwner);for(auto& a:actions)if(a.stage==Stage::Queued||a.stage==Stage::Running){a.stage=Stage::Cancelled;a.finished=millis();snprintf(a.error,sizeof(a.error),"SESSION_REVOKED");}}
void deviceEnabled(bool value){devEnabled=value;if(!value){firmware_download_cancel();pairUntil=0;revoke();}}
void link(bool mounted,bool connected){if((mountedBefore&&!mounted)||(connectedBefore&&!connected))revoke();mountedBefore=mounted;connectedBefore=connected;}
void bind(Navigator n,Catalog c){navigator=n;catalog=c;}
void context(const char* name,int id,bool lvgl,bool allowed){if(app!=name||appId!=id){browserPrivateView=false;app=name;appId=id;renderer=lvgl;contextInput=allowed;networkOwned=false;++epoch;updateTree();}else{renderer=lvgl;contextInput=allowed;}}
bool paired(){return isPaired;}
bool pairWindow(){return pairUntil&&int32_t(millis()-pairUntil)<0;}
bool physicalPair(){if(browser.active()||!devEnabled||active()||pkremote::state().id||PussyKit::screenlock().locked())return false;pairUntil=millis()+60000;return true;}
bool active(){return sessionNumber&&policy.authorized(sessionNumber,millis());}
bool inputAllowed(){if(!active()||PussyKit::screenlock().blocked())return false;if(app=="USB Dev")return false;if(app=="PussySnatcher")return lab;return contextInput;}
bool targetAllowed(const uint8_t* bssid,const char* origin){if(!active())return !networkOwned;networkOwned=true;return lab&&!memcmp(bssid,labBssid,6)&&(!origin||!origin[0]||labOrigin==origin);}
void observer(AppObserver fn,AppCancel cancel,void* owner,AppExport exportFn){appExport=exportFn;appObserver=fn;appCancel=cancel;appOwner=owner;if(!owner)networkOwned=false;}
bool downloadIdle(){return (!backgroundBusyFn||!backgroundBusyFn())&&!PussyKit::screenlock().locked()&&!policy.busy()&&!pendingNav.pending&&!networkOwned&&(!appOwner||app=="USB Dev")&&(appId<0||app=="USB Dev");}
bool frameObservable(){return renderer&&!browserPrivateView;}
bool browserActive(){return browser.active();}
void browserCancel(){cancelBrowser();}
bool physicalBrowser(){uint32_t now=millis();if(!browserSafe())return false;if(browser.stage()==pkbrowser::Stage::Confirm)return browser.confirm(now);if(browser.active())return false;if(browserOpened&&uint32_t(now-browserOpenedAt)<2000)return false;browserOpened=true;browserOpenedAt=now;uint8_t random[16];esp_fill_random(random,sizeof random);bool okay=browser.open(now,random);if(okay)browserPrivateView=true;mbedtls_platform_zeroize(random,sizeof random);return okay;}
String browserInfo(){if(!browser.valid(millis()))return "Browser authorization expired.";switch(browser.stage()){case pkbrowser::Stage::Code:case pkbrowser::Stage::Bound:{if(browserSASReady)return "Browser code (6 digits):\n"+String(browserSas.digits())+"\nEnter in your connected browser.\nB cancels.";return "Connect your browser, then choose\nGenerate secure code.\nA six-digit code will appear here.\nB cancels.";}case pkbrowser::Stage::Confirm:return "Restart once into download mode?\nRight / Confirm authorizes (30s).\nB cancels. No firmware write.";default:return "Browser authorized once (30s).\nWaiting for PREPARE / COMMIT.\nB cancels. No firmware write.";}}

String frameIdentity(){return "\"boot_id\":"+quote(bootId)+",\"app_epoch\":"+String(epoch)+",\"app\":"+quote(app)+",\"ui_revision\":"+String(treeRevision);}
void tick(){
 const uint32_t now=millis();if(browser.active()&&(!browser.valid(now)||!browserSafe()))cancelBrowser();auto& input=pkremote::state();if(input.id)if(auto* a=find(input.id)){a->down|=input.downSeen;a->up|=input.upSeen;}
 if(input.physicalOverride){firmware_download_cancel();revoke();return;}
 if(sessionNumber&&!policy.authorized(sessionNumber,now)){revoke();return;}
 if(policy.busy()&&(!contextInput||app=="USB Dev"||(app=="PussySnatcher"&&!lab)||PussyKit::screenlock().locked())){revoke();return;}
 policy.tick(now);updateTree();
 uint32_t runningId=0;for(auto& a:actions)if(a.kind<=2&&a.id){auto r=policy.receipt(a.id);if(r.stage!=Stage::Unknown){a.stage=r.stage;a.started=r.started;a.finished=r.finished;if(r.stage==Stage::Running)runningId=a.id;}}
 if(runningId){auto* a=find(runningId);auto sample=policy.sample();if(input.id!=runningId){input=pkremote::Input{};input.lease=true;input.id=runningId;}input.kind=a->kind;input.mask=sample.buttons;input.originalMask=a->mask;input.touch=sample.touch;input.x=sample.x;input.y=sample.y;input.until=a->started+a->duration;}
 else if(input.id){input.mask=0;input.touch=false;}
 if(pendingNav.pending&&uint32_t(now-pendingNav.at)>=30){auto pending=pendingNav;pendingNav.pending=false;auto* a=find(pending.id);if(!a)return;a->stage=Stage::Running;a->started=now;const char* why="NAVIGATION_UNAVAILABLE";bool okay=navigator&&navigator(pending.operation,pending.appId,&why);a->stage=okay?Stage::Done:Stage::Cancelled;a->finished=millis();if(!okay)snprintf(a->error,sizeof(a->error),"%s",why?why:"NAVIGATION_FAILED");}
}
bool command(const String& request,String& response){
 auto args=split(request);if(args.empty())return false;const String& op=args[0];updateTree();
 if(op=="CAPS"){response=json("{\"protocol\":2,\"usb_download_entry\":1,\"browser_ephemeral_auth\":2,\"browser_sas_auth\":1,\"firmware\":"+quote(PUSSYKIT_FW_VERSION)+",\"device\":"+quote(deviceId())+",\"boot_id\":"+quote(bootId)+",\"challenge\":"+quote(challenge)+",\"paired\":"+(isPaired?"true":"false")+",\"pair_window\":"+(pairWindow()?"true":"false")+",\"control_enabled\":"+(devEnabled?"true":"false")+",\"max_actions\":180,\"max_queue\":8,\"max_lease_ms\":300000,\"width\":320,\"height\":240}");return true;}
 if(op=="DOWNLOAD_STATUS"){response=json("{\"state\":"+quote(firmware_download_status())+"}");return true;}
 if(firmware_download_pending()){response=err("DOWNLOAD_COMMIT_PENDING");return true;}
 if(op=="DOWNLOAD_PREPARE"||op=="DOWNLOAD_COMMIT"){
  if((op=="DOWNLOAD_PREPARE"&&args.size()!=2)||(op=="DOWNLOAD_COMMIT"&&args.size()!=3)||!session(args[1])){response=err("SESSION_REQUIRED");return true;}
  if(op=="DOWNLOAD_PREPARE"){static uint32_t last=0;static bool used=false;uint32_t now=millis();if(used&&uint32_t(now-last)<2000){response=err("RATE_LIMIT");return true;}used=true;last=now;String nonce=randomHex(16);if(!firmware_download_prepare(sessionNumber,nonce.c_str())){response=err(firmware_download_status());return true;}response=json("{\"nonce\":"+quote(nonce)+",\"ttl_ms\":15000,\"boot_id\":"+quote(bootId)+",\"device\":"+quote(deviceId())+"}");return true;}
  if(!firmware_download_commit(sessionNumber,args[2].c_str())){response=err(firmware_download_status());return true;}response=json("{\"scheduled\":true}");return true;
 }
 if(op.startsWith("BROWSER_")||op.startsWith("BROWSER2_")){
  const uint32_t now=millis();if(!browser.valid(now)||!browserSafe()){cancelBrowser();response=err("BROWSER_PHYSICAL_AUTH_REQUIRED");return true;}
  if(op=="BROWSER2_BEGIN"){
   uint8_t cc[32],mh[32],ih[32];if(args.size()!=4||!unhex(args[1],cc,32)||!unhex(args[2],mh,32)||!unhex(args[3],ih,32)||!browser.bind(now)){response=err("BROWSER_INVALID_BEGIN");return true;}
   browserSASMode=true;browserOwner=esp_random();if(!browserOwner)browserOwner=1;
   String base="PKB2"+browserField(deviceId())+browserField(bootId)+browserField("download-once")+browserField(args[2])+browserField(args[3]);
   if(!browserSas.begin(base.c_str(),args[1].c_str(),[](void*,unsigned char* p,size_t n){esp_fill_random(p,n);return 0;})){cancelBrowser();response=err("BROWSER_CRYPTO_FAILED");return true;}
   response=json("{\"device\":"+quote(deviceId())+",\"boot_id\":"+quote(bootId)+",\"server_commit\":"+quote(browserSas.commitment().c_str())+"}");return true;
  }
  if(op=="BROWSER2_REVEAL"){
   if(args.size()!=3||!browserSASMode||browserSASReady||browser.stage()!=pkbrowser::Stage::Bound||!browserSas.reveal(args[1].c_str(),args[2].c_str(),[](void*,unsigned char* p,size_t n){esp_fill_random(p,n);return 0;})){cancelBrowser();response=err("BROWSER_COMMITMENT_REJECTED");return true;}
   browser.replaceKey(browserSas.key());browserSas.forgetKey();browserKeyBytes=32;browserContext=browserSas.context().c_str();browserSASReady=true;
   response=json("{\"device\":"+quote(deviceId())+",\"boot_id\":"+quote(bootId)+",\"server_public\":"+quote(browserSas.publicKey().c_str())+",\"server_nonce\":"+quote(browserSas.nonce().c_str())+",\"proof\":"+quote(browserTag(browserMessage("server")))+"}");return true;
  }
  if(op=="BROWSER_BEGIN"){response=err("BROWSER_SHORT_CODE_PROTOCOL_REQUIRED");return true;}
  if(op=="BROWSER_PROVE"){
   if(args.size()!=2||!browserSASReady||!browser.prove(now,browserProof(browserMessage("client"),args[1]))){response=err("BROWSER_PROOF_REJECTED");return true;}
   response=browserReply(0,"{\"state\":\"PHYSICAL_CONFIRM_REQUIRED\"}");return true;
  }
  uint32_t seq=0;String value=op=="BROWSER_COMMIT"&&args.size()==4?args[2]:String();
  const size_t count=op=="BROWSER_COMMIT"?4:3;
  if(args.size()!=count||!number(args[1],seq)||!browser.message(now,seq,browserProof(browserMessage(op,seq,value),args.back()))){response=err("BROWSER_MESSAGE_REJECTED");return true;}
  if(op=="BROWSER_STATUS"){const char* state=browser.stage()==pkbrowser::Stage::Confirm?"PHYSICAL_CONFIRM_REQUIRED":browser.stage()==pkbrowser::Stage::Prepared?"PREPARED":"AUTHORIZED";response=browserReply(seq,"{\"state\":"+quote(state)+"}");return true;}
  if(op=="BROWSER_CANCEL"){response=browserReply(seq,"{\"cancelled\":true}");cancelBrowser();return true;}
  if(op=="BROWSER_PREPARE"){
   if(browser.stage()!=pkbrowser::Stage::Authorized){response=browserReply(seq,"{\"error\":\"PHYSICAL_CONFIRM_REQUIRED\"}");return true;}
   String nonce=randomHex(16);if(!firmware_download_prepare(browserOwner,nonce.c_str())){response=browserReply(seq,"{\"error\":"+quote(firmware_download_status())+"}");return true;}
   browser.prepare(now);response=browserReply(seq,"{\"nonce\":"+quote(nonce)+",\"ttl_ms\":15000}");return true;
  }
  if(op=="BROWSER_COMMIT"){
   if(!browser.prepared(now)||!firmware_download_commit(browserOwner,value.c_str())){response=browserReply(seq,"{\"error\":"+quote(firmware_download_status())+"}");return true;}
   response=browserReply(seq,"{\"scheduled\":true}");browser.cancel();browserContext="";browserOwner=0;browserSas.clear();browserSASMode=browserSASReady=false;browserKeyBytes=16;return true;
  }
  response=err("BROWSER_COMMAND_DENIED");return true;
 }
 if(op=="PAIR"){if(args.size()!=1||!pairWindow()||!devEnabled){response=err("LOCAL_PAIRING_REQUIRED");return true;}uint8_t key[32]{};esp_fill_random(key,32);bool okay=storage&&prefs.putBytes("key",key,32)==32;String value=okay?hex(key,32):String();mbedtls_platform_zeroize(key,sizeof(key));pairUntil=0;isPaired=okay;revoke();response=okay?json("{\"device\":"+quote(deviceId())+",\"key\":"+quote(value)+"}"):err("KEY_STORAGE_FAILED");return true;}
 if(op=="CLAIM"){if(uint32_t(millis()-authAt)>=60000){authAt=millis();authCount=0;}if(++authCount>12){response=err("AUTH_RATE_LIMIT");return true;}if(args.size()!=3||!devEnabled||PussyKit::screenlock().locked()||!auth(args[1],args[2])){response=err("AUTHENTICATION_FAILED");return true;}revoke();sessionToken=randomHex(16);sessionNumber=esp_random();if(!sessionNumber)sessionNumber=1;policy.grant(sessionNumber,millis(),120000);pkremote::state().lease=true;lastId=0;actionSlot=0;for(auto& a:actions)a=Action{};response=json("{\"session\":"+quote(sessionToken)+",\"lease_ms\":120000,\"boot_id\":"+quote(bootId)+"}");return true;}
 if(op=="RELEASE"){if(args.size()!=2||!session(args[1]))response=err("SESSION_REQUIRED");else{revoke();response=json("{\"released\":true}");}return true;}
 if(op=="INFO2"){bool sd=usb_msc_is_active()==0&&SD_MMC.cardType()!=CARD_NONE;String bssid=WiFi.status()==WL_CONNECTED?WiFi.BSSIDstr():String();response=json("{\"device\":"+quote(deviceId())+",\"firmware\":"+quote(PUSSYKIT_FW_VERSION)+",\"boot_id\":"+quote(bootId)+",\"uptime_ms\":"+String(millis())+",\"reset_reason\":"+String(int(esp_reset_reason()))+",\"internal_free\":"+String(heap_caps_get_free_size(MALLOC_CAP_INTERNAL))+",\"internal_largest\":"+String(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL))+",\"psram_free\":"+String(ESP.getFreePsram())+",\"flash_bytes\":"+String(ESP.getFlashChipSize())+",\"wifi_mode\":"+String(int(WiFi.getMode()))+",\"wifi_connected\":"+(WiFi.status()==WL_CONNECTED?"true":"false")+",\"bssid\":"+quote(bssid)+",\"ip\":"+quote(WiFi.localIP().toString())+",\"ble_controller_state\":"+String(int(esp_bt_controller_get_status()))+",\"sd_available\":"+(sd?"true":"false")+",\"sd_usb_owned\":"+(usb_msc_is_active()?"true":"false")+",\"screen_locked\":"+(PussyKit::screenlock().locked()?"true":"false")+",\"app\":"+quote(app)+",\"app_epoch\":"+String(epoch)+",\"chip_model\":"+quote(ESP.getChipModel())+",\"chip_revision\":"+String(ESP.getChipRevision())+",\"cores\":"+String(ESP.getChipCores())+",\"cpu_mhz\":"+String(ESP.getCpuFreqMHz())+",\"loop_stack_free_words\":"+String(uxTaskGetStackHighWaterMark(nullptr))+",\"control\":"+controlStatus()+",\"settings\":"+settings()+"}");return true;}
 if(op=="APPS2"){response=catalog?json(catalog()):err("CATALOG_UNAVAILABLE");return true;}
 if(op=="APPEXPORT2"){
  uint32_t offset=0;
  if(args.size()!=4||!session(args[1])){response=err("SESSION_REQUIRED");return true;}
  if((args[2]!="json"&&args[2]!="csv")||!number(args[3],offset)||offset>65536){response=err("INVALID_EXPORT_RANGE");return true;}
  String body=appExport?appExport(appOwner,args[2].c_str()):String();
  if(body.isEmpty()||body.length()>65536||offset>body.length()){response=err("EXPORT_UNAVAILABLE_OR_ACTIVE");return true;}
  uint8_t digest[32]{};mbedtls_sha256_ret(reinterpret_cast<const unsigned char*>(body.c_str()),body.length(),digest,0);
  unsigned end=std::min(unsigned(body.length()),unsigned(offset)+512);
  response=json("{\"boot_id\":"+quote(bootId)+",\"size\":"+String(body.length())+",\"offset\":"+String(offset)+",\"sha256\":"+quote(hex(digest,32))+",\"chunk\":"+quote(encode(body.substring(offset,end)),700)+"}");return true;
 }
 if(op=="APPSTATE2"){response=json(appObserver?appObserver(appOwner):"{\"supported\":false}");return true;}
 if(op=="OBSERVE"){uint32_t skip=0;if(args.size()!=2||!number(args[1],skip)||skip>=256){response=err("INVALID_PAGE");return true;}String items;unsigned index=0,emitted=0;if(frameObservable())treePage(lv_scr_act(),0,index,skip,emitted,items);response=json("{\"boot_id\":"+quote(bootId)+",\"app\":"+quote(app)+",\"app_id\":"+String(appId)+",\"app_epoch\":"+String(epoch)+",\"ui_revision\":"+String(treeRevision)+",\"renderer\":"+quote(frameObservable()?"LVGL":"PRIVATE_OR_DIRECT_VIEW")+",\"input_allowed\":"+(contextInput?"true":"false")+",\"offset\":"+String(skip)+",\"next\":"+(emitted==8&&index<256?String(skip+emitted):String("null"))+",\"nodes\":["+items+"]}");return true;}
 if(op=="TEXTCHECK"){
  uint32_t wanted=0;uint8_t expected[32]{},actual[32]{};if(args.size()!=3||!number(args[1],wanted)||!unhex(args[2],expected,32)){response=err("INVALID_TEXT_CHECK");return true;}unsigned index=0;auto* o=node(lv_scr_act(),wanted,index,0);if(!renderer||!o||!lv_obj_check_type(o,&lv_textarea_class)||lv_textarea_get_password_mode(o)){response=err("TEXTAREA_UNAVAILABLE");return true;}const char* value=lv_textarea_get_text(o);size_t size=strlen(value);if(size>256){response=err("TEXT_CHECK_LIMIT");return true;}mbedtls_sha256_ret(reinterpret_cast<const unsigned char*>(value),size,actual,0);unsigned diff=0;for(unsigned i=0;i<32;++i)diff|=actual[i]^expected[i];response=json("{\"boot_id\":"+quote(bootId)+",\"app_epoch\":"+String(epoch)+",\"node\":"+String(wanted)+",\"matches\":"+(diff?"false":"true")+"}");mbedtls_platform_zeroize(actual,sizeof(actual));return true;
 }
 if(op=="RECEIPT"){uint32_t id=0;if(args.size()!=2||!number(args[1],id)){response=err("INVALID_ID");return true;}auto* a=find(id);response=a?json(receiptJson(*a)):err("RECEIPT_NOT_RETAINED");return true;}
 if(op!="CTRL")return false;
 if(args.size()<5||!session(args[1])){response=err("SESSION_REQUIRED");return true;}
 uint32_t id=0;if(!number(args[2],id)||!id){response=err("INVALID_ID");return true;}if(auto* prior=find(id)){response=json(receiptJson(*prior));return true;}if(id<=lastId){response=err("STALE_ACTION_ID");return true;}
 uint32_t now=millis();if(uint32_t(now-windowAt)>=60000){windowAt=now;windowCount=0;}if(windowCount>=180){response=err("RATE_LIMIT");return true;}
 const String& verb=args[3];uint32_t revision=0;if(!number(args[4],revision)||revision!=treeRevision){response=err("STALE_UI");return true;}
 if(verb=="LAB"){if(policy.busy()||pendingNav.pending){response=err("BUSY");return true;}
  String origin;uint8_t bssid[6]{};if(args.size()!=7||!unhex(args[5],bssid,6)||!decode(args[6],origin,80)||!([](const String& value){PussySnatcher::LabUrl u;return u.parse(std::string(value.c_str())+"/")&&u.origin()==value.c_str();})(origin)){response=err("INVALID_LAB_SCOPE");return true;}
  memcpy(labBssid,bssid,6);labOrigin=origin;lab=true;auto& a=remember(id,3);a.stage=Stage::Done;a.started=a.finished=now;++windowCount;response=json(receiptJson(a));return true;
 }
 if(verb=="NAV"){
  int target=-1;if(args.size()<6||args.size()>7||pendingNav.pending||policy.busy()){response=err("BUSY_OR_INVALID_NAV");return true;}if(args[5]!="HOME"&&args[5]!="APPS"&&args[5]!="SETTINGS"&&args[5]!="OPEN"){response=err("NAVIGATION_DENIED");return true;}if(args[5]=="OPEN"&&(args.size()!=7||!integer(args[6],target))){response=err("INVALID_APP_ID");return true;}
  auto& a=remember(id,3);pendingNav.pending=true;pendingNav.id=id;pendingNav.at=now;pendingNav.appId=target;snprintf(pendingNav.operation,sizeof(pendingNav.operation),"%s",args[5].c_str());++windowCount;response=json(receiptJson(a));return true;
 }
 if(verb=="SET"){if(policy.busy()||pendingNav.pending){response=err("BUSY");return true;}
  int value=0;if(args.size()!=7||!integer(args[6],value)||!set(args[5],value)){response=err("SETTING_DENIED");return true;}auto& a=remember(id,3);a.stage=Stage::Done;a.started=a.finished=now;++windowCount;response=json(receiptJson(a));return true;
 }
 if(pendingNav.pending){response=err("BUSY");return true;}
 if(!inputAllowed()){response=err("INPUT_CONTEXT_DENIED");return true;}
 if(verb=="TEXT"){
  uint32_t wanted=0;String value;if(args.size()!=7||!number(args[5],wanted)||!decode(args[6],value,80)){response=err("INVALID_TEXT");return true;}unsigned index=0;auto* o=node(lv_scr_act(),wanted,index,0);if(policy.busy()){response=err("BUSY");return true;}bool hidden=false;for(auto* parent=o;parent;parent=lv_obj_get_parent(parent))hidden|=lv_obj_has_flag(parent,LV_OBJ_FLAG_HIDDEN);if(hidden||!o||!lv_obj_check_type(o,&lv_textarea_class)||lv_textarea_get_password_mode(o)||lv_obj_has_flag(o,LV_OBJ_FLAG_HIDDEN)||lv_obj_has_state(o,LV_STATE_DISABLED)){response=err("TEXTAREA_UNAVAILABLE");return true;}lv_textarea_set_text(o,value.c_str());auto& a=remember(id,3);a.stage=Stage::Done;a.started=a.finished=now;++windowCount;response=json(receiptJson(a));return true;
 }
 Result result=Result::Invalid;uint32_t duration=0;uint8_t kind=0,mask=0;
 if(verb=="TOUCH"&&args.size()==10){int x,y,ex,ey;if(integer(args[5],x)&&integer(args[6],y)&&integer(args[7],ex)&&integer(args[8],ey)&&number(args[9],duration)){result=policy.touch(sessionNumber,id,x,y,ex,ey,duration,now);kind=2;}}
 if(verb=="BUTTON"&&args.size()==7){uint32_t bits=0;if(number(args[5],bits)&&(bits==1||bits==2||bits==4||bits==8||bits==16||bits==32)&&number(args[6],duration)){mask=uint8_t(bits);result=policy.button(sessionNumber,id,mask,duration,now);kind=1;}}
 if(result!=Result::Ok){response=err(result==Result::Full?"QUEUE_FULL":result==Result::Limit?"ACTION_LIMIT":"INVALID_ACTION");return true;}auto& a=remember(id,kind,duration,mask);++windowCount;response=json(receiptJson(a));return true;
}
}
