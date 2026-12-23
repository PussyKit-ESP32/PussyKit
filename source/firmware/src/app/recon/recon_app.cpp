#ifndef PUSSYRECON_HOST_TEST
#include "../../system/pussypot/pot_runtime.h"
#endif
#include "recon_app.h"
#include "../../system/recon/recon_contracts.h"
#include "../../system/recon/session_writer.h"
#include "../../system/recon/session_metadata.h"
#include "../../system/recon/session_view.h"
#include "../../system/recon/sd_ownership.h"
#include "../../system/recon/wifi_view.h"
#include "../../system/recon/wifi_inspector.h"
#include "../../system/recon/target_transfer.h"
#include "../../system/pussysense/sense_coordinator.h"
#include "../../system/usb_msc.h"
#include "../../bsp/config.h"
#ifndef PUSSYRECON_HOST_TEST
#include <Arduino.h>
#include <SD_MMC.h>
#include <esp_system.h>
#endif
#include "../../system/recon/card_backend.h"
#include <new>
#include <cstring>
#include <cstdio>
using namespace PussyRecon;using namespace PussySense;
namespace {
uint32_t sessionId(const char*p){uint32_t value=0;for(unsigned i=2;i<10;++i)value=(value<<4)|uint32_t(p[i]>='a'?p[i]-'a'+10:p[i]-'0');return value;}
bool sessionName(const char*p){if(strlen(p)!=10||p[0]!='s'||p[1]!='-')return false;for(unsigned i=2;i<10;++i)if(!((p[i]>='0'&&p[i]<='9')||(p[i]>='a'&&p[i]<='f')))return false;return sessionId(p)!=0;}
bool metadata(const char*name,SessionMetadata&parsed){char path[112];const char*files[]={"manifest-complete.json","manifest-partial.json","manifest-start.json"};for(auto file:files){snprintf(path,sizeof(path),"/recon/sessions/%s/%s",name,file);if(!SD_MMC.exists(path))continue;File f=SD_MMC.open(path,FILE_READ);char data[1024]{};bool valid=false;if(f&&f.size()<sizeof(data)){size_t n=f.read((uint8_t*)data,sizeof(data)-1);valid=n==f.size()&&readMetadata(data,n,parsed)&&parsed.session==sessionId(name);if(file!=files[0])parsed.complete=false;}f.close();if(!valid)parsed={};return valid;}parsed={};return false;}
size_t readAlarmFile(void*ctx,uint8_t*p,size_t n){return static_cast<File*>(ctx)->read(p,n);}

}
namespace MOONCAKE::APPS {
struct ReconApp::State {
#ifndef PUSSYRECON_HOST_TEST
 bool potView=false,potDetail=false;std::string potText;std::vector<std::string> potRuns;
 void refreshPot(){potText=PussyPot::savedRuns();potRuns.clear();size_t pos=0;while(pos<potText.size()&&potRuns.size()<32){auto end=potText.find('\n',pos);if(end==std::string::npos)end=potText.size();auto name=potText.substr(pos,end-pos);auto slash=name.find_last_of('/');if(slash!=std::string::npos)name=name.substr(slash+1);if(name.size()>=14&&PussyPot::safeRun(name.substr(0,8)))potRuns.push_back(name.substr(0,8));pos=end+1;}}

#endif
 uint32_t foxReturnId=0;unsigned foxListPage=0;bool restoreFoxFocus=false;
 WifiInspectorCache*wifiCache=nullptr;bool wifiMenu=true,restoreWifiFocus=false;unsigned wifiSection=0,wifiListPage=0;uint32_t wifiReturnId=0;
 Model*model=nullptr;Coordinator*scanner=nullptr;CardBackend backend;SessionWriter writer{backend};
 Events bus;Token token{};Target target;WifiFilter wifiFilter=WifiFilter::All;WifiSort wifiSort=WifiSort::Received;uint32_t session=0,selected=0;unsigned page=0;bool tools=false,sdHeld=false;
 char notice[96]{},sessions[32][11]{};unsigned sessionCount=0;uint32_t sortControl=UINT32_MAX;SessionMetadata metadata[32]{};bool supported[32]{};SessionFilter sessionFilter=SessionFilter::All;SessionSort sessionSort=SessionSort::Id;AlarmPreview alarms;bool retentionView=false;bool alarmView=false;unsigned alarmDetail=0,alarmPage=0,alarmChunk=0;static constexpr unsigned AlarmChunks=32;size_t alarmOffsets[AlarmChunks]{},alarmSize=0;uint32_t alarmSequences[AlarmChunks]{};char alarmPath[112]{};bool truncated=false;uint32_t noticeAt=0;
 static void wifiObserved(void*ctx,const Entry&e,const uint8_t*p,size_t n,const WifiRxMetadata&rx){auto*s=static_cast<State*>(ctx);if(s->wifiCache&&s->model)s->wifiCache->update(*s->model,e,p,n,rx);}
 static void observed(void*ctx,const Observation&o){static_cast<State*>(ctx)->bus.publish(o);}
 static void captured(void*ctx,const uint8_t*p,size_t n,uint32_t at,uint8_t channel,int8_t){auto*s=static_cast<State*>(ctx);s->writer.frame(p,n,at,channel);}
};

void ReconApp::message(const char*p){if(!state)return;snprintf(state->notice,sizeof(state->notice),"%s",p);state->noticeAt=millis();}
void ReconApp::onOpen(){previous=lv_scr_act();rendered=0;state=new(std::nothrow) State;if(mode==ReconMode::Fox){fox=new(std::nothrow) FoxUI;if(fox)fox->create();else ui.create();}else ui.create();if(!state){UiPage p;snprintf(p.title,sizeof(p.title),"%s",name);strcpy(p.status,"Not enough memory. Hold B to exit.");strcpy(p.primary,"Back");if(fox){FoxPage fp;strcpy(fp.notice,"Not enough memory. Hold B to exit.");fox->render(fp);}else ui.render(p);return;}
 state->session=esp_random();if(!state->session)state->session=1;state->bus.begin(state->session);
 if(mode!=ReconMode::Loot){state->model=new(std::nothrow) Model;state->scanner=state->model?new(std::nothrow) Coordinator(*state->model):nullptr;if(!state->scanner){message("Not enough scanner memory. Hold B to exit.");}else state->scanner->observe(State::observed,state);}
 else browse();
 if(mode==ReconMode::Wifi&&state->model&&state->scanner){state->wifiCache=new(std::nothrow) WifiInspectorCache;state->scanner->wifiOnly=true;state->scanner->observeWifiDetails(State::wifiObserved,state);message(state->wifiCache?"Scan pauses STA connection; receive-only 2.4 GHz. Hold B to exit.":"Inspector memory unavailable; basic data only. Hold B to exit.");}
 if(mode==ReconMode::Fox&&state->model&&state->scanner){state->scanner->wifiOnly=true;FoxTransfer transfer;if(consumeFoxTarget(transfer,millis())){if(seedFoxTarget(*state->model,transfer,millis(),state->selected)){state->target.selectEffective(state->session,*state->model->find(state->selected));state->scanner->focus(state->selected);state->scanner->wifiOnly=state->model->find(state->selected)->obs.medium==Medium::Wifi;message("Transferred identity; Scan for fresh signal.");}else message("Transferred target unavailable. Choose again.");}}
 if(!state->notice[0])message("Hold A+B 1.5s to lock controls; hold B to exit.");
 render();}
void ReconApp::scan(){if(!state||!state->scanner)return;if(mode==ReconMode::Wifi)state->scanner->observeWifiDetails(State::wifiObserved,state);if(state->scanner->running()){state->scanner->pause();message("Paused; observations retained.");}else if(!state->scanner->start())message(state->scanner->error());else message((mode==ReconMode::Wifi||state->scanner->wifiOnly)?"Receive-only Wi-Fi. STA paused; one shared radio.":"Receive only. WiFi and BLE alternate.");}
bool ReconApp::record(bool raw){if(state->writer.active()){finish();return false;}if(!state->scanner||!acquireSD(state)){message("SD busy. Finish USB disk/file activity.");return false;}state->sdHeld=true;
 if(usb_msc_is_active()||SD_MMC.cardType()==CARD_NONE){releaseSD(state);state->sdHeld=false;message("SD card unavailable.");return false;}
 bool ok=false;for(unsigned i=0;i<8&&!ok;++i){uint32_t id=esp_random();if(id)ok=state->writer.begin(id,raw,PUSSYKIT_FW_VERSION);}
 if(!ok){releaseSD(state);state->sdHeld=false;message("Storage limit / SD error. Archive SD sessions on a PC.");return false;}
 state->token=raw?Token{}:state->bus.subscribe();if(!raw&&state->token.slot==255){finish();message("No event subscription available.");return false;}
 if(raw)state->scanner->observeFrames(State::captured,state);message(raw?"Recording raw management frames; relative time.":"Recording summaries; no names or MACs.");return true;}
void ReconApp::finish(){if(!state||!state->sdHeld)return;if(state->scanner){state->scanner->observeFrames(nullptr,nullptr);state->writer.receiveDrops=state->scanner->drops();state->writer.oversized=state->scanner->truncated();state->writer.wifiMs=state->model->listening[1];state->writer.bleMs=state->model->listening[2];}
 if(state->token.slot!=255){state->writer.eventDrops=state->bus.drops(state->token);state->bus.unsubscribe(state->token);}state->token={};bool ok=state->writer.finish();releaseSD(state);state->sdHeld=false;message(ok?"Session saved. Read it via PussyLoot / USB Dev.":"Partial session retained. Check SD/storage errors.");}
void ReconApp::browse(){if(!state)return;state->sessionCount=0;state->truncated=false;state->page=0;state->selected=0;state->alarmView=false;state->alarmDetail=0;SDLease lease(state);if(!lease||usb_msc_is_active()){message("SD busy. Stop recording / USB disk first.");return;}if(SD_MMC.cardType()==CARD_NONE){message("No SD card.");return;}File root=SD_MMC.open("/recon/sessions");if(!root||!root.isDirectory()){message("No recon sessions yet.");return;}unsigned examined=0;while(examined++<128){File f=root.openNextFile();if(!f)break;const char* path=f.name();const char* slash=strrchr(path,'/');const char* base=slash?slash+1:path;if(f.isDirectory()&&sessionName(base)){if(state->sessionCount==32){state->truncated=true;f.close();break;}unsigned index=state->sessionCount++;strcpy(state->sessions[index],base);state->supported[index]=metadata(base,state->metadata[index]);}f.close();}root.close();state->sortControl=UINT32_MAX;for(unsigned i=0;i<state->sessionCount;){if(sessionId(state->sessions[i])==state->sortControl){--state->sortControl;i=0;}else ++i;}if(examined>128)state->truncated=true;message(state->truncated?"Showing up to 32 sessions; use USB Dev for all.":"Local sessions. Filter / Back; A+B 1.5s locks.");}
bool ReconApp::alarmWindow(unsigned index){
 if(!state||!state->selected||index>=State::AlarmChunks){message("History window limit; use USB Dev for all.");return false;}
 SDLease lease(state);if(!lease||usb_msc_is_active()){message("SD busy; retry after recording stops.");return false;}
 unsigned selected=state->selected-1;const bool opening=!state->alarmView;
 if(index==0&&opening){snprintf(state->alarmPath,sizeof(state->alarmPath),"/recon/sessions/%s/alarms.jsonl",state->sessions[selected]);if(!SD_MMC.exists(state->alarmPath))snprintf(state->alarmPath,sizeof(state->alarmPath),"/recon/sessions/%s/alarms.jsonl.partial",state->sessions[selected]);state->alarmOffsets[0]=0;state->alarmSequences[0]=0;}
 File f=SD_MMC.open(state->alarmPath,FILE_READ);if(!f){message("Alarm file unavailable; use USB Dev.");return false;}
 size_t size=f.size();if(index==0&&opening)state->alarmSize=size;
 size_t offset=state->alarmOffsets[index];
 if(size!=state->alarmSize||offset>size||!f.seek(offset)){f.close();message("History changed or seek failed; reopen Alarms.");return false;}
 state->alarms.load(sessionId(state->sessions[selected]),size-offset,readAlarmFile,&f,state->alarmSequences[index]);f.close();state->alarmChunk=index;state->page=0;state->notice[0]=0;state->alarmView=true;
 if(state->alarms.more()&&index+1<State::AlarmChunks){state->alarmOffsets[index+1]=offset+state->alarms.resumeBytes;state->alarmSequences[index+1]=state->alarms.lastSequence;}
 return true;
}
void ReconApp::action(UiEvent e){if(!state||e.action==UiAction::None)return;
#ifndef PUSSYRECON_HOST_TEST
 if(mode==ReconMode::Loot&&state->potView){
  if(e.action==UiAction::Back||e.action==UiAction::Primary){if(state->potDetail){state->potDetail=false;state->refreshPot();}else state->potView=false;state->page=0;}
  else if(e.action==UiAction::Next){if(state->potDetail?(state->page+1)*420<state->potText.size():(state->page+1)*3<state->potRuns.size())++state->page;}
  else if(e.action==UiAction::Previous){if(state->page)--state->page;}
  else if(e.action==UiAction::Select&&!state->potDetail){char id[12];snprintf(id,sizeof(id),"%08lx",(unsigned long)e.id);bool valid=false;for(const auto&run:state->potRuns)if(run==id)valid=true;if(valid){state->potText=PussyPot::savedPreview(id);state->potDetail=true;state->page=0;}}

  rendered=0;return;
 }
 if(mode==ReconMode::Loot&&e.action==UiAction::Primary&&!state->selected&&!state->alarmView&&!state->retentionView&&unsigned(state->sessionFilter)+1==unsigned(SessionFilter::Count)){state->potView=true;state->potDetail=false;state->refreshPot();state->page=0;rendered=0;return;}
#endif

 if(mode==ReconMode::Loot&&state->retentionView){
  if(e.action==UiAction::Primary||e.action==UiAction::Back)state->retentionView=false;
  else if(e.action==UiAction::Select){
   if(e.id==1){unsigned sessions=CardBackend::retentionSessions();CardBackend::configureRetention(sessions==32?8:sessions==8?16:32,CardBackend::retentionBytes());}
   else if(e.id==2){uint64_t bytes=CardBackend::retentionBytes();CardBackend::configureRetention(CardBackend::retentionSessions(),bytes==64ULL*1024*1024?16ULL*1024*1024:bytes==16ULL*1024*1024?32ULL*1024*1024:64ULL*1024*1024);}
  }
  rendered=0;return;
 }

 if(mode==ReconMode::Wifi&&state->selected){
  if(e.action==UiAction::Back){if(!state->wifiMenu){state->wifiMenu=true;state->page=state->wifiSection/3;}else{state->wifiReturnId=state->selected;state->selected=0;state->tools=false;state->page=state->wifiListPage;state->restoreWifiFocus=true;if(state->model)state->model->pinnedId=state->model->focusedId=0;}rendered=0;return;}
  if(e.action==UiAction::Previous||e.action==UiAction::Next){if(state->wifiMenu){unsigned pages=(WifiInspectorSections+2)/3;state->page=(state->page+pages+(e.action==UiAction::Next?1:-1))%pages;}else state->wifiSection=(state->wifiSection+WifiInspectorSections+(e.action==UiAction::Next?1:-1))%WifiInspectorSections;rendered=0;return;}
  if(e.action==UiAction::Select&&e.id>=UINT32_MAX-40&&e.id<UINT32_MAX-40+WifiInspectorSections){state->wifiSection=e.id-(UINT32_MAX-40);state->wifiMenu=false;rendered=0;return;}
 }
 if(e.action==UiAction::Back){if(state->alarmDetail){state->alarmDetail=0;state->page=state->alarmPage;}else if(state->alarmView){state->alarmView=false;state->page=0;}else if(mode==ReconMode::Loot&&!state->selected){browse();}else if(state->selected||state->tools){if(mode==ReconMode::Fox){state->foxReturnId=state->selected;state->page=state->foxListPage;state->restoreFoxFocus=true;state->target.clear();}state->selected=0;state->tools=false;if(state->scanner){bool running=state->scanner->running();if(running)state->scanner->pause();state->scanner->focus(0);if(mode==ReconMode::Fox)state->scanner->wifiOnly=true;state->model->pinnedId=state->model->focusedId=0;if(running&&!state->scanner->start())message(state->scanner->error());}}else message("Hold B to exit; running work closes safely.");}
 else if(e.action==UiAction::Previous){if(state->page)--state->page;else if(mode==ReconMode::Loot&&state->alarmView&&!state->alarmDetail&&state->alarmChunk){unsigned previous=state->alarmChunk-1;if(alarmWindow(previous)&&state->alarms.count)state->page=(state->alarms.count-1)/3;}}
 else if(e.action==UiAction::Next){if(mode==ReconMode::Loot&&state->alarmView&&!state->alarmDetail&&state->page+1>=(state->alarms.count+2)/3&&state->alarms.more()){alarmWindow(state->alarmChunk+1);rendered=0;return;}unsigned size=0;if(mode==ReconMode::Loot){if(state->alarmView)size=state->alarms.count;else for(unsigned i=0;i<state->sessionCount;++i)if(sessionMatches(state->sessionFilter,state->metadata[i],state->supported[i]))++size;}if(mode!=ReconMode::Loot&&state->model)for(unsigned i=0;i<state->model->count;++i){auto&o=state->model->entries[i].obs;if((mode==ReconMode::Wifi&&o.medium==Medium::Wifi&&o.kind==Kind::AP)||(mode==ReconMode::Fox&&o.medium==Medium::Wifi&&o.kind==Kind::AP))++size;}if(mode==ReconMode::Wifi){uint32_t ids[Capacity];size=wifiList(*state->model,state->wifiFilter,state->wifiSort,ids,Capacity);}unsigned limit=state->alarmDetail?3:mode==ReconMode::Loot&&!state->alarmView?(size+1)/2:state->tools?6:(size+(mode==ReconMode::Wifi?1:2))/(mode==ReconMode::Wifi?2:3);if(state->page+1<limit)++state->page;}
 else if(e.action==UiAction::Select){if(mode==ReconMode::Loot){if(state->alarmView){if(!state->alarmDetail&&e.id>=1&&e.id<=state->alarms.count){state->alarmDetail=e.id;state->alarmPage=state->page;state->page=0;}rendered=0;return;}if(e.id==state->sortControl){state->sessionSort=SessionSort((unsigned(state->sessionSort)+1)%unsigned(SessionSort::Count));if(mode==ReconMode::Loot&&state->sessionSort==SessionSort::Id)state->retentionView=true;state->page=0;state->notice[0]=0;}
else for(unsigned i=0;i<state->sessionCount;++i)if(sessionId(state->sessions[i])==e.id){if(sessionMatches(state->sessionFilter,state->metadata[i],state->supported[i])){state->selected=i+1;state->page=0;}break;}}
 else if(mode==ReconMode::Wifi&&e.id==UINT32_MAX-1){state->wifiFilter=WifiFilter((unsigned(state->wifiFilter)+1)%unsigned(WifiFilter::Count));}
 else if(mode==ReconMode::Wifi&&e.id==UINT32_MAX-2){state->wifiSort=WifiSort((unsigned(state->wifiSort)+1)%unsigned(WifiSort::Count));}
 else if(mode==ReconMode::Wifi&&e.id==UINT32_MAX-3){state->wifiFilter=WifiFilter::All;state->wifiSort=WifiSort::Received;}
 else if(e.id==UINT32_MAX){state->tools=true;state->page=0;}
 else if(state->model&&state->model->find(e.id)){if(mode==ReconMode::Wifi){state->wifiListPage=state->page;state->wifiMenu=true;state->page=0;}if(mode==ReconMode::Fox)state->foxListPage=state->page;state->selected=e.id;state->target.selectEffective(state->session,*state->model->find(e.id));state->model->pinnedId=state->model->focusedId=e.id;if(mode==ReconMode::Fox){bool running=state->scanner->running();if(running)state->scanner->pause();state->scanner->focus(e.id);state->scanner->wifiOnly=state->model->find(e.id)->obs.medium==Medium::Wifi;if(running&&!state->scanner->start())message(state->scanner->error());}}}
 else if(e.action==UiAction::Primary){if(mode==ReconMode::Loot){if(state->alarmDetail){state->alarmDetail=0;state->page=state->alarmPage;}else if(state->alarmView){state->alarmView=false;state->page=0;}else if(state->selected){unsigned index=state->selected-1;if(state->supported[index]&&state->metadata[index].alarm)alarmWindow(0);else browse();}else{state->sessionFilter=SessionFilter((unsigned(state->sessionFilter)+1)%unsigned(SessionFilter::Count));state->page=0;state->notice[0]=0;}}else if(mode==ReconMode::Capture){if(state->writer.active()){state->scanner->pause();finish();state->scanner->stop();}else if(record(true)&&!state->scanner->start()){finish();message(state->scanner->error());}}
 else if(mode==ReconMode::Wifi&&(state->tools||state->selected)){if(state->writer.active())finish();else if(!state->scanner->running())message("Start Scan before recording summaries.");else record(false);}else scan();}
 rendered=0;}
void ReconApp::render(){if(!state)return;
#ifndef PUSSYRECON_HOST_TEST
 if(mode==ReconMode::Loot&&state->potView){UiPage p;strcpy(p.title,"PussyPot History");strcpy(p.primary,"Recon");strcpy(p.status,"Closed runs / CRC checked on open; USB export");for(unsigned i=0;i<3;++i){if(state->potDetail){auto at=size_t(state->page)*420+i*140;auto text=at<state->potText.size()?state->potText.substr(at,140):std::string();snprintf(p.rows[i].text,sizeof(p.rows[i].text),"%s",text.c_str());}else{unsigned at=state->page*3+i;if(at<state->potRuns.size()){snprintf(p.rows[i].text,sizeof(p.rows[i].text),"PussyPot run %s\nClosed observation; open details",state->potRuns[at].c_str());p.rows[i].id=strtoul(state->potRuns[at].c_str(),nullptr,16);}else if(!i&&state->potRuns.empty())snprintf(p.rows[i].text,sizeof(p.rows[i].text),"%s",state->potText.c_str());}}ui.render(p);rendered=millis();return;}
#endif
if(mode==ReconMode::Fox&&fox){renderFox();return;}UiPage p;snprintf(p.title,sizeof(p.title),"%s",name);p.paging=(mode==ReconMode::Wifi||!state->selected||state->alarmView)&&mode!=ReconMode::Capture;strcpy(p.primary,mode==ReconMode::Loot?(state->alarmView?"Details":!state->selected?"Filter":state->supported[state->selected-1]&&state->metadata[state->selected-1].alarm?"Alarms":"Refresh"):mode==ReconMode::Capture?(state->writer.active()?"Stop raw":"Start raw"):state->scanner&&state->scanner->running()?"Pause":"Scan");
 if(mode==ReconMode::Loot&&state->retentionView){
  strcpy(p.title,"Retention");p.paging=false;strcpy(p.primary,"Done");
  strcpy(p.status,"Until restart; Applies to new recordings");
  p.rows[0].id=1;snprintf(p.rows[0].text,sizeof(p.rows[0].text),"Sessions: %u",CardBackend::retentionSessions());
  p.rows[1].id=2;snprintf(p.rows[1].text,sizeof(p.rows[1].text),"Bytes: %u MiB",unsigned(CardBackend::retentionBytes()/(1024ULL*1024)));
  p.rows[2].id=0;strcpy(p.rows[2].text,"No auto-delete; use USB Dev to copy/archive on PC");
  ui.render(p);if(mode==ReconMode::Wifi&&state->restoreWifiFocus){ui.restoreSelection(state->wifiReturnId);state->restoreWifiFocus=false;}rendered=millis();return;
 }

 if(mode==ReconMode::Loot){if(state->alarmDetail){const auto&r=state->alarms.records[state->alarmDetail-1];const auto&e=r.evidence;if(state->page==0){snprintf(p.rows[0].text,sizeof(p.rows[0].text),"Record #%lu / entry %lu\nEpisode %lu / %s",(unsigned long)r.sequence,(unsigned long)e.entry,(unsigned long)r.episode,outcomeName(r.outcome));snprintf(p.rows[1].text,sizeof(p.rows[1].text),"%s / %s\nRules: 0x%X / %s",confidenceName(e.confidence),severityName(e.severity),e.rules,e.ruleVersion);snprintf(p.rows[2].text,sizeof(p.rows[2].text),"Active %s / Expected %s / Ack %s\nStored snapshot; not a live assessment",e.active?"Yes":"No",e.expected?"Yes":"No",e.acknowledged?"Yes":"No");}else if(state->page==1){snprintf(p.rows[0].text,sizeof(p.rows[0].text),"Count %lu / window %lums\nPeers %u / medium %s",(unsigned long)e.count,(unsigned long)e.windowMs,e.peers,mediumName(e.medium));snprintf(p.rows[1].text,sizeof(p.rows[1].text),"Reference security: 0x%X\nObserved security: 0x%X",e.referenceSecurity,e.observedSecurity);snprintf(p.rows[2].text,sizeof(p.rows[2].text),"Name changed: %s\nMeasurements do not establish intent",e.nameChanged?"Yes":"No");}else{snprintf(p.rows[0].text,sizeof(p.rows[0].text),"Recorded %lums / last seen %lums\nTime: uptime, not UTC",(unsigned long)r.at,(unsigned long)e.lastMs);strcpy(p.rows[1].text,"No names or addresses in this log\nReason text was not stored in schema 1");strcpy(p.rows[2].text,"Read only; no acknowledgement changes\nBack returns to the same history page");}}
 else if(state->alarmView){for(unsigned row=0;row<3;++row){unsigned i=state->page*3+row;if(i<state->alarms.count){p.rows[row].id=i+1;const auto&r=state->alarms.records[i];snprintf(p.rows[row].text,sizeof(p.rows[row].text),"#%lu / entry %lu / %lus uptime\n%s / %s / %s",(unsigned long)r.sequence,(unsigned long)r.evidence.entry,(unsigned long)(r.at/1000),confidenceName(r.evidence.confidence),severityName(r.evidence.severity),outcomeName(r.outcome));}else if(!row)strcpy(p.rows[row].text,"No valid alarm records in this prefix.");}}
 else if(state->selected){unsigned i=state->selected-1;const auto&m=state->metadata[i];snprintf(p.rows[0].text,sizeof(p.rows[0].text),"Session %s\n%s / %s",state->sessions[i],state->supported[i]?(m.complete?"Complete":"Partial / interrupted"):"Unknown schema",state->supported[i]?(m.raw?"Raw management":m.alarm?"Alarm history":"Summary"):"Unknown profile");if(!state->supported[i])strcpy(p.rows[1].text,"Metadata unavailable\nNo trusted counters / time quality");else snprintf(p.rows[1].text,sizeof(p.rows[1].text),"Saved %lu / %lu bytes\nDrops %llu; time: %s",(unsigned long)m.records,(unsigned long)m.bytes,(unsigned long long)m.drops+m.eventDrops,m.raw?"relative uptime":"uptime");snprintf(p.rows[2].text,sizeof(p.rows[2].text),"USB Dev: /recon/sessions/%s\nRead only; refresh after recording.",state->sessions[i]);}
 else {unsigned ids[32],order[32];for(unsigned i=0;i<state->sessionCount;++i)ids[i]=sessionId(state->sessions[i]);unsigned count=sessionList(state->metadata,state->supported,ids,state->sessionCount,state->sessionFilter,state->sessionSort,order,32);if(state->page*2>=count)state->page=count?(count-1)/2:0;for(unsigned row=0;row<2;++row){unsigned index=state->page*2+row;if(index>=count)continue;unsigned i=order[index];p.rows[row].id=ids[i];const auto&m=state->metadata[i];if(state->supported[i])snprintf(p.rows[row].text,sizeof(p.rows[row].text),"%s / %s\n%s / %lu records",state->sessions[i],m.complete?"Complete":"Partial",m.alarm?"Alarm history":m.raw?"Raw management":"Summary",(unsigned long)m.records);else snprintf(p.rows[row].text,sizeof(p.rows[row].text),"%s / Unknown\nUnknown profile / counters unavailable",state->sessions[i]);}if(!count)strcpy(p.rows[0].text,"No sessions match. Filter / Back refresh.");p.rows[2].id=state->sortControl;snprintf(p.rows[2].text,sizeof(p.rows[2].text),"Sort: %s\nTap to change; IDs are not dates",sessionSortName(state->sessionSort));}}


 else if(!state->model||!state->scanner){strcpy(p.rows[0].text,"Scanner unavailable. Hold B to exit.");}
 else if(mode==ReconMode::Capture){snprintf(p.rows[0].text,sizeof(p.rows[0].text),"Raw frames may contain identifiers.\nReceive-only management subset; no FCS.");snprintf(p.rows[1].text,sizeof(p.rows[1].text),"Saved %lu / %lu bytes\nDrops %lu / receiver %lu",(unsigned long)state->writer.records(),(unsigned long)state->writer.bytes(),(unsigned long)state->writer.drops(),(unsigned long)state->scanner->drops());snprintf(p.rows[2].text,sizeof(p.rows[2].text),"Time: relative uptime, not UTC\nMax session 2 MiB; stop to commit.");}
 else if(state->selected){auto*entry=state->model->find(state->selected);if(!entry){strcpy(p.rows[0].text,"Target expired. Back to choose again.");}else{const auto&o=entry->obs;snprintf(p.rows[0].text,sizeof(p.rows[0].text),"%s / %s",o.name[0]?o.name:"Hidden / unnamed",mediumName(o.medium));
 if(mode==ReconMode::Fox){state->target.updateEffective(state->session,*entry);uint32_t useful=uint32_t(state->model->clock(o));int dbm=0,trend=0;bool listening=o.medium==Medium::Wifi?state->scanner->wifiListening():state->scanner->bleListening();auto status=state->target.state(state->session,useful,listening);const char*label=status==TargetState::Live?"Live":status==TargetState::Waiting?"Waiting":status==TargetState::Lost?"Not heard recently":state->scanner->running()?"Radio switching":"Paused";bool has=state->target.strength(dbm);if(!has)label="No usable signal sample";bool trendKnown=listening&&state->target.trend(useful,trend);if(listening)p.historyCount=state->target.samples(useful,p.history,8);if(has)snprintf(p.rows[1].text,sizeof(p.rows[1].text),"Signal: %d dBm filtered / %d raw\n%s",dbm,o.rssi,label);else snprintf(p.rows[1].text,sizeof(p.rows[1].text),"Signal: Unknown / no valid RSSI\n%s",label);if(!entry->count)strcpy(p.rows[2].text,"No signal heard in this session\nIdentity only; Scan for fresh observations.");else snprintf(p.rows[2].text,sizeof(p.rows[2].text),"Trend: %s / heard %lus wall ago\nFreshness: useful RX time; not distance.",!trendKnown?"Unknown":trend>=4?"Stronger":trend<=-4?"Weaker":"Stable",(unsigned long)((millis()-entry->last)/1000));}
 else {strcpy(p.primary,state->writer.active()?"Finish":"Record");p.paging=true;
 if(state->wifiMenu){snprintf(p.title,sizeof(p.title),"PussyWiFi / AP sections");for(unsigned row=0;row<3;++row){unsigned section=state->page*3+row;if(section<WifiInspectorSections){p.rows[row].id=UINT32_MAX-40+section;snprintf(p.rows[row].text,sizeof(p.rows[row].text),"%s\nOpen AP details / %u of %u",wifiInspectorSection(section),section+1,WifiInspectorSections);}}}
 else wifiInspectorPage(p,*state->model,*entry,state->wifiCache,millis(),state->wifiSection,!state->scanner->running());
 }}}
 else if(state->tools){strcpy(p.primary,state->writer.active()?"Finish":"Record");if(state->page==0){p.rows[0].id=UINT32_MAX-1;snprintf(p.rows[0].text,sizeof(p.rows[0].text),"Filter: %s\nView only; detection stays active",filterName(state->wifiFilter));p.rows[1].id=UINT32_MAX-2;snprintf(p.rows[1].text,sizeof(p.rows[1].text),"Sort: %s\n%s",sortName(state->wifiSort),state->wifiSort==WifiSort::Recent?"Latest listening observation first":"Unknown RSSI stays last");p.rows[2].id=UINT32_MAX-3;strcpy(p.rows[2].text,"Reset filters / sort\nNext: Channel Explorer. Vendor: UNKNOWN.");}
 else for(unsigned row=0;row<3;++row){unsigned ch=(state->page-1)*3+row+1;if(ch>=15)continue;auto view=channelView(*state->model,ch,millis());wifiChannelRow(*state->model,state->wifiCache,ch,millis(),p.rows[row].text,sizeof(p.rows[row].text));}}
 else{uint32_t ids[Capacity]{};unsigned count=0;for(unsigned i=0;i<state->model->count;++i){auto&e=state->model->entries[i];if((mode==ReconMode::Wifi&&e.obs.medium==Medium::Wifi&&e.obs.kind==Kind::AP)||(mode==ReconMode::Fox&&(e.obs.medium==Medium::Wifi||e.obs.medium==Medium::Ble)))ids[count++]=e.id;}
 if(mode==ReconMode::Wifi)count=wifiList(*state->model,state->wifiFilter,state->wifiSort,ids,Capacity);
 unsigned pages=mode==ReconMode::Wifi?(count+1)/2:(count+2)/3;if(state->page>=pages)state->page=pages?pages-1:0;
 unsigned offset=mode==ReconMode::Wifi?1:0,pageSize=3-offset;if(offset){p.rows[0].id=UINT32_MAX;snprintf(p.rows[0].text,sizeof(p.rows[0].text),"Channels, filters & recording\n%s / %s",filterName(state->wifiFilter),sortName(state->wifiSort));}for(unsigned row=offset;row<3;++row){unsigned index=state->page*pageSize+row-offset;if(index<count){auto&e=*state->model->find(ids[index]);p.rows[row].id=e.id;if(mode==ReconMode::Wifi){wifiNetworkRow(e,p.rows[row].text,sizeof(p.rows[row].text));}else snprintf(p.rows[row].text,sizeof(p.rows[row].text),"%s\n%s / CH %u / %d dBm",e.obs.name[0]?e.obs.name:"Hidden / unnamed",mediumName(e.obs.medium),e.obs.channel,e.obs.rssi);}else if(row==offset)strcpy(p.rows[row].text,mode==ReconMode::Wifi&&count==0&&state->model->count?"No AP matches this view filter.":"No observations yet. Start Scan.");}}
 if(state->notice[0]&&millis()-state->noticeAt<6000)snprintf(p.status,sizeof(p.status),"%s",state->notice);else if(state->scanner&&state->writer.active())snprintf(p.status,sizeof(p.status),"REC %lu / drop %lu / %s",(unsigned long)state->writer.records(),(unsigned long)(state->writer.drops()+state->bus.drops(state->token)),state->scanner->listening());else if(mode==ReconMode::Wifi&&state->selected&&!state->wifiMenu&&p.status[0]){}else if(mode==ReconMode::Wifi&&state->scanner){unsigned aps=0;for(unsigned i=0;i<state->model->count;++i)if(state->model->entries[i].obs.medium==Medium::Wifi&&state->model->entries[i].obs.kind==Kind::AP)++aps;snprintf(p.status,sizeof(p.status),"%s CH%u | APs %u/32 | drops %lu",state->scanner->running()?"RX":"Paused",state->scanner->channel(),aps,(unsigned long)state->scanner->drops());}else if(state->scanner)snprintf(p.status,sizeof(p.status),"%s / CH %u / drops %lu",state->scanner->listening(),state->scanner->channel(),(unsigned long)state->scanner->drops());else if(mode==ReconMode::Loot&&state->alarmView)snprintf(p.status,sizeof(p.status),"Window %u / page %u / %s",state->alarmChunk+1,state->page+1,state->alarms.invalid?"Invalid tail":state->alarms.readError?"Read error":state->alarms.truncated?"Truncated tail":state->alarms.limited?(state->alarmChunk+1<State::AlarmChunks?"More records: Next":"Limit; USB Dev for all"):"Valid prefix; uptime not UTC");else snprintf(p.status,sizeof(p.status),"%s / page %u%s",sessionFilterName(state->sessionFilter),state->page+1,state->truncated?" / list limited":"");ui.render(p);if(mode==ReconMode::Wifi&&state->restoreWifiFocus){ui.restoreSelection(state->wifiReturnId);state->restoreWifiFocus=false;}rendered=millis();}
void ReconApp::renderFox(){
 FoxPage p;p.running=state->scanner&&state->scanner->running();p.page=state->page;
 if(!state->model||!state->scanner){strcpy(p.notice,"Scanner unavailable. Hold B to exit.");fox->render(p);rendered=millis();return;}
 if(state->selected){
  p.tracker=true;auto*entry=state->model->find(state->selected);
  if(!entry){p.expired=true;strcpy(p.name,"Target expired");strcpy(p.state,"Choose a target again");}
  else{const auto&o=entry->obs;snprintf(p.name,sizeof(p.name),"%s",o.name[0]?o.name:"Hidden / unnamed");snprintf(p.identity,sizeof(p.identity),"%02X:%02X:%02X:%02X:%02X:%02X",o.address[0],o.address[1],o.address[2],o.address[3],o.address[4],o.address[5]);p.ble=o.medium==Medium::Ble;p.hasObservation=entry->count!=0;p.ageSeconds=p.hasObservation?uint32_t(millis()-entry->last)/1000:0;
   state->target.updateEffective(state->session,*entry);uint32_t useful=uint32_t(state->model->clock(o));bool listening=p.ble?state->scanner->bleListening():state->scanner->wifiListening();TargetState status=state->target.state(state->session,useful,listening);p.known=state->target.strength(p.rssi);bool wallFresh=p.hasObservation&&uint32_t(millis()-entry->last)<=2500;p.fresh=p.hasObservation&&p.known&&p.running&&listening&&status==TargetState::Live&&wallFresh;
   const char*label=!p.hasObservation?"Waiting":!p.running?"Paused":!p.known?"Waiting / RSSI unknown":!listening?"Radio switching":status==TargetState::Lost?"Lost":status==TargetState::Waiting?"Waiting":!wallFresh?"Waiting / old signal":"Live";snprintf(p.state,sizeof(p.state),"%s",label);if(!p.running&&state->scanner->error()[0]){strcpy(p.state,"Radio unavailable");snprintf(p.notice,sizeof(p.notice),"%s",state->scanner->error());}int trend=0;bool trendKnown=p.fresh&&state->target.trend(useful,trend);snprintf(p.trend,sizeof(p.trend),"%s",!trendKnown?"Trend unknown":trend>=4?"Stronger":trend<=-4?"Weaker":"Stable");
  }
 }else{
  uint32_t ids[Capacity]{};unsigned count=0;for(unsigned i=0;i<state->model->count;++i){const auto&e=state->model->entries[i];if(e.obs.medium==Medium::Wifi&&e.obs.kind==Kind::AP)ids[count++]=e.id;}
  p.pages=(count+2)/3;if(!p.pages)p.pages=1;if(state->page>=p.pages)state->page=p.pages-1;p.page=state->page;
  for(unsigned row=0;row<3;++row){unsigned index=state->page*3+row;if(index>=count)continue;const auto&e=*state->model->find(ids[index]);auto&n=p.networks[row];n.id=e.id;snprintf(n.name,sizeof(n.name),"%s",e.obs.name[0]?e.obs.name:"Hidden / unnamed");snprintf(n.identity,sizeof(n.identity),"%02X:%02X:%02X:%02X:%02X:%02X",e.obs.address[0],e.obs.address[1],e.obs.address[2],e.obs.address[3],e.obs.address[4],e.obs.address[5]);n.channel=e.obs.channel;n.rssi=e.obs.rssi;n.known=n.rssi>=-127&&n.rssi<0;n.fresh=n.known&&p.running&&uint32_t(millis()-e.last)<=10000;}
  if(state->notice[0]&&uint32_t(millis()-state->noticeAt)<6000)snprintf(p.notice,sizeof(p.notice),"%s",state->notice);
 }
 fox->render(p);if(state->restoreFoxFocus&&!p.tracker){fox->restoreSelection(state->foxReturnId);state->restoreFoxFocus=false;}rendered=millis();
}
void ReconApp::onRunning(){if(state&&state->scanner){state->scanner->tick();Event e;for(unsigned budget=0;budget<8&&state->bus.pop(state->token,e);++budget)state->writer.enqueue(e);state->writer.tick();if(state->writer.active()&&state->writer.failed()){state->scanner->pause();finish();message("Storage stopped: limit or SD write failure.");}}
 auto controls=[&](auto&view){if(dev->button.Up.pressed())view.move(-1);if(dev->button.Down.pressed())view.move(1);if(dev->button.Left.pressed())view.move(-1);if(dev->button.Right.pressed())view.move(1);if(dev->button.A.pressed())view.activate();if(dev->button.B.pressed())view.back();action(view.take());};if(fox)controls(*fox);else controls(ui);if(state&&(!rendered||millis()-rendered>=400))render();lv_timer_handler();delay(2);}
void ReconApp::onClose(){if(state){if(state->scanner){state->scanner->pause();finish();state->scanner->observe(nullptr,nullptr);state->scanner->observeFrames(nullptr,nullptr);state->scanner->observeWifiDetails(nullptr,nullptr);state->scanner->stop();delete state->scanner;}else finish();delete state->model;delete state->wifiCache;delete state;state=nullptr;}if(fox){fox->destroy(previous);delete fox;fox=nullptr;}else ui.destroy(previous);previous=nullptr;}
}
