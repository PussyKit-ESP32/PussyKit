#include "pot_runtime.h"
#include "pot_storage.h"
#include "pot_discord.h"
#include "pot_delivery.h"
#include "pot_network_policy.h"
#include "../../bsp/devices.h"
#include "../../bsp/config.h"
#include "../recon/sd_ownership.h"
#include "../pussysense/device_alarm_backend.h"
#include "../power_mgmt.h"
#include "../usb_msc.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <SD_MMC.h>
#include <esp_heap_caps.h>
#include <mbedtls/sha256.h>
#include <atomic>
#include <new>
#include <ctime>
namespace PussyPot {
namespace {
File exportIn,exportOut;bool exportHeld=false;std::string exportTarget,exportLine,exportFormat;bool firstExport=true;uint32_t exportStarted=0,exportBytes=0,exportBudget=0;char exportMessage[112]="No export";
Core*model=nullptr;DEVICES*device=nullptr;Profile profile=Profile::Linux;char custom[25]="Lab device";
bool telnet=true,http=true,background=false,soundOn=true;unsigned soundVolume=50,soundCooldown=30;uint32_t lastSound=0,lastSummary=0;
WiFiServer tn(23),web(80);WiFiClient peers[2];Decoder inputs[2];HttpRequest requests[2];std::string output[2];uint32_t ipBound=0;uint8_t bssid[6]{};bool listeners=false;
PKConfig::Document settings;PKConfig::DeviceStatus loadedConfig=PKConfig::DeviceStatus::Missing;PKConfig::Hook hook=PKConfig::Hook::Missing;char message[96]="Ready",store[64]="RAM only";PussySense::AlarmBackend*alarm=nullptr;
QueueHandle_t outbox=nullptr;TaskHandle_t worker=nullptr;std::atomic<bool> quitting{false},workerDone{true};std::atomic<int> sentState{0};std::atomic<unsigned> notifyDrops{0};uint32_t seenEvent=0;int sdOwner;bool sdHeld=false;uint32_t runBytes=0;uint32_t bootNonce=0;std::string prefix;std::string writes[8];unsigned wh=0,wn=0;bool logFailed=false;unsigned lostRecords=0;
const char*statusNames[]={"Ready","Pending","Sending","Dispatched","Failed","Cancelled"};
DeliveryGate deliveryGate;uint32_t syntheticSeq=0;
struct Note {uint32_t run,event;Kind kind;uint8_t severity;uint32_t session,at,expires,visitors,commands;};
uint32_t ipValue(IPAddress a){return uint32_t(a[0])<<24|uint32_t(a[1])<<16|uint32_t(a[2])<<8|a[3];}
bool enabled(const char*k){return settings.value("PussyPot",k)=="true";}
unsigned integer(const std::string&s,unsigned fallback,unsigned low,unsigned high){if(s.empty()||s.size()>5)return fallback;unsigned n=0;for(char c:s){if(c<'0'||c>'9')return fallback;n=n*10+c-'0';}return n<low||n>high?fallback:n;}
void say(const char*s){snprintf(message,sizeof(message),"%s",s);}
bool privateLan(uint32_t ip){return (ip>>24)==10||(ip>>20)==0xac1||(ip>>16)==0xc0a8;}
void queueRecord(const std::string&s){if(!sdHeld||logFailed)return;if(s.size()>740||wn==8){++lostRecords;return;}writes[(wh+wn)%8]=s;++wn;}
uint32_t crc(const std::string&s){uint32_t n=~0u;for(unsigned char c:s){n^=c;for(int i=0;i<8;++i)n=(n>>1)^(0xedb88320u&uint32_t(-int(n&1)));}return ~n;}
uint64_t usedStorage(){File d=SD_MMC.open("/PussyPot/runs");uint64_t sum=0;unsigned files=0;while(d){File f=d.openNextFile();if(!f)break;sum+=f.size();f.close();if(++files>=256){sum=33554432;break;}}d.close();return sum;}
void releaseExportBuffers(){std::string{}.swap(exportLine);std::string{}.swap(exportTarget);std::string{}.swap(exportFormat);}
void cancelExport(){if(exportHeld){exportIn.close();exportOut.close();PussyRecon::releaseSD(&exportHeld);exportHeld=false;snprintf(exportMessage,sizeof(exportMessage),"Export interrupted; partial retained");}releaseExportBuffers();}
void exportStep(){if(!exportHeld)return;if(usb_msc_is_active()||millis()-exportStarted>60000){cancelExport();return;}unsigned budget=512;bool lineDone=false;while(exportIn.available()&&budget--){int c=exportIn.read();if(c=='\n'){lineDone=true;break;}if(c<0||exportLine.size()>=768){cancelExport();return;}exportLine+=char(c);}
 if(lineDone){std::string payload;if(!readEnvelope(exportLine,payload)){cancelExport();return;}
 std::string row;if(exportFormat=="json")row=(firstExport?"":",")+payload;else if(exportFormat=="csv"){row="record,\"";for(char c:payload){if(c=='"')row+='"';row+=c;}row+="\"\n";}else row=payload+"\n";
 if(!withinReservation(exportBytes,row.size(),exportBudget)||!checkedAppend(exportOut,row,exportBytes)){cancelExport();return;}exportBytes+=row.size();firstExport=false;exportLine.clear();}
 if(!exportIn.available()){if(!exportLine.empty()){cancelExport();return;}bool ok=true;if(exportFormat=="json"){std::string end="]}\n";ok=withinReservation(exportBytes,end.size(),exportBudget)&&checkedAppend(exportOut,end,exportBytes);}exportOut.flush();ok=ok&&!exportOut.getWriteError();exportIn.close();exportOut.close();if(ok)ok=SD_MMC.rename((exportTarget+".partial").c_str(),exportTarget.c_str());PussyRecon::releaseSD(&exportHeld);exportHeld=false;snprintf(exportMessage,sizeof(exportMessage),"%s",ok?exportTarget.c_str():"Export failed; partial retained");releaseExportBuffers();}
}
void flushOne(){if(!sdHeld||!wn||logFailed)return;auto&s=writes[wh];std::string row=envelope(s)+"\n";
 if(row.size()>2097152-runBytes){logFailed=true;snprintf(store,sizeof(store),"Run limit / partial");return;}File f=SD_MMC.open((prefix+".jsonl.partial").c_str(),FILE_APPEND);if(!f||!checkedAppend(f,row,runBytes)){logFailed=true;snprintf(store,sizeof(store),"SD write failure / partial");}else runBytes+=row.size();f.close();s.clear();wh=(wh+1)%8;--wn;
}
void closeLog(){if(!sdHeld)return;for(unsigned i=0;i<8&&wn&&!logFailed;++i)flushOne();bool complete=!logFailed&&!wn&&!lostRecords;if(complete)complete=SD_MMC.rename((prefix+".jsonl.partial").c_str(),(prefix+".jsonl").c_str());PussyRecon::releaseSD(&sdOwner);sdHeld=false;for(auto&s:writes)std::string{}.swap(s);std::string{}.swap(prefix);wn=wh=0;}
void beginLog(){runBytes=lostRecords=0;logFailed=false;wn=wh=0;if(usb_msc_is_active()||SD_MMC.cardType()==CARD_NONE||!PussyRecon::acquireSD(&sdOwner)){snprintf(store,sizeof(store),"RAM only / SD busy or missing");return;}sdHeld=true;
 if(!SD_MMC.exists("/PussyPot"))SD_MMC.mkdir("/PussyPot");if(!SD_MMC.exists("/PussyPot/runs"))SD_MMC.mkdir("/PussyPot/runs");File dir=SD_MMC.open("/PussyPot/runs");uint64_t total=0;unsigned files=0;while(dir){File f=dir.openNextFile();if(!f)break;total+=f.size();f.close();if(++files>=256)break;}dir.close();if(files>=256||total+2097152>33554432){PussyRecon::releaseSD(&sdOwner);sdHeld=false;snprintf(store,sizeof(store),"RAM only / reservation full");return;}
 char path[80];snprintf(path,sizeof(path),"/PussyPot/runs/%08lx",(unsigned long)model->runId());prefix=path;if(SD_MMC.exists((prefix+".jsonl").c_str())||SD_MMC.exists((prefix+".jsonl.partial").c_str())){PussyRecon::releaseSD(&sdOwner);sdHeld=false;snprintf(store,sizeof(store),"RAM only / run ID collision");return;}
 File f=SD_MMC.open((prefix+".jsonl.partial").c_str(),FILE_WRITE);if(!f){PussyRecon::releaseSD(&sdOwner);sdHeld=false;snprintf(store,sizeof(store),"RAM only / file unavailable");return;}f.close();snprintf(store,sizeof(store),"SD recording");queueRecord("{\"type\":\"run\",\"schema\":1,\"firmware\":\""+std::string(PUSSYKIT_FW_VERSION)+"\",\"time_quality\":\"uptime\",\"run\":"+std::to_string(model->runId())+"}");
}
void notify(Kind kind,uint8_t severity,uint32_t sid,uint32_t now,bool test=false,uint32_t eventSeq=0){if(!Discord::canEnqueue(quitting.load(),outbox!=nullptr)||!enabled("discord-enabled")||hook!=PKConfig::Hook::Valid){if(test)say("Configure and enable Discord first");return;}
 unsigned min=settings.value("PussyPot","minimum-severity")=="INFO"?0:settings.value("PussyPot","minimum-severity")=="ALERT"?2:1;
 if(!test){unsigned mask=integer(settings.value("PussyPot","event-triggers"),92,0,127);if(!(mask&(1u<<unsigned(kind)))||(kind!=Kind::Summary&&severity<min))return;}
 uint32_t eventRun=model->runId();if(!eventSeq){eventRun^=0x80000000u;eventSeq=++syntheticSeq;}if(!deliveryGate.admit(eventRun,eventSeq))return;
 Note n{eventRun,eventSeq,kind,severity,sid,now,now+60000,model->visitorCount(),model->commandCount()};bool accepted=xQueueSend(outbox,&n,0)==pdTRUE;sentState=Discord::enqueueState(accepted);if(!accepted)++notifyDrops;
}
void notifier(void*){Note n{};while(!quitting.load()){
 if(xQueueReceive(outbox,&n,pdMS_TO_TICKS(100))!=pdTRUE)continue;
 if(!Discord::canDeliver(quitting.load(),millis(),n.expires)){++notifyDrops;sentState=quitting.load()?5:4;continue;}
 bool validTime=time(nullptr)>=1700000000;bool memoryReady=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)>=65536&&heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)>=32768;
 if(!validTime||!memoryReady){++notifyDrops;sentState=4;continue;}
 sentState=2;WiFiClientSecure client;extern const uint8_t bundle[] asm("_binary_x509_crt_bundle_start");
 if(!Discord::connect(client,bundle,validTime,[]{return quitting.load();})){++notifyDrops;client.stop();sentState=quitting.load()?5:4;continue;}
 std::string body=notificationJson(n.kind,n.session,n.visitors,n.commands,n.at);
 auto url=settings.value("General","webhook-discord");auto path=url.substr(std::string("https://discord.com").size())+"?wait=true";std::string request="POST "+path+" HTTP/1.1\r\nHost: discord.com\r\nContent-Type: application/json\r\nContent-Length: "+std::to_string(body.size())+"\r\nConnection: close\r\n\r\n"+body;
 struct Clock {uint32_t now(){return millis();}void pause(){vTaskDelay(1);}} clock;
 bool dispatched=Discord::sendRequest(client,clock,[]{return quitting.load();},request);
 sentState=dispatched?3:quitting.load()?5:4;if(!dispatched)++notifyDrops;
 // Never requeue a failed, partial or completed request. No ACK parsing.
 }workerDone=true;vTaskDelete(nullptr);}
