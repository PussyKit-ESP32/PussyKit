#include "snatcher_app.h"
#include "lab_protocol.h"
#include "lab_transport.h"
#include "lab_registry.h"
#include "lab_export.h"
#include "quotes.h"
#include "gateway_inspection.h"
#include "../../system/pussysense/sense_coordinator.h"
#include "../../system/input/screenlock_runtime.h"
#ifndef PUSSYSNATCHER_HOST_TEST
#include <Preferences.h>
#include "../../system/devlink/control_runtime.h"
#include <SD_MMC.h>
#include <esp_heap_caps.h>
#include <nvs.h>
#include <esp_err.h>
#include "../../system/recon/sd_ownership.h"
#include "../../system/usb_msc.h"
#endif
#include <new>
#include <cstring>
#include <cstdio>
using namespace PussySnatcher;
namespace MOONCAKE::APPS {
struct SnatcherApp::State:CounterStorage {
 Preferences prefs;bool storage=false,fatal=false,stopped=false;Ledger ledger{*this};
 PussySense::Model model;PussySense::Coordinator scanner{model};Screen screen;
 Target cache[Ledger::Capacity]{};unsigned count=0,selected=0,quoteIndex=0;
 uint8_t rawNames[Ledger::Capacity][32]{},rawLengths[Ledger::Capacity]{};
 LabRegistry registry;LabEndpoint target{};bool savedSelection=false;int savedIndex=-1;
 LabUrl endpoint,inspectionUrl,transactionUrl;bool configured=false,inspecting=false,radioHeld=false,connected=false,waiting=false,formMode=false,refresh=false,refreshDone=false,primaryStarted=false;
 LabForms forms;LabForm activeForm;LabCookies cookies;LabTransport transport;LabRun run;
 std::string method,body,lastQuote="SNIFF SNIFF... I SMELL A PORTAL",lastMessage="Select your own open homelab AP.",saveStatus="NOT_ATTEMPTED",assessment="Risk UNKNOWN: no HTTP evidence.",lastForm="UNKNOWN";
 unsigned requestedCount=10,requestedInterval=1000;uint32_t preparationAt=0;bool preparing=false;
 unsigned operationRedirects=0;uint32_t connectionAt=0,refreshed=0,reviewAt=0,pinnedIp=0,runCounter=0;bool resultSaved=true;
 std::vector<std::string> visited;std::string pendingId,inspectionTrace;
#ifndef PUSSYSNATCHER_HOST_TEST
 wifi_config_t previousConfig{};bool configSaved=false,ram=false;
#endif
 int read(unsigned slot,uint8_t*p,size_t n)override{if(!storage)return -1;const char*k=slot?"v2b":"v2a";if(!prefs.isKey(k))return 0;if(prefs.getBytesLength(k)!=n)return -1;return prefs.getBytes(k,p,n)==n?int(n):-1;}
 bool write(unsigned slot,const uint8_t*p,size_t n)override{return storage&&prefs.putBytes(slot?"v2b":"v2a",p,n)==n;}
 void event(const std::string& message){lastMessage=message;lastQuote=text(quoteIndex++);for(unsigned i=2;i;--i)memcpy(screen.activity[i],screen.activity[i-1],160);snprintf(screen.activity[0],160,"%.95s | %.60s",message.c_str(),lastQuote.c_str());}
 // Registry blobs are 5280 bytes each. Keep their workspaces off loopTask's stack.
 struct RegistryBuffers {
  LabRegistry* first=nullptr;LabRegistry* second=nullptr;
  explicit RegistryBuffers(bool pair=false){first=new(std::nothrow)LabRegistry;if(pair&&first)second=new(std::nothrow)LabRegistry;}
  ~RegistryBuffers(){delete second;delete first;}
  RegistryBuffers(const RegistryBuffers&)=delete;RegistryBuffers& operator=(const RegistryBuffers&)=delete;
 };
 bool loadRegistry(){
  RegistryBuffers work;
  if(!work.first){fatal=stopped=true;lastMessage="REGISTRY OOM";return false;}
  bool found=false,present=false;
  for(const char* key:{"labreg0","labreg1"}){
   present|=prefs.isKey(key);
   if(prefs.getBytesLength(key)!=sizeof(LabRegistry)||prefs.getBytes(key,work.first,sizeof(LabRegistry))!=sizeof(LabRegistry)||!work.first->valid())continue;
   if(!found||work.first->revision>registry.revision){registry=*work.first;found=true;}
  }
  for(const char* key:{"labv3a","labv3b"}){
   auto n=prefs.getBytesLength(key);present|=prefs.isKey(key);if(n<13||n>sizeof(LabRegistry))continue;
   std::vector<uint8_t> wire(n);if(prefs.getBytes(key,wire.data(),n)!=n||!work.first->unpack(wire))continue;
   if(!found||work.first->revision>registry.revision){registry=*work.first;found=true;}
  }
  if(!found&&present)event("REGISTRY_CORRUPT: saved links unavailable; existing data retained");
  return true;
 }
 bool storeRegistry(const LabEndpoint& value){
  RegistryBuffers work(true);
  if(!work.first||!work.second){event("ENDPOINT_MEMORY_UNAVAILABLE");return false;}
  auto& candidate=*work.first;candidate=registry;
  if(!candidate.add(value)){event("ENDPOINT_REGISTRY_FULL_OR_INVALID");return false;}
  if(candidate.revision==UINT32_MAX){event("ENDPOINT_STORAGE_FAILED: revision exhausted");return false;}
  candidate.seal();const char* key=candidate.revision%2?"labv3b":"labv3a";auto wire=candidate.pack();
  if(!storage){event("ENDPOINT_STORAGE_NOT_OPEN");return false;}
#ifdef PUSSYSNATCHER_HOST_TEST
  if(prefs.putBytes(key,wire.data(),wire.size())!=wire.size()){event("ENDPOINT_STORAGE_WRITE_FAILED");return false;}
#else
  nvs_handle_t handle;esp_err_t rc=nvs_open("pk-snatcher",NVS_READWRITE,&handle);
  if(rc!=ESP_OK){event(std::string("ENDPOINT_STORAGE_OPEN: ")+esp_err_to_name(rc));return false;}
  rc=nvs_set_blob(handle,key,wire.data(),wire.size());bool setOkay=rc==ESP_OK;if(setOkay)rc=nvs_commit(handle);nvs_close(handle);
  if(rc!=ESP_OK){event(std::string(setOkay?"ENDPOINT_STORAGE_COMMIT: ":"ENDPOINT_STORAGE_SET_BLOB: ")+esp_err_to_name(rc));return false;}
#endif
  std::vector<uint8_t> verified(wire.size());
  if(prefs.getBytes(key,verified.data(),verified.size())!=verified.size()){event("ENDPOINT_STORAGE_READBACK_FAILED");return false;}
  if(verified!=wire||!work.second->unpack(verified)){event("ENDPOINT_STORAGE_VERIFY_FAILED");return false;}
  registry=candidate;return true;
 }
 static void observed(void* context,const PussySense::Observation& o){static_cast<State*>(context)->observe(o);}
 static void frame(void* context,const uint8_t* p,size_t n,uint32_t,uint8_t,int8_t){auto&s=*static_cast<State*>(context);if(s.stopped||n<36||(p[0]>>4!=8&&p[0]>>4!=5))return;unsigned i=0;while(i<s.count&&memcmp(s.cache[i].address,p+16,6))++i;if(i>=Ledger::Capacity)return;
  for(size_t pos=36;pos+2<=n;){auto tag=p[pos++],length=p[pos++];if(length>n-pos)return;if(tag==0&&length<=32){memcpy(s.rawNames[i],p+pos,length);s.rawLengths[i]=length;return;}pos+=length;}}
 void observe(const PussySense::Observation& o){if(stopped||fatal||o.medium!=PussySense::Medium::Wifi||o.kind!=PussySense::Kind::AP)return;unsigned i=0;while(i<count&&memcmp(cache[i].address,o.address,6))++i;
  if(!Ledger::openAP(o)){if(i<count)cache[i].open=false;return;}auto seen=ledger.observe(o);if(seen==Seen::Full||seen==Seen::StorageError||i>=Ledger::Capacity){fatal=true;event(seen==Seen::Full?"Unique target storage full":"Counter storage error");return;}
  if(i==count)++count;auto&t=cache[i];t.open=true;memcpy(t.address,o.address,6);memcpy(t.name,o.name,33);t.channel=o.channel;t.rssi=o.rssi;t.last=o.at;
  if(seen==Seen::Added)event(std::string("Found: ")+t.name+" | "+deviceHint(t.name)+" (suggestion only)");}
 void choose(unsigned index){if(radioHeld)restore();cookies=LabCookies{};savedSelection=false;savedIndex=-1;selected=index;configured=false;formMode=false;preparing=false;lastForm="UNKNOWN";forms=LabForms{};screen.confirmAction=screen.confirmInspect=false;if(index>=count)return;auto&t=cache[index];target=LabEndpoint{};memcpy(target.bssid,t.address,6);target.channel=t.channel;
  if(rawLengths[index]){target.ssidLength=rawLengths[index];memcpy(target.ssid,rawNames[index],target.ssidLength);}else{target.ssidLength=uint8_t(strlen(t.name));memcpy(target.ssid,t.name,target.ssidLength);}
  snprintf(target.device,sizeof(target.device),"%s",deviceHint(t.name));
  for(unsigned i=0;i<registry.count;++i)if(!memcmp(registry.entries[i].bssid,target.bssid,6)){event("Saved endpoint match: choose SAVED to confirm selection");return;}
  event(std::string("Selected authorized lab: ")+target.device+" (identity suggestion only)");}
 bool ready()const{return target.ssidLength&&configured&&endpoint.scheme=="http"&&!fatal;}
 void restore(){preparing=false;transport.cancel();transport.request.clear();transport.response.reset();body.clear();visited.clear();waiting=false;
#ifndef PUSSYSNATCHER_HOST_TEST
  if(ram){esp_wifi_disconnect();bool ok=configSaved&&esp_wifi_set_config(WIFI_IF_STA,&previousConfig)==ESP_OK;ok=(esp_wifi_set_storage(WIFI_STORAGE_FLASH)==ESP_OK)&&ok;ram=false;if(!ok)event("WIFI_CONFIG_RESTORE_FAILED");}
#endif
  if(radioHeld||scanner.isOpen())scanner.stop();radioHeld=connected=false;stopped=true;}
 bool connectTarget(){
#ifndef PUSSYSNATCHER_HOST_TEST
  if(!pkcontrol::targetAllowed(target.bssid,configured?endpoint.origin().c_str():nullptr)){event("USB_TARGET_SCOPE_DENIED");return false;}
#endif
  if(!target.ssidLength){event("TARGET_NOT_SELECTED");return false;}
  if(radioHeld&&connected)return true;
  if(!scanner.isOpen()&&!scanner.start()){event(std::string("RADIO_BUSY: ")+scanner.error());return false;}
  scanner.pause();stopped=true;radioHeld=true;connectionAt=millis();
#ifndef PUSSYSNATCHER_HOST_TEST
  if(esp_wifi_set_mode(WIFI_MODE_STA)!=ESP_OK||esp_wifi_get_config(WIFI_IF_STA,&previousConfig)!=ESP_OK){event("STATION_CONFIG_UNAVAILABLE");restore();return false;}configSaved=true;
  if(esp_wifi_set_storage(WIFI_STORAGE_RAM)!=ESP_OK){event("TEMPORARY_CONFIG_UNAVAILABLE");restore();return false;}ram=true;
  wifi_config_t value{};memcpy(value.sta.ssid,target.ssid,target.ssidLength);value.sta.bssid_set=true;memcpy(value.sta.bssid,target.bssid,6);value.sta.channel=target.channel;value.sta.threshold.authmode=WIFI_AUTH_OPEN;
  if(esp_wifi_set_config(WIFI_IF_STA,&value)!=ESP_OK||esp_wifi_connect()!=ESP_OK){event("WIFI_CONNECT_FAILED");restore();return false;}
#else
  connected=true;
#endif
  return true;
 }
 bool association(){
#ifdef PUSSYSNATCHER_HOST_TEST
  return snatcherTestLink;
#else
  wifi_ap_record_t ap{};if(WiFi.status()!=WL_CONNECTED||esp_wifi_sta_get_ap_info(&ap)!=ESP_OK||!uint32_t(WiFi.localIP()))return false;
  if(memcmp(ap.bssid,target.bssid,6)||ap.authmode!=WIFI_AUTH_OPEN){if(run.active())run.fail("TARGET_CHANGED");event("TARGET_CHANGED");return false;}return true;
#endif
 }
 bool request(const LabUrl& url,const std::string& verb,const std::string& data,bool isRefresh){
#ifndef PUSSYSNATCHER_HOST_TEST
  if(!pkcontrol::targetAllowed(target.bssid,url.origin().c_str())){if(run.active())run.fail("USB_TARGET_SCOPE_DENIED");event("USB_TARGET_SCOPE_DENIED");return false;}
#endif
  if(run.active()){if(!run.allowed(millis())||!run.binding.sameOrigin(url)){run.fail("REDIRECT_OUT_OF_SCOPE");return false;}if(run.transactions>=50){run.fail("TRAFFIC_LIMIT");return false;}++run.transactions;}
  transactionUrl=url;method=verb;body=data;refresh=isRefresh;waiting=false;
  const auto signature=verb+" "+url.str();if(std::find(visited.begin(),visited.end(),signature)!=visited.end()){if(run.active())run.fail("REDIRECT_LOOP");event("REDIRECT_LOOP");return false;}visited.push_back(signature);
  if(!transport.start(url,verb,data,cookies.header(url,millis()),millis(),pinnedIp,run.active()?65536-run.sent:65536,run.active()?524288-run.received:524288)){if(run.active())run.fail(transport.error);event(transport.error);return false;}
  if(run.active()){auto&a=run.attempts[run.index];++a.transactions;a.hops.push_back({verb,safeUrl(url),{},0,millis(),0,isRefresh});if(!isRefresh&&!primaryStarted){primaryStarted=true;run.lastPrimaryAt=millis();a.started=millis();a.number=run.index+1;a.method=verb;a.destination=safeUrl(url);}}
  return true;
 }
 void collectBytes(){if(resultSaved||run.index>=run.total)return;auto&a=run.attempts[run.index];if(!refresh&&!transport.request.empty()&&transport.sent==transport.request.size())a.completeSent=true;run.sent+=transport.sent;run.received+=transport.received;a.received+=transport.received;if(!refresh)a.sent+=transport.sent;transport.sent=transport.received=0;}
 void receipt(LabAttempt& a){if(!a.sent||a.receipt)return;auto id=ledger.nextReceipt();if(!id||!ledger.executedAttempt(id,a.error.empty()?Attempt::Succeeded:Attempt::Failed)){fatal=true;run.fail("COUNTER_STORAGE_FAILED");event("COUNTER_STORAGE_FAILED");return;}a.receipt=id;}
 void finishAttempt(const std::string& why={}){if(run.index>=run.total)return;auto&a=run.attempts[run.index];a.error=why;receipt(a);if(!fatal)run.finish(millis(),why);primaryStarted=false;refreshDone=false;waiting=false;operationRedirects=0;visited.clear();if(!why.empty())event(why);else event("HTTP result recorded; server acceptance UNKNOWN");}
 void finishRun(){if(resultSaved)return;transport.cancel();waiting=false;
  if(run.index<run.total&&run.attempts[run.index].number&&!run.attempts[run.index].finished){auto&a=run.attempts[run.index];a.error=run.error;if(!a.hops.empty()){a.hops.back().error=run.error;a.hops.back().duration=millis()-a.hops.back().started;}a.finished=true;a.duration=millis()-a.started;receipt(a);++run.index;}
  restore();screen.live=true;screen.confirmAction=screen.confirmInspect=false;resultSaved=true;saveStatus="SAVING";save();cookies=LabCookies{};for(auto& field:activeForm.fields)if(field.hidden)field.value.clear();forms=LabForms{};event("KITTY IS DONE. FOR NOW...");}
 void stop(const std::string& reason="USER_STOP"){if(run.active()){collectBytes();run.stopAt=millis();run.stop(reason);finishRun();}else{inspecting=false;screen.confirmInspect=screen.confirmAction=false;restore();event("STOPPED");}}
 void save(){
#ifdef PUSSYSNATCHER_HOST_TEST
  saveStatus="SD SAVE FAILED (host: no card)";run.storage=saveStatus;
#else
  if(usb_msc_is_active()){saveStatus=run.storage="SD SAVE FAILED: USB owns card";return;}
  PussyRecon::SDLease lease(this);if(!lease||SD_MMC.cardType()==CARD_NONE){saveStatus=run.storage="SD SAVE FAILED: card absent or busy";return;}
  if(!SD_MMC.exists("/PussySnatcher")&&!SD_MMC.mkdir("/PussySnatcher")){saveStatus=run.storage="SD SAVE FAILED: directory";return;}
  auto store=[&](const char* ext,const std::string& data){return verifiedExport(SD_MMC,"/PussySnatcher/"+run.id+ext,data);};
  bool csv=store(".csv",run.csv());run.storage=csv?"CSV_VERIFIED; JSON_PENDING_COMMIT":"CSV_FAILED; JSON_PENDING_COMMIT";bool json=store(".json",run.json());saveStatus=csv&&json?"CSV + JSON SAVED (readback checked)":csv||json?"SD SAVE FAILED: one format partial":"SD SAVE FAILED";run.storage=saveStatus;
#endif
 }
 void beginInspect(){preparing=true;preparationAt=millis();screen.confirmInspect=false;screen.confirmAction=false;inspecting=true;screen.live=false;operationRedirects=0;visited.clear();pinnedIp=0;cookies=LabCookies{};inspectionTrace.clear();forms=LabForms{};formMode=false;
  if(!connectTarget()){inspecting=false;preparing=false;return;}event("Preparing selected authorized lab portal");waiting=true;}
 void configure(const std::string& value){if(value.size()>255){event("ENDPOINT_URL_LIMIT");return;}LabUrl parsed;if(!parsed.parse(value)){event("ENDPOINT_URL_INVALID");return;}if(parsed.scheme!="http"){event("TLS_ENDPOINT_UNSUPPORTED: use an explicit HTTP lab endpoint");return;}if(!target.ssidLength){event("TARGET_NOT_SELECTED: select AP before linking endpoint");return;}
  auto lowerUrl=lower(value);if(lowerUrl.find("token=")!=lowerUrl.npos||lowerUrl.find("password=")!=lowerUrl.npos||lowerUrl.find("secret=")!=lowerUrl.npos||lowerUrl.find("auth=")!=lowerUrl.npos){event("ENDPOINT_CONTAINS_SECRET: do not persist credentials/tokens");return;}
  LabEndpoint record=target;snprintf(record.url,sizeof(record.url),"%s",value.c_str());target=record;endpoint=parsed;configured=true;formMode=false;screen.confirmAction=false;
  bool saved=storeRegistry(record);if(saved)event("Lab endpoint ready and saved. General POST; form mapping preferred.");else event("Temporary lab endpoint ready; profile save failed: "+lastMessage);}
 void preview(bool repeated){screen.repeated=repeated;screen.live=false;screen.repeatPreview=true;screen.confirmAction=ready();reviewAt=millis();
  if(!ready()){event(configured?"TARGET_UNAVAILABLE":"GENERAL_ENDPOINT_NOT_CONFIGURED: SETUP explicit own lab URL; form inspection is optional");return;}
  runCounter=prefs.getUInt("lab-run",0);if(runCounter==UINT32_MAX||!prefs.putUInt("lab-run",++runCounter)){screen.confirmAction=false;event("SESSION_ID_STORAGE_FAILED");return;}
  char previewId[48];snprintf(previewId,sizeof(previewId),"pk-%08lx-%08lx",(unsigned long)runCounter,(unsigned long)millis());pendingId=previewId;
  std::string fields;if(formMode){std::string payload;if(!activeForm.payload(pendingId,1,payload,&fields)){screen.confirmAction=false;event("MISSING_REQUIRED_FIELD");return;}}
  else fields="user="+LabForm::fictive(0,pendingId,1)+"\nmessage="+LabForm::fictive(3,pendingId,1)+"\n";
  lastMessage="CLAWS OUT! READY TO POUNCE\n"+endpoint.str()+"\n"+(formMode?activeForm.method:"post")+" | "+(formMode?"Form mapping":"Configured general POST")+"\n"+fields+"Requests "+std::to_string(repeated?requestedCount:1)+" | interval "+std::to_string(requestedInterval/1000)+"s | max60s\nFixed PussyKit lab values for every request. Hidden/cookies remain session-only.\nConfirm again: I own or am authorized to test this homelab. STOP cancels.";
 }
 void beginRun(bool repeated){
#ifndef PUSSYSNATCHER_HOST_TEST
  if(!psramFound()||heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM)<196608||heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)<32768){screen.confirmAction=false;event("MEMORY_RESERVE_UNAVAILABLE: requires 192KiB PSRAM and 32KiB internal contiguous reserve");return;}
#endif
  if(!ready()){preview(repeated);return;}if(uint32_t(millis()-reviewAt)>=60000){screen.confirmAction=false;event("CONFIRMATION_EXPIRED");return;}
  if(pendingId.empty()){screen.confirmAction=false;event("PREVIEW_REQUIRED");return;}run.begin(endpoint,pendingId,repeated?requestedCount:1,millis(),requestedInterval);pendingId.clear();
  screen.live=true;screen.repeatPreview=false;screen.confirmAction=false;screen.repeated=repeated;resultSaved=false;saveStatus="NOT_ATTEMPTED";refreshDone=primaryStarted=false;operationRedirects=0;visited.clear();pinnedIp=0;
  if(!connectTarget()){run.fail("WIFI_CONNECT_FAILED");finishRun();return;}event("CATCH THIS HAIRBALL!");}
 void received(){
  auto response=std::move(transport.response); // bounded snapshot; transport is reset only after this method.
  if(!resultSaved){collectBytes();auto& hops=run.attempts[run.index].hops;if(!hops.empty()){auto& hop=hops.back();hop.status=response.status;hop.duration=millis()-hop.started;hop.error=transport.error;}}if(!pinnedIp)pinnedIp=transport.remote;
  if(!transport.error.empty()){if(run.active()){finishAttempt(transport.error);run.fail(transport.error);finishRun();}else{inspecting=false;event(transport.error);restore();}return;}
  uint64_t serverTime=0;for(const auto& h:response.headers)if(h.first=="date")serverTime=httpDate(h.second);
  for(auto& h:response.headers)if(h.first=="set-cookie"&&!cookies.accept(transactionUrl,h.second,millis(),serverTime)){if(run.active())run.fail("COOKIE_LIMIT_SCOPE_OR_EXPIRY");event("COOKIE_LIMIT_SCOPE_OR_EXPIRY");if(!resultSaved)finishRun();else{inspecting=false;restore();}return;}
  if(run.active()&&!refresh){auto&a=run.attempts[run.index];if(!a.firstStatus)a.firstStatus=response.status;a.lastStatus=response.status;}
  if(inspecting)inspectionTrace+=method+" "+safeUrl(transactionUrl)+" -> HTTP "+std::to_string(response.status)+"\n";
  if(response.redirect()&&!response.location.empty()){
   LabUrl next;bool scope=transactionUrl.resolve(response.location,next)&&transactionUrl.sameOrigin(next);if(!scope||operationRedirects>=3){const char*error=scope?"REDIRECT_LIMIT":"REDIRECT_OUT_OF_SCOPE";if(run.active()){finishAttempt(error);run.fail(error);finishRun();}else{inspecting=false;event(error);restore();}return;}
   ++operationRedirects;if(run.active())++run.attempts[run.index].redirects;
   auto verb=method,data=body;if(response.status==303||((response.status==301||response.status==302)&&verb=="post")){verb="get";data.clear();}
   if(!request(next,verb,data,refresh)&&!resultSaved)finishRun();return;
  }
  if(inspecting){inspecting=false;preparing=false;inspectionUrl=transactionUrl;
   if(!response.encoded)forms.parse(response.body,transactionUrl);else{forms=LabForms{};forms.reason="HTTP_CONTENT_ENCODING_UNSUPPORTED";}
   lastForm=forms.status;const auto* supported=forms.supported();if(supported){activeForm=*supported;endpoint=activeForm.action;configured=true;formMode=true;}
   bool login=false;for(auto& f:forms.items)login|=f.password;
   assessment=inspectionRisk(true,true,login?"Yes":"No",targetReason()!=nullptr);
   lastMessage="HTTP "+std::to_string(response.status)+" | "+safeUrl(transactionUrl)+"\nPortal Status: "+(response.status==511?"Detected":"No direct portal indication")+"\nForm "+forms.status+": "+forms.reason+"\nForms found: "+std::to_string(forms.items.size())+" | Cookies in RAM: "+std::to_string(cookies.items.size())+"\n"+assessment+"\nLab confirmation: None\n"+(supported?"Form action ready for preview.":"No supported form. Hold INSPECT for an explicit expert lab endpoint.");
   char resolved[48];const auto* ip=reinterpret_cast<const unsigned char*>(&transport.remote);snprintf(resolved,sizeof(resolved),"%u.%u.%u.%u:%u",ip[0],ip[1],ip[2],ip[3],transactionUrl.port);lastMessage+="\nResolved IPv4: "+std::string(resolved)+"\nResponse Content-Type: "+response.contentType+"\nBody bytes: "+std::to_string(response.body.size())+" | Headers: "+std::to_string(response.headers.size())+"\n"+inspectionTrace;
   for(const auto& form:forms.items){lastMessage+="\n"+form.method+" "+safeUrl(form.action)+" | "+form.reason+"\n";for(const auto& field:form.fields)lastMessage+=field.name+(field.hidden?" [hidden session]":field.required?" [required]":" [optional]")+"\n";}
   event(lastMessage);return;
  }
  if(!run.active())return;
  if(refresh){if(response.encoded){run.fail("SESSION_REFRESH_ENCODING_UNSUPPORTED");finishRun();return;}LabForms updated;updated.parse(response.body,transactionUrl);auto*f=updated.supported();if(!f||!run.binding.sameOrigin(f->action)||safeUrl(f->action)!=safeUrl(run.binding)||f->method!=activeForm.method){run.fail("MISSING_REQUIRED_SESSION_FIELD");finishRun();return;}activeForm=*f;refreshDone=true;visited.clear();waiting=false;return;}
  finishAttempt();if(!run.active())finishRun();
 }
 const char* targetReason()const{for(unsigned j=0;j<count;++j)if(!memcmp(cache[j].address,target.bssid,6))return cache[j].reason;return nullptr;}
 void tick(){auto now=millis();
  if(preparing&&uint32_t(now-preparationAt)>=30000){inspecting=false;restore();event("PREPARATION_DEADLINE");return;}
  if(!stopped&&!radioHeld){scanner.tick();for(unsigned j=0;j<count;++j){cache[j].reason=nullptr;for(unsigned i=0;i<model.count;++i){auto&e=model.entries[i];if(e.obs.kind==PussySense::Kind::AP&&!memcmp(e.obs.address,cache[j].address,6)&&model.recent(e)){if(e.flags&PussySense::KarmaPattern)cache[j].reason="Matched directed replies for multiple names";else if(e.flags&PussySense::Impersonation)cache[j].reason="Same BSSID changed name";else if(e.flags&PussySense::SecurityMismatch)cache[j].reason="Same SSID, different security";}}}if(fatal||!scanner.running()){scanner.stop();stopped=true;}return;}
  if(run.active()&&!run.allowed(now)){collectBytes();finishRun();return;}
  if(!inspecting&&!run.active())return;
  bool associated=association();if(!resultSaved&&!run.active()){collectBytes();finishRun();return;}
  if(!associated){
   if(connected&&run.active()){
    collectBytes();transport.cancel();if(primaryStarted)finishAttempt("WIFI_LOST_SERVER_EFFECT_UNKNOWN");if(!run.active()){finishRun();return;}if(!run.recover()){finishRun();return;}connected=false;connectionAt=now;waiting=true;visited.clear();refreshDone=false;
#ifndef PUSSYSNATCHER_HOST_TEST
    esp_wifi_disconnect();if(esp_wifi_connect()!=ESP_OK){run.fail("WIFI_RECONNECT_FAILED");finishRun();return;}
#endif
    event("RECOVERING: one Wi-Fi recovery for this entire run");
   }
   if(uint32_t(now-connectionAt)>=8000){if(run.active()){run.fail(run.phase==LabRun::Phase::Recovering?"WIFI_RECONNECT_FAILED":"WIFI_CONNECT_TIMEOUT");finishRun();}else{inspecting=false;event("WIFI_CONNECT_TIMEOUT");restore();}}return;
  }
  connected=true;if(run.phase==LabRun::Phase::Recovering)run.phase=LabRun::Phase::Running;
  if(inspecting&&waiting){LabUrl url;if(configured)url=endpoint;else{
#ifndef PUSSYSNATCHER_HOST_TEST
    auto gateway=WiFi.gatewayIP();if(!uint32_t(gateway)){event("GATEWAY_UNAVAILABLE");inspecting=false;restore();return;}url.parse(std::string("http://")+gateway.toString().c_str()+"/");
#else
    url.parse("http://192.168.4.1/");
#endif
   }inspectionUrl=url;waiting=false;if(!request(url,"get",{},false)){inspecting=false;restore();return;}}
  if(run.active()&&!transport.pending&&!transport.done&&run.next(now)){
   if(formMode&&!refreshDone){visited.clear();if(!request(inspectionUrl,"get",{},true)){finishRun();return;}}
   else{std::string data;LabUrl url=run.binding;std::string verb="post";
    if(formMode){url=activeForm.action;verb=activeForm.method;if(!activeForm.payload(run.id,run.index+1,data)){run.fail("MISSING_REQUIRED_FIELD");finishRun();return;}}
    else data="user="+encode(LabForm::fictive(0,run.id,run.index+1))+"&message="+encode(LabForm::fictive(3,run.id,run.index+1));
    visited.clear();if(!request(url,verb,data,false)){finishRun();return;}
   }
  }
  if(transport.pending){transport.tick(millis());if(run.active()&&!refresh&&!transport.request.empty()&&transport.sent==transport.request.size())run.attempts[run.index].completeSent=true;if(run.active()&&run.sent+transport.sent>=65536){run.fail("TX_LIMIT");collectBytes();finishRun();return;}}
  if(transport.done){transport.done=false;received();}
  if(run.active()&&run.received>=524288){run.fail("RX_LIMIT");finishRun();}
 }
 void view(){screen.count=requestedCount;screen.interval=requestedInterval;screen.targets=ledger.targets();screen.attempts=ledger.attempts();screen.scanning=!stopped&&scanner.running();screen.inspecting=inspecting;screen.executing=run.active();screen.error=fatal;
  snprintf(screen.actionState,sizeof(screen.actionState),"%s",screen.live?run.status():ready()?"READY":stopped?"STOPPED":"SCANNING");
  std::string text;
  if(screen.live){text="LIVE ACTIVITY | "+std::string(run.status())+" | "+std::to_string(run.index)+"/"+std::to_string(run.total)+"\n";
   text+="Sent "+std::to_string(run.sentCount())+" | HTTP "+std::to_string(run.responseCount())+"\nFailed "+std::to_string(run.failedCount())+" | timeout "+std::to_string(run.timeoutCount())+"\nProcessed: UNKNOWN\n"+safeUrl(run.binding)+"\n";
   for(unsigned i=0;i<run.total;++i){auto&a=run.attempts[i];if(!a.number)continue;text+="#"+std::to_string(a.number)+" "+a.method+" "+a.state()+" | "+std::to_string(a.firstStatus)+" -> "+std::to_string(a.lastStatus)+" | redirects "+std::to_string(a.redirects)+" | "+std::to_string(a.duration)+"ms | receipt "+std::to_string(a.receipt)+"\n";if(!a.error.empty())text+=a.error+"\n";}

   text+="Server acceptance: UNKNOWN\nStorage: "+saveStatus+"\n"+run.error+"\n"+lastMessage+"\n";
  }else if(screen.confirmAction||screen.repeatPreview||screen.confirmInspect||inspecting)text=lastMessage;
  else{text=std::string("CURRENT TARGET\n")+(target.ssidLength?std::string(target.ssid,target.ssidLength):"Select an open AP")+"\nDevice suggestion: "+target.device+"\n"+(configured?"Endpoint: "+endpoint.str():"GENERAL_ENDPOINT_NOT_CONFIGURED")+"\nForm "+lastForm+" | saved endpoints "+std::to_string(registry.count)+"\n"+assessment+"\n"+lastMessage+"\n";}
  text+="\n"+lastQuote+"\n";for(auto&line:screen.activity)if(line[0])text+=std::string(line)+"\n";
  snprintf(screen.inspection,sizeof(screen.inspection),"%s",text.c_str());
 }
};
void SnatcherApp::onOpen(){previous=lv_scr_act();ui.create();s=new(std::nothrow)State;if(!s){ui.showError("Not enough memory");return;}
#ifndef PUSSYSNATCHER_HOST_TEST
 pkcontrol::observer([](void* owner){auto* state=static_cast<State*>(owner);char bssid[13];for(unsigned i=0;i<6;++i)snprintf(bssid+i*2,3,"%02x",state->target.bssid[i]);std::string out="{\"supported\":true,\"bssid\":"+jsonText(bssid)+",\"endpoint\":"+jsonText(state->configured?safeUrl(state->endpoint):"")+",\"active\":"+(state->run.active()?"true":"false")+",\"inspecting\":"+(state->inspecting?"true":"false")+",\"attempts_finished\":"+std::to_string(state->run.index)+",\"attempts_total\":"+std::to_string(state->run.total)+",\"form_status\":"+jsonText(state->lastForm)+",\"save_status\":"+jsonText(state->saveStatus)+",\"summary\":"+state->run.summaryJson()+",\"run_error\":"+jsonText(state->run.error)+"}";return String(out.c_str());},[](void* owner){static_cast<State*>(owner)->stop("USB_SESSION_REVOKED");},s,[](void* owner,const char* format){auto* state=static_cast<State*>(owner);if(state->run.active()||state->inspecting||state->run.id.empty())return String();return String((!strcmp(format,"csv")?state->run.csv():state->run.json()).c_str());});
#endif
 s->storage=s->prefs.begin("pk-snatcher",false);if(!s->ledger.open()){s->fatal=true;s->event("COUNTER_STORAGE_UNAVAILABLE");s->stopped=true;}else{if(!s->loadRegistry()){ui.showError("Not enough memory for endpoint registry");return;}s->scanner.wifiOnly=true;s->scanner.observe(State::observed,s);s->scanner.observeFrames(State::frame,s);if(!s->scanner.start()){s->stopped=true;s->event(s->scanner.error());}}render();}