void startWorker(){if(!Discord::canStart(enabled("discord-enabled"),hook==PKConfig::Hook::Valid,outbox!=nullptr,worker!=nullptr))return;outbox=xQueueCreate(16,sizeof(Note));if(!outbox){++notifyDrops;sentState=4;return;}quitting=false;workerDone=false;if(xTaskCreatePinnedToCore(notifier,"pk_pot_notify",8192,nullptr,1,&worker,1)!=pdPASS){worker=nullptr;workerDone=true;vQueueDelete(outbox);outbox=nullptr;++notifyDrops;sentState=4;}}

void processEvents(){if(!model)return;for(unsigned i=model->eventCount();i>0;--i){const auto&e=model->eventAt(i-1);if(e.seq<=seenEvent)continue;seenEvent=e.seq;queueRecord("{\"type\":\"event\",\"seq\":"+std::to_string(e.seq)+",\"session\":"+std::to_string(e.session)+",\"at_ms\":"+std::to_string(e.at)+",\"service\":\""+(e.service==Service::Http?"HTTP":"Telnet")+"\",\"source\":\""+Core::address(e.source)+"\",\"kind\":\""+Core::kindName(e.kind)+"\"}");notify(e.kind,e.severity,e.session,e.at,false,e.seq);
 if(e.severity>=1&&soundOn&&alarm&&!alarm->busy()&&power_battery_pct()>POWER_LOW_BAT_PCT&&(lastSound==0||millis()-lastSound>=soundCooldown*1000)){alarm->start(soundVolume,model->runId());lastSound=millis();}
 }}
}
Core*core(){return model;}void initialize(DEVICES*d){device=d;if(!bootNonce)bootNonce=esp_random()|1;if(!model){void*p=heap_caps_malloc(sizeof(Core),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);if(p)model=new(p)Core;}if(busy())return;PKConfig::Document next;if(PKConfig::ensureDevice(next))settings=next;else settings=PKConfig::Document{};loadedConfig=PKConfig::deviceStatus();settings.defaults();hook=PKConfig::hookStatus(settings.value("General","webhook-discord"));}
bool start(){if(!busy())initialize(device);if(!model||busy()||heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)<32768||heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)<16384||!WiFi.isConnected()||!privateLan(ipValue(WiFi.localIP()))||usb_msc_is_active()||(!telnet&&!http)){say("Need idle private LAN, memory and service");return false;}if(!model->start(esp_random()|1,profile,custom))return false;ipBound=ipValue(WiFi.localIP());memcpy(bssid,WiFi.BSSID(),6);if(telnet)tn.begin();if(http)web.begin();if((telnet&&!tn)||(http&&!web)){tn.end();web.end();model->stop("BIND_FAILED");say("Listener bind failed; stopped");return false;}listeners=true;seenEvent=lastSound=0;lastSummary=millis();beginLog();if(device&&!alarm)alarm=PussySense::createDeviceAlarmBackend(device);startWorker();say("Listening; authorized LAN only");return true;}
void stop(){bool alreadyStopping=quitting.exchange(true);cancelExport();if(listeners){tn.end();web.end();listeners=false;}if(model){model->stop("STOP");processEvents();}for(int i=0;i<2;++i){peers[i].stop();inputs[i].release();requests[i].clear();std::string{}.swap(output[i]);}background=false;if(outbox)notifyDrops+=Discord::pendingOnStop(alreadyStopping,uxQueueMessagesWaiting(outbox));if(alarm)alarm->cancel(model?model->runId():0);if(!worker){closeLog();}say(worker?"Stopping":"Stopped");}
bool busy(){return exportHeld||(model&&model->running())||worker||outbox;}bool keepRequested(){return background;}bool keeping(){return model&&model->running()&&background;}void keep(bool v){background=v;}
bool configure(const char*k,const std::string&v){if(busy()){say("Stop before changing configuration");return false;}PKConfig::Document next;if(!PKConfig::loadDevice(next)||!next.set("PussyPot",k,v)||!PKConfig::saveDevice(next)){say("Config unavailable; original retained");return false;}settings=next;loadedConfig=PKConfig::DeviceStatus::Ready;hook=PKConfig::hookStatus(settings.value("General","webhook-discord"));say("Saved /config.txt");return true;}
const char*configStatus(){switch(loadedConfig){case PKConfig::DeviceStatus::Ready:return "Ready";case PKConfig::DeviceStatus::NoSD:return "No SD";case PKConfig::DeviceStatus::Busy:return "SD busy";case PKConfig::DeviceStatus::Invalid:return "Invalid config";case PKConfig::DeviceStatus::IOError:return "Config I/O error";default:return "Config missing";}}
PKConfig::Hook webhook(){return hook;}std::string config(const char*k){auto value=settings.value("PussyPot",k);if(!strcmp(k,"discord-enabled")||!strcmp(k,"discord-summary"))return value=="true"?"true":"false";if(!strcmp(k,"minimum-severity"))return value=="INFO"||value=="ALERT"?value:"WARNING";if(!strcmp(k,"discord-interval"))return std::to_string(integer(value,15,5,1440));if(!strcmp(k,"event-triggers"))return std::to_string(integer(value,92,0,127));return {};}const char*delivery(){return statusNames[std::max(0,std::min(5,sentState.load()))];}unsigned notificationDrops(){return notifyDrops.load();}void sendTest(){if(!model||!model->running()){say("Start authorized LAN session first");return;}notify(Kind::Summary,0,0,millis(),true);}
bool setProfile(Profile p,const std::string&name){if(busy()||unsigned(p)>4)return false;for(unsigned char c:name)if(c<32||c>126||c=='"'||c=='\\')return false;profile=p;snprintf(custom,sizeof(custom),"%s",name.c_str());return true;}Profile selectedProfile(){return profile;}const char*label(){return profile==Profile::Custom?custom:Core::profileName(profile);}bool services(bool t,bool h){if(busy())return false;telnet=t;http=h;return true;}bool telnetEnabled(){return telnet;}bool httpEnabled(){return http;}
const char*notice(){return message;}const char*storage(){return store;}void sound(bool on){soundOn=on;if(!on&&alarm)alarm->cancel(model?model->runId():0);}bool audible(){return soundOn;}unsigned volume(){return soundVolume;}void volume(unsigned n){soundVolume=std::min(100u,n);}unsigned cooldown(){return soundCooldown;}void cooldown(unsigned n){soundCooldown=std::min(120u,std::max(15u,n));}
void tick(){exportStep();if(Discord::canReap(worker!=nullptr,workerDone.load())){worker=nullptr;if(outbox){vQueueDelete(outbox);outbox=nullptr;}closeLog();say("Stopped");}if(!model||!model->running()){if(alarm){PussySense::clearDeviceAlarmBackend(alarm);delete alarm;alarm=nullptr;}return;}
 if(!WiFi.isConnected()||ipValue(WiFi.localIP())!=ipBound||memcmp(WiFi.BSSID(),bssid,6)||usb_msc_is_active()){stop();say("Network/USB storage changed; stopped");return;}if(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)<8192){stop();say("Memory pressure; stopped safely");return;}model->tick(millis());
 for(unsigned svc=0;svc<2;++svc){if((svc==0&&!telnet)||(svc==1&&!http))continue;WiFiClient client=svc==0?tn.available():web.available();if(client){if(ipValue(client.localIP())!=ipValue(WiFi.localIP())||!localSubnetPeer(ipValue(client.remoteIP()),ipValue(WiFi.localIP()),ipValue(WiFi.subnetMask()))){client.stop();continue;}int slot=model->accept(ipValue(client.remoteIP()),svc==0?Service::Telnet:Service::Http,millis());if(slot<0)client.stop();else{peers[slot]=client;inputs[slot].clear();requests[slot].clear();output[slot]=svc==0?"PussyPot fictional lab session. No credentials.\r\nlab$ ":"";}}}
 for(int i=0;i<2;++i){auto&s=model->session(i);if(!s.open){peers[i].stop();continue;}if(!peers[i].connected()&&!peers[i].available()){model->end(i,millis());continue;}unsigned bytes=0;
 while(peers[i].available()&&bytes++<128&&output[i].empty()){
 int n=peers[i].read();if(n<0)break;auto decoded=inputs[i].feed(uint8_t(n),s.service==Service::Telnet);if(decoded==Decode::Invalid||decoded==Decode::Overflow){model->end(i,millis());peers[i].stop();inputs[i].clear();break;}if(decoded!=Decode::Line)continue;auto line=inputs[i].take();
 if(s.service==Service::Telnet){if(!model->line(i,line,millis(),output[i])){model->end(i,millis());peers[i].stop();}else{const auto&cmd=model->command(0);char rec[640];snprintf(rec,sizeof(rec),"{\"type\":\"command\",\"at_ms\":%lu,\"session\":%lu,\"source\":\"%s\",\"service\":\"Telnet\",\"order\":%lu,\"command\":\"%s\",\"response\":\"%s\",\"classification\":\"%s\"}",(unsigned long)cmd.at,(unsigned long)cmd.session,Core::address(cmd.source).c_str(),(unsigned long)cmd.order,cmd.input,cmd.reply,cmd.category);queueRecord(rec);}}
 else{if(requests[i].line(line)){if(requests[i].loginAttempt())model->event(Kind::Login,Service::Http,s.source,s.id,millis(),2);output[i]=requests[i].response();}}
 break;
 }
 if(!output[i].empty()){unsigned n=std::min(unsigned(output[i].size()),128u);int k=peers[i].write((const uint8_t*)output[i].data(),n);if(k>0)output[i].erase(0,k);if(output[i].empty()&&s.service==Service::Http){model->end(i,millis());peers[i].stop();}}
 }
 processEvents();flushOne();unsigned mins=integer(settings.value("PussyPot","discord-interval"),15,5,1440);if(enabled("discord-summary")&&millis()-lastSummary>=mins*60000u){lastSummary=millis();notify(Kind::Summary,0,0,millis());}
}
std::string stateJson(){return std::string(R"({"app":"PussyPot","running":)")+(model&&model->running()?"true":"false")+R"(,"commands":)"+std::to_string(model?model->commandCount():0)+R"(,"visitors":)"+std::to_string(model?model->visitorCount():0)+R"(,"notification_drops":)"+std::to_string(notificationDrops())+R"(,"delivery":")"+delivery()+R"(","config_source":"/config.txt"})";}