void SnatcherApp::render(){if(!s)return;s->view();ui.render(s->screen,s->cache,s->count,millis());}
void SnatcherApp::stop(bool failed){if(s){s->stop(failed?"EXECUTION_ERROR":"USER_STOP");render();}}
void SnatcherApp::onRunning(){if(!s){lv_timer_handler();delay(2);return;}bool allowed=PussyKit::screenlock().actionsAllowed();auto a=dev->button.A.pressed(),b=dev->button.B.pressed(),up=dev->button.Up.pressed(),down=dev->button.Down.pressed();
 if(ui.editing()){if(b)ui.editCancel();else if(allowed){if(up)ui.editMove(-1);if(down)ui.editMove(1);if(a)ui.editActivate();}}
 else if(ui.takeStop()||(b&&allowed)||(!allowed&&(s->run.active()||s->inspecting))){ui.takeAction();s->stop(!allowed?"SCREEN_LOCKED":"USER_STOP");render();lv_timer_handler();delay(2);return;}
 else if(allowed){if(up||down){if(ui.isDetails())ui.focusMove(up?-1:1);else ui.move(up?-1:1);render();}if(a){if(!ui.isDetails()){ui.forceDetails();s->choose(ui.selectedTarget());s->beginInspect();}else ui.focusActivate();}}
 auto action=ui.takeAction();bool busy=s->run.active()||s->inspecting;
 if(action==LabUIAction::Back&&!busy){s->choose(ui.selectedTarget());s->beginInspect();}
 if(action!=LabUIAction::None&&action!=LabUIAction::Back&&allowed&&!busy){
  ui.forceDetails();if(!s->savedSelection&&ui.selectedTarget()<s->count&&(s->selected!=ui.selectedTarget()||!s->target.ssidLength))s->choose(ui.selectedTarget());
  if(action==LabUIAction::Count){s->requestedCount=LabRun::nextCount(s->requestedCount);s->screen.confirmAction=false;}
  else if(action==LabUIAction::Rate){s->requestedInterval=s->requestedInterval==1000?2000:s->requestedInterval==2000?5000:1000;s->screen.confirmAction=false;}
  else if(action==LabUIAction::Targets){s->stop();ui.forceDetails(false);s->screen.live=s->screen.repeatPreview=false;}
  else if(action==LabUIAction::Configure){s->screen.confirmAction=s->screen.repeatPreview=false;ui.edit(s->configured?s->endpoint.str().c_str():"http://");}
  else if(action==LabUIAction::SaveEndpoint)s->configure(ui.edited());
  else if(action==LabUIAction::Saved){if(!s->registry.count)s->event("NO_SAVED_ENDPOINTS: select AP, then SETUP");else{if(s->radioHeld)s->restore();s->cookies=LabCookies{};s->savedIndex=(s->savedIndex+1)%int(s->registry.count);s->target=s->registry.entries[s->savedIndex];s->endpoint.parse(s->target.url);s->savedSelection=true;s->configured=true;s->formMode=false;s->screen.confirmAction=s->screen.repeatPreview=false;s->event("Saved endpoint selected; confirmation required before any request");}}
  else if(action==LabUIAction::Inspect){s->screen.repeatPreview=s->screen.confirmAction=false;if(s->screen.confirmInspect)s->beginInspect();else{s->screen.confirmInspect=true;s->event("Inspect only your own or authorized AP. CONFIRM connects temporarily and fetches HTTP; STOP cancels.");}}
  else if(action==LabUIAction::Repeat||action==LabUIAction::Single){bool repeat=action==LabUIAction::Repeat;if(s->screen.confirmAction&&s->screen.repeated==repeat)s->beginRun(repeat);else s->preview(repeat);}
  render();
 }
 if(!allowed)s->screen.confirmAction=false;
 s->tick();if(uint32_t(millis()-s->refreshed)>=100){s->refreshed=millis();render();}lv_timer_handler();delay(2);
}
void SnatcherApp::onClose(){
#ifndef PUSSYSNATCHER_HOST_TEST
 pkcontrol::observer(nullptr,nullptr,nullptr);
#endif
if(s){s->stop();s->prefs.end();delete s;s=nullptr;}ui.destroy(previous);previous=nullptr;}
bool SnatcherApp::recordActionReceipt(uint64_t id,Attempt outcome){if(!s)return false;bool ok=s->ledger.executedAttempt(id,outcome);if(!ok){s->fatal=true;s->stop("COUNTER_STORAGE_FAILED");}render();return ok;}
#ifdef PUSSYSNATCHER_HOST_TEST
bool SnatcherApp::fixtureInspectedForm(const char* html,const char* gateway){if(!s||!s->count)return false;s->choose(ui.selectedTarget());LabUrl base;base.parse(std::string("http://")+gateway+"/");s->forms.parse(html,base);auto*f=s->forms.supported();s->lastForm=s->forms.status;if(f){s->activeForm=*f;s->endpoint=f->action;s->inspectionUrl=base;s->configured=s->formMode=true;}s->event(s->forms.reason);render();return f;}
bool SnatcherApp::fixtureEndpoint(const char* value){if(!s)return false;s->choose(ui.selectedTarget());s->configure(value);ui.forceDetails();render();return s->ready();}
void SnatcherApp::fixtureResponse(const std::string& raw){if(s&&s->transport.pending){s->transport.fixture(raw);s->tick();render();}}
std::string SnatcherApp::fixtureExport()const{return s?s->run.json():std::string();}
void SnatcherApp::fixtureActionResult(bool ok){if(!s||!s->transport.pending)return;std::string data=ok?"HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n":"HTTP/1.1 500 Lab Error\r\nContent-Length: 0\r\n\r\n";s->transport.fixture(data);s->tick();render();}
#endif
}