std::string exportRam(const char*f){return !busy()&&model?model->exportHistory(f):std::string();}
bool safeRun(const std::string&s){if(s.size()!=8)return false;for(char c:s)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;return true;}
std::string savedRuns(){if(exportHeld)return "Export active";if(sdHeld||usb_msc_is_active())return "Stop recording before opening saved runs";int owner;PussyRecon::SDLease lease(&owner);if(!lease)return "SD busy";File d=SD_MMC.open("/PussyPot/runs");std::string out;unsigned count=0;while(d&&count<32){File f=d.openNextFile();if(!f)break;String name=f.name();if(name.endsWith(".jsonl")){out+=std::string(name.c_str())+" ("+std::to_string(f.size())+" bytes)\n";++count;}f.close();}d.close();return out.empty()?"No saved runs":out;}
std::string savedPreview(const std::string&id){if(!safeRun(id)||sdHeld||exportHeld||usb_msc_is_active())return {};int owner;PussyRecon::SDLease lease(&owner);if(!lease)return "SD busy";File f=SD_MMC.open(("/PussyPot/runs/"+id+".jsonl").c_str(),FILE_READ);std::string out,line;if(f){while(f.available()&&out.size()<4096){int c=f.read();if(c=='\n'){std::string payload;if(!readEnvelope(line,payload)){out+="Corrupt record; stopped";break;}out+=payload+"\n";line.clear();}else if(c>=32&&c<127&&line.size()<768)line+=char(c);else{out+="Invalid record; stopped";break;}}if(f.available())out+="\nLimited preview; USB Dev for complete run";f.close();}return out;}

bool exportSaved(const std::string&id,const char*format){if(busy()||!safeRun(id)||(strcmp(format,"txt")&&strcmp(format,"csv")&&strcmp(format,"json"))||usb_msc_is_active()||!PussyRecon::acquireSD(&exportHeld))return false;exportHeld=true;uint64_t used=usedStorage();if(used>=33554432){cancelExport();return false;}exportBudget=uint32_t(33554432-used);exportBytes=0;exportTarget="/PussyPot/runs/"+id+"."+format;
 if(SD_MMC.exists(exportTarget.c_str())||SD_MMC.exists((exportTarget+".partial").c_str())){cancelExport();return false;}exportIn=SD_MMC.open(("/PussyPot/runs/"+id+".jsonl").c_str(),FILE_READ);if(!exportIn||exportIn.size()>2097152){cancelExport();return false;}exportOut=SD_MMC.open((exportTarget+".partial").c_str(),FILE_WRITE);if(!exportOut){cancelExport();return false;}exportFormat=format;exportLine.clear();firstExport=true;exportStarted=millis();std::string header=exportFormat=="json"?"{\"schema\":1,\"records\":[":exportFormat=="csv"?"type,record_json\n":"PussyPot records; uptime timestamps\n";if(!withinReservation(0,header.size(),exportBudget)||!checkedAppend(exportOut,header,0)){cancelExport();return false;}exportBytes=header.size();snprintf(exportMessage,sizeof(exportMessage),"Exporting; original evidence retained");return true;}
const char*exportStatus(){return exportMessage;}

}
