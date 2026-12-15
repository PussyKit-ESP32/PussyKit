#include "../../system/input/screenlock_runtime.h"
#include "pussysense.h"
#ifndef PUSSYSENSE_APP_HOST_TEST
#include "../../system/usb_msc.h"
#include "../../system/power_mgmt.h"
#include "../../system/pussysense/device_alarm_backend.h"
#include <Arduino.h>
#include <Preferences.h>
#include <SD_MMC.h>
#include <esp_system.h>
#endif
#include "../../bsp/config.h"
#include "../../system/recon/card_backend.h"
#include "../../system/recon/sd_ownership.h"
#include "../../system/recon/target_transfer.h"
#include "../../system/pussysense/rule_evidence.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <new>
#include "../../system/pussysense/sense_preferences.h"
using namespace PussySense;
using namespace PussyRecon;
#ifdef PUSSYSENSE_APP_HOST_TEST
extern bool pussysense_test_low_battery;
#endif
namespace {
constexpr const char* BasePath="/pussysense/baseline.dat";
struct SavedBaseline { uint32_t magic=0x50534231,count=0;Baseline entries[Baselines]{};uint32_t checksum=0; };
uint32_t checksum(const uint8_t* p,size_t n){uint32_t h=2166136261u;while(n--){h^=*p++;h*=16777619u;}return h;}
bool lowBattery(){
#ifdef PUSSYSENSE_APP_HOST_TEST
return pussysense_test_low_battery;
#else
return power_is_low_battery();
#endif
}
bool sdReady(){return !usb_msc_is_active()&&SD_MMC.cardType()!=CARD_NONE;}
}
namespace MOONCAKE::APPS {
void PussySenseApp::message(const char* text){snprintf(status.message,sizeof(status.message),"%s",text);messageAt=millis();}
void PussySenseApp::onOpen(){
    #ifndef PUSSYSENSE_APP_HOST_TEST
    if(!audio){audio=createDeviceAlarmBackend(dev);speakerOwned=audio!=nullptr;}
#endif
    tickMeasured=false;previousPhases=SessionWriter::TickPause{};std::memset(previousDrops,0,sizeof(previousDrops));
    autoRecord=true;audioFailures=0;previous=lv_scr_act();status=Status{};focusId=0;ledUntil=lastAlert=alertSeen=0;visualAlertSent=false;lastUI=lastSensor=0;
    alarmSession=esp_random();if(!alarmSession)alarmSession=1;if(++alarmGeneration==0)++alarmGeneration;alarmSequence=0;std::memset(logged,0,sizeof(logged));notifications.begin(alarmSession,alarmGeneration);episodes.begin(alarmSession,alarmGeneration);
    model=new(std::nothrow) Model;scanner=model?new(std::nothrow) Coordinator(*model):nullptr;
    if(scanner)scanner->smartFocus=true;
    if(model)model->observeWindows([](void* context,const DetectionWindow& w){static_cast<PussySenseApp*>(context)->recordWindow(w);},this);
    if(!model||!scanner){delete scanner;scanner=nullptr;delete model;model=nullptr;
        failureScreen=lv_obj_create(nullptr);lv_obj_set_style_bg_color(failureScreen,lv_color_hex(0x1B101A),0);
        auto* text=lv_label_create(failureScreen);lv_label_set_text(text,"PussySense could not allocate memory.\nHold B to return.");lv_obj_set_width(text,290);lv_obj_set_style_text_color(text,lv_color_hex(0xFFF2E8),0);lv_obj_center(text);lv_scr_load(failureScreen);return;}
    baselineIO(false);ui.create(model);message("Ready. Start to listen; hold B to exit.");preferences(false);
}
bool PussySenseApp::baselineIO(bool write){
    if(!model||!sdReady())return false;
    SDLease lease(writer?nullptr:this);if(!writer&&!lease)return false;
    SavedBaseline saved{};
    if(write){
        saved.count=model->baselineCount;std::memcpy(saved.entries,model->baseline,sizeof(saved.entries));
        saved.checksum=checksum((uint8_t*)&saved,offsetof(SavedBaseline,checksum));
        if(!SD_MMC.exists("/pussysense")&&!SD_MMC.mkdir("/pussysense"))return false;
        File f=SD_MMC.open("/pussysense/baseline.tmp",FILE_WRITE);if(!f)return false;
        size_t n=f.write((uint8_t*)&saved,sizeof(saved));f.flush();f.close();if(n!=sizeof(saved))return false;
        // Keep a previous valid copy if the final rename fails or power is lost.
        SD_MMC.remove("/pussysense/baseline.bak");
        if(SD_MMC.exists(BasePath)&&!SD_MMC.rename(BasePath,"/pussysense/baseline.bak"))return false;
        return SD_MMC.rename("/pussysense/baseline.tmp",BasePath);
    }
    const char* paths[]={BasePath,"/pussysense/baseline.bak"};
    for(const char* path:paths){File f=SD_MMC.open(path,FILE_READ);if(!f)continue;
        bool ok=f.size()==sizeof(saved)&&f.read((uint8_t*)&saved,sizeof(saved))==sizeof(saved);f.close();
        if(!ok||saved.magic!=0x50534231||saved.count>Baselines||saved.checksum!=checksum((uint8_t*)&saved,offsetof(SavedBaseline,checksum)))continue;
        for(unsigned i=0;i<saved.count;++i){saved.entries[i].name[32]=0;for(char& c:saved.entries[i].name)if(c&&(uint8_t(c)<32||uint8_t(c)>126))c='?';}
        model->baselineCount=saved.count;std::memcpy(model->baseline,saved.entries,sizeof(saved.entries));return true;
    }return false;
}
void PussySenseApp::preferences(bool write){
    if(!write){model->enabledRules=AlertRules;status.alerts=2;status.alarm.silent=false;}
    Preferences store;if(!store.begin("pussysense",false)){message("Preferences unavailable; settings RAM only.");return;}
    if(write){SavedPreferences p;p.rules=model->enabledRules;p.alerts=status.alerts;p.silent=status.alarm.silent;p.volume=status.alarm.volume;p.checksum=preferenceChecksum(p);if(store.putBytes("settings",&p,sizeof(p))!=sizeof(p))message("Preferences save failed; settings RAM only.");}
    else{SavedPreferences p;size_t n=store.getBytesLength("settings");
        if(n==sizeof(p)&&store.getBytes("settings",&p,sizeof(p))==sizeof(p)&&validPreferences(p)){model->enabledRules=p.rules;if(p.rules&ManyNames)model->enabledRules|=BeaconBurst;if(p.rules&Impersonation)model->enabledRules|=KarmaPattern;status.alerts=p.alerts;status.alarm.silent=p.silent;status.alarm.volume=p.volume;}
        else{model->enabledRules=AlertRules;status.alerts=2;status.alarm.silent=false;if(n)message("Saved preferences invalid; alert defaults restored.");}
    }store.end();
}
bool PussySenseApp::exportSession(bool details){
    if(!model)return false;
    if(usb_msc_is_active()){message("Export failed: SD busy (USB storage).");return false;}
    if(SD_MMC.cardType()==CARD_NONE){message("Export failed: SD missing.");return false;}
    SDLease lease(writer?nullptr:this);if(!writer&&!lease){message("Export failed: SD owned by another app.");return false;}
    if(!SD_MMC.exists("/pussysense")&&!SD_MMC.mkdir("/pussysense")){message("Export failed: cannot create directory.");return false;}
    char path[80]{};bool free=false;for(unsigned i=0;i<8;++i){snprintf(path,sizeof(path),"/pussysense/session-%08lx-%s.json",(unsigned long)esp_random(),details?"local":"share");if(!SD_MMC.exists(path)){free=true;break;}}
    if(!free){message("Export failed: filename collisions.");return false;}
    const char*tmp="/pussysense/session.tmp";if(SD_MMC.exists(tmp)&&!SD_MMC.remove(tmp)){message("Export failed: stale temporary file.");return false;}
    File f=SD_MMC.open(tmp,FILE_WRITE);if(!f){message("Export failed: cannot open SD file.");return false;}
    bool ok=true;uint32_t hash=2166136261u;size_t bytes=0;auto put=[&](const char*t){size_t n=strlen(t);if(f.print(t)!=n)ok=false;bytes+=n;for(size_t i=0;i<n;++i){hash^=uint8_t(t[i]);hash*=16777619u;}};
    auto quoted=[&](const char*t){put("\"");char q[3]{};for(unsigned i=0;t[i]&&i<128;++i){unsigned char c=t[i];if(c=='"'||c=='\\'){q[0]='\\';q[1]=char(c);q[2]=0;}else{q[0]=c>=32&&c<127?char(c):'?';q[1]=0;}put(q);}put("\"");};char line[640];
    snprintf(line,sizeof(line),"{\"app\":\"PussySense\",\"schema\":2,\"privacy\":\"%s\",\"rules\":\"%s\",\"wifi_ms\":%llu,\"ble_ms\":%llu,\"ir_ms\":%llu,\"queue_drops\":%lu,\"oversized\":%lu,\"malformed\":%lu,\"store_drops\":%lu,\"replaced\":%lu,\"history_overwritten\":%lu,\"alert_history_overwritten\":%lu,\"observations\":[",details?"local_details":"anonymous_share",RulesVersion,(unsigned long long)model->listening[1],(unsigned long long)model->listening[2],(unsigned long long)model->listening[3],(unsigned long)scanner->drops(),(unsigned long)scanner->truncated(),(unsigned long)model->malformed,(unsigned long)model->discarded,(unsigned long)model->replaced,(unsigned long)model->archiveOverwritten,(unsigned long)model->alertHistoryOverwritten);put(line);
    auto entry=[&](const Entry&e){auto ev=evidence(*model,e);snprintf(line,sizeof(line),"{\"id\":%lu,\"medium\":\"%s\",\"kind\":%u,\"count\":%lu,\"first_ms\":%lu,\"last_ms\":%lu,\"time_quality\":\"uptime_ms\",\"channel\":%u,\"rssi\":%d,\"flags\":%u,\"earlier_flags\":%u,\"active\":%s,\"expected\":%s,\"event_type\":",(unsigned long)e.id,mediumName(e.obs.medium),unsigned(e.obs.kind),(unsigned long)e.count,(unsigned long)e.first,(unsigned long)e.last,e.obs.channel,e.obs.rssi,e.flags,e.evidenceFlags,ev.active?"true":"false",e.ignored?"true":"false");put(line);
        const char*kinds[]={"ap_advertisement","disconnect_frame","probe_request","ble_advertisement","infrared","pwngrid_advertisement"};quoted(unsigned(e.obs.kind)<6?kinds[unsigned(e.obs.kind)]:"unknown");put(",\"detect_source\":");quoted(e.obs.medium==Medium::Wifi?"passive_wifi_management":e.obs.medium==Medium::Ble?"passive_ble_advert":"ir_receiver");put(",\"confidence\":");quoted(confidenceName(ev.confidence));put(",\"reason\":");quoted(reason(e));put(",\"ordinary_explanation\":");quoted(explanation(e));snprintf(line,sizeof(line),",\"measured_count\":%lu,\"window_ms\":%lu,\"peer_count\":%u",(unsigned long)e.measuredCount,(unsigned long)e.windowMs,e.measuredPeers);put(line);
        if(details){put(",\"address\":");if(e.obs.medium==Medium::Ir)put("null");else{char mac[18];snprintf(mac,sizeof(mac),"%02x:%02x:%02x:%02x:%02x:%02x",e.obs.address[0],e.obs.address[1],e.obs.address[2],e.obs.address[3],e.obs.address[4],e.obs.address[5]);quoted(mac);}put(",\"name\":");quoted(e.obs.name);}put("}");};
    for(unsigned i=0;i<model->count+model->archiveCount;++i){if(i)put(",");entry(i<model->count?model->entries[i]:model->archived[i-model->count]);}
    put("],\"alerts\":[");for(unsigned i=0;i<model->alertCount;++i){if(i)put(",");entry(model->alertHistory[i]);}put("],\"export_clock\":");if(status.clockValid)quoted(status.clock);else put("null");put(",\"counter_notes\":\"malformed=parser rejected, cause unknown; replaced=bounded live eviction; history_overwritten=older observation evicted; alert_history_overwritten=retained alert loss; drops are explicit losses.\"}\n");f.flush();f.close();
    if(!ok){message("Export failed: short write (SD full or error).");return false;}
    File verify=SD_MMC.open(tmp,FILE_READ);if(!verify){message("Export failed: cannot reopen for verification.");return false;}uint32_t seen=2166136261u;size_t count=0;uint8_t chunk[64];while(count<bytes){size_t n=verify.read(chunk,std::min(sizeof(chunk),bytes-count));if(!n)break;for(size_t i=0;i<n;++i){seen^=chunk[i];seen*=16777619u;}count+=n;}bool valid=verify.size()==bytes&&count==bytes&&seen==hash;verify.close();
    if(!valid){message("Export failed: readback verification mismatch.");return false;}
    if(!SD_MMC.rename(tmp,path)){message("Export failed: final rename; temporary copy retained.");return false;}
    File finalFile=SD_MMC.open(path,FILE_READ);uint32_t finalHash=2166136261u;size_t finalCount=0;if(finalFile){while(finalCount<bytes){size_t n=finalFile.read(chunk,std::min(sizeof(chunk),bytes-finalCount));if(!n)break;for(size_t i=0;i<n;++i){finalHash^=chunk[i];finalHash*=16777619u;}finalCount+=n;}}bool finalOk=finalFile&&finalFile.size()==bytes&&finalCount==bytes&&finalHash==hash;finalFile.close();if(!finalOk){message("Export failed: final file verification mismatch.");return false;}
    char result[96];snprintf(result,sizeof(result),"Export successful: %s",path);message(result);return true;
}
void PussySenseApp::action(Action a,uint32_t id){
    lastUI=millis()-200;
    switch(a){
    case Action::SendFox:
        if(auto*e=model->find(id)){if(e->obs.kind!=Kind::Channel&&queueFoxTarget(alarmSession,*e,millis()))message("Opening PussyFox; fresh signal required.");else message("Target unavailable, stale or already queued.");}break;
    case Action::StartPause:
        cancelPreview();notifications.cancel();
        if(scanner->running()){scanner->pause();message("Paused. Results retained.");}
        else if(!scanner->start())message(scanner->error());else message("Listening. Wi-Fi and BLE alternate.");break;
    case Action::Stop:cancelPreview();notifications.cancel();finishAlarms();scanner->stop();focusId=0;model->focusedId=0;scanner->focus(0);message("Stopped. Previous Wi-Fi state restored.");break;
    case Action::Focus:
        cancelPreview();notifications.cancel();focusId=focusId?0:id;model->focusedId=focusId;scanner->focus(focusId);
        if(scanner->running()){scanner->pause();if(!scanner->start())message(scanner->error());}
        message(focusId?"Listening to this target. Other coverage reduced.":"Broad sweep restored.");break;
    case Action::Baseline:
        if(scanner->running()){message("Pause before saving a baseline.");break;}
        model->snapshot(millis());message(baselineIO(true)?"Baseline saved. Seen before does not mean safe.":"Baseline in RAM only; SD write unavailable.");break;
    case Action::ClearBaseline:
        if(scanner->running()){message("Pause before clearing the baseline.");break;}
        model->clearBaseline();message(baselineIO(true)?"Baseline cleared.":"RAM baseline cleared; saved copy unchanged.");break;
    case Action::Export:
    case Action::ExportDetails:
        if(scanner->running()){message("Pause before exporting the session.");break;}
        message("Saving...");ui.update(status);lv_timer_handler();exportSession(a==Action::ExportDetails);break;
    case Action::Alerts:status.alerts=(status.alerts+1)%3;status.alarm.silent=status.alerts<2;cancelPreview();notifications.cancel();message("Notification preference changed.");break;
    case Action::Profile:scanner->quiet=!scanner->quiet;break;
    case Action::Rules:{uint16_t mask=uint16_t(id);if(id==ManyNames)mask|=BeaconBurst;if(id==Impersonation)mask|=KarmaPattern;if(model->enabledRules&id)model->enabledRules&=~mask;else model->enabledRules|=mask;}break;
    case Action::Acknowledge:model->acknowledge(id);break;
    case Action::Ignore:if(auto* e=model->find(id)){model->expected(id,!e->ignored);message(e->ignored?"Marked expected for this observation.":"Expected mark removed.");}break;
    case Action::Silent:status.alarm.silent=!status.alarm.silent;if(!status.alarm.silent)status.alerts=2;cancelPreview();notifications.cancel();message(status.alarm.silent?"Silent on. Visual alerts remain active.":"Silent off. Audio requires an available backend.");break;
    case Action::Volume:cancelPreview();status.alarm.volume=uint8_t((status.alarm.volume+25)%125);break;
    case Action::Preview:{Outcome result=audio?preview(*audio,status.alarm,alarmGeneration,lowBattery()):Outcome::Unavailable;status.previewing=result==Outcome::Play;message(result==Outcome::Play?"Preview only. A or Back cancels.":result==Outcome::Busy?"Audio busy. Visual alerts remain active.":result==Outcome::LowBattery?"Preview unavailable: low battery.":"Audio unavailable. Visual alerts remain active.");}break;
    case Action::CancelPreview:if(status.previewing)cancelPreview();break;
    case Action::Snooze:cancelPreview();if(notifications.snoozing(millis())){notifications.cancelSnooze();message("Smart Snooze cancelled.");}else{notifications.snooze(millis());message("Smart Snooze 60s; new or doubled bursts still alert.");}break;
    case Action::RecordAlarms:if(status.recording){autoRecord=false;finishAlarms();}else{autoRecord=true;startAlarms();}break;
    case Action::Reset:
        if(scanner->isOpen()){message("Stop before starting a new session.");break;}
        {finishAlarms();cancelPreview();if(++alarmGeneration==0)++alarmGeneration;alarmSession=esp_random();if(!alarmSession)alarmSession=1;notifications.begin(alarmSession,alarmGeneration);episodes.begin(alarmSession,alarmGeneration);alarmSequence=0;std::memset(logged,0,sizeof(logged));Baseline saved[Baselines];unsigned n=model->baselineCount;uint16_t rules=model->enabledRules;std::memcpy(saved,model->baseline,sizeof(saved));model->reset();scanner->resetStatistics();model->baselineCount=n;model->enabledRules=rules;std::memcpy(model->baseline,saved,sizeof(saved));focusId=0;scanner->focus(0);alertSeen=0;visualAlertSent=false;ledUntil=lastAlert=0;message("New session ready. Baseline retained.");}break;
    default:break;
    }
    if(a==Action::Alerts||a==Action::Rules||a==Action::Silent||a==Action::Volume)preferences(true);
}

void PussySenseApp::cancelPreview(){audioQueued=0;ownAlarmPlaying=false;if(audio)audio->cancel(alarmGeneration);status.previewing=false;}
bool PussySenseApp::startAlarms(){
    if(!sdReady()||!acquireSD(this)){message("Alarm history unavailable: SD busy or missing.");return false;}
    card=new(std::nothrow) CardBackend;writer=card?new(std::nothrow) SessionWriter(*card):nullptr;
    bool ok=false;if(writer)for(unsigned i=0;i<8&&!ok;++i){uint32_t id=esp_random();if(id)ok=writer->beginAlarms(id,PUSSYKIT_FW_VERSION);}
    if(!ok){delete writer;writer=nullptr;delete card;card=nullptr;releaseSD(this);message("Storage limit / SD error. Archive SD sessions on a PC.");return false;}
    alarmSequence=0;seedRecording=true;
    writer->beginBeaconTotals(model->beaconRx);
    // Observer is installed before scanning, so the triggering window is retained.
    status.recording=true;message("Recording alarms and local BSSID samples.");return true;
}
void PussySenseApp::recordWindow(const DetectionWindow& w){
    // Called only in the foreground scanner drain/evaluate, never the RX callback.
    if(!writer&&autoRecord&&w.rule==ManyNames&&w.event==WindowEvent::Activated&&w.enabled&&!w.expected){
        if(!startAlarms())autoRecord=false;
    }
    if(writer)writer->sample(w);
}
void PussySenseApp::finishAlarms(){
    if(!writer)return;
    // Record actual current state at the boundary. Ending storage is not a clear.
    for(unsigned i=0;i<model->alarmEntryCount()&&alarmSequence<UINT32_MAX;++i){
        const auto& e=model->alarmEntry(i);auto ev=evidence(*model,e);
        const auto in=episodes.input(*model,e,millis());if(!in.active||!in.episode)continue;
        ev.active=true;ev.earlier=false;
        writer->tick();AlarmRecord record{};record.session=alarmSession;record.sequence=++alarmSequence;
        record.episode=in.episode;record.at=millis();record.evidence=ev;record.outcome=Outcome::None;
        writer->enqueue(record);
    }
    writer->endBeaconTotals(model->beaconRx);writer->wifiMs=model->listening[1];writer->bleMs=model->listening[2];
    writer->receiveDrops=scanner?scanner->drops():0;writer->oversized=scanner?scanner->truncated():0;
    bool ok=writer->finish();status.alarmDrops=writer->drops();delete writer;writer=nullptr;delete card;card=nullptr;
    releaseSD(this);status.recording=false;message(ok?"Alarm history saved. Read via PussyLoot / USB Dev.":"Partial alarm history retained; check storage.");
}
void PussySenseApp::persistAlarm(const RuleEvidence& ev,uint32_t episode,uint32_t now,Outcome outcome){
    if(!writer)return;
    if(alarmSequence==UINT32_MAX){finishAlarms();return;}
    AlarmRecord record;record.session=alarmSession;record.sequence=++alarmSequence;
    record.episode=episode;record.at=now;record.evidence=ev;record.outcome=outcome;
    writer->enqueue(record);
}
void PussySenseApp::serviceAudioQueue(uint32_t now){
    if(!audio)return;
    if(!audio->busy())ownAlarmPlaying=false;
    while(audioQueued){
        const auto request=audioQueue[0].request;
        const auto* entry=model->find(request.entry);
        const bool expired=uint32_t(now-request.queuedAt)>=4000;
        const bool valid=!expired&&request.generation==alarmGeneration&&entry&&!entry->ignored&&!entry->acknowledged
            &&!status.alarm.silent&&!lowBattery()&&(request.rules&model->enabledRules)&&audio->available();
        if(valid&&audio->busy())return;
        for(unsigned i=1;i<audioQueued;++i)audioQueue[i-1]=audioQueue[i];
        --audioQueued;
        if(!entry)continue;
        Outcome outcome=expired?Outcome::Expired:Outcome::Stale;
        if(valid){
            ownAlarmPlaying=audio->start(status.alarm.volume,request.generation);
            outcome=ownAlarmPlaying?Outcome::Play:Outcome::BackendFailure;
        }
        persistAlarm(evidence(*model,*entry),request.episode,now,outcome);
        if(ownAlarmPlaying)return;
    }
}
void PussySenseApp::alarmTick(uint32_t now){
    if(!writer&&autoRecord&&model->alertRevision!=alertSeen){
        if(!startAlarms())autoRecord=false;
    }
    serviceAudioQueue(now);
    notifications.retireInactive(*model); // Retain active dedupe; free expired identities.
    const char* feedback=nullptr;
    status.snoozing=notifications.snoozing(now);
    status.audioAvailable=audio&&audio->available();
    if(status.previewing&&(!audio||!audio->busy()))status.previewing=false;
    // Same newest-first order as the UI, with actionable alerts before history.
    // This is notification scheduling, never a new detector or threat score.
    const unsigned total=model->alarmEntryCount();unsigned order[ViewCapacity];
    auto entry=[&](unsigned i)->const Entry&{return model->alarmEntry(i);};
    auto priority=[&](const Entry&e){return model->attention(e)?(e.acknowledged?1:2):0;};
    for(unsigned i=0;i<total;++i)order[i]=i;
    std::sort(order,order+total,[&](unsigned a,unsigned b){const auto&left=entry(a);const auto&right=entry(b);unsigned lp=priority(left),rp=priority(right);return lp!=rp?lp>rp:left.id>right.id;});
    for(unsigned position=0;position<total;++position){
        const auto&e=entry(order[position]);
        auto in=episodes.input(*model,e,now);auto ev=evidence(*model,e);Logged*slot=nullptr;
        if(!in.active&&!ev.rules)continue;
        for(auto&item:logged)if(item.id==e.id){slot=&item;break;}
        if(!slot)for(auto&item:logged)if(!item.id){slot=&item;break;}
        // A still-visible inactive entry needs its dedupe state just as much as an active entry.
        if(!slot)for(auto&item:logged){
            bool visible=false;
            for(unsigned i=0;i<total;++i)if(entry(i).id==item.id){visible=true;break;}
            if(!visible){slot=&item;*slot=Logged{};break;}
        }
        if(!slot)continue;auto&seen=*slot;
        bool changed=seen.id!=e.id||seen.episode!=in.episode||seen.rules!=ev.rules||seen.active!=ev.active||seen.expected!=e.ignored||seen.acknowledged!=e.acknowledged;
        if(!changed){if(seedRecording&&ev.rules)persistAlarm(ev,in.episode,now,Outcome::None);continue;}
        if(in.active&&in.episode&&seen.episode!=in.episode&&model->confirmedEpisodes!=UINT32_MAX)++model->confirmedEpisodes;
        in.available=status.audioAvailable;in.busy=audio&&audio->busy();in.canQueue=ownAlarmPlaying&&audioQueued<AudioQueueSize;in.lowBattery=lowBattery();
        auto decision=notifications.evaluate(in,status.alarm);
        bool startFailed=false;
        if(decision.outcome==Outcome::Play){
            PlayRequest request;
            ownAlarmPlaying=notifications.take(request)&&audio&&audio->start(request.volume,request.generation);
            if(!ownAlarmPlaying){decision.outcome=Outcome::BackendFailure;startFailed=true;}
        }else if(decision.outcome==Outcome::Queued){
            audioQueue[audioQueued++].request=decision.request;
        }
        // One bounded status update per tick; never re-evaluate or replay an episode.
        if(!feedback)switch(decision.outcome){
        case Outcome::Play:feedback="Alarm: audio requested; sound not verified.";break;
        case Outcome::Snoozed:feedback="Alarm Snoozed: known evidence only; visual alerts active.";break;
        case Outcome::Silent:feedback="Alarm Silent: sound disabled; visual alerts active.";break;
        case Outcome::Queued:feedback="Alarm: audio queued.";break;
        case Outcome::Busy:feedback="Alarm Busy: audio occupied; visual alerts active.";break;
        case Outcome::BackendFailure:
        case Outcome::Unavailable:feedback=startFailed?"Alarm: audio start failed; visual alerts active.":"Alarm Unavailable: no audio backend; visual alerts active.";break;
        case Outcome::LowBattery:feedback="Alarm LowBattery: sound blocked; visual alerts active.";break;
        case Outcome::Cooldown:feedback="Alarm Cooldown: sound suppressed; visual alerts active.";break;
        default:break;
        }
        // Persist only alert evidence or an explicit notification outcome/state transition.
        if(ev.rules||decision.outcome!=Outcome::None)
            persistAlarm(ev,in.episode,now,decision.outcome);
        seen={e.id,in.episode,ev.rules,ev.active,e.ignored,e.acknowledged};
    }
    seedRecording=false;
    if(feedback&&std::strcmp(status.message,feedback)!=0)message(feedback);
    if(writer){uint32_t before=status.alarmDrops;status.alarmDrops=writer->drops();writer->tick();if(writer->failed()){autoRecord=false;finishAlarms();message("Alarm history stopped: storage write failure or limit.");}else if(status.alarmDrops>before)message("Alarm history lost records; see Controls.");}
}

void PussySenseApp::onRunning(){
    if(PussyKit::screenlock().locked()&&status.previewing)cancelPreview();
    if(!scanner||!model){lv_timer_handler();delay(5);return;}
    uint32_t now=millis();
    // Use the same boundary for the pause and its RX losses. Scanner work can
    // start recording, block on storage or change radio phases; its losses
    // belong to the next start-to-start interval, together with scannerMs.
    uint32_t dropTotals[15]{};scanner->receiveDropTotals(dropTotals);
    scanner->tick();uint32_t phaseAt=millis();
    if(tickMeasured){
        auto gap=previousPhases;gap.at=now;gap.pauseMs=now-previousTick;gap.waitMs=now-previousEnd;
        for(unsigned ch=1;ch<15;++ch)gap.rxDropDelta[ch]=dropTotals[ch]>=previousDrops[ch]?dropTotals[ch]-previousDrops[ch]:dropTotals[ch];
        if(writer)writer->sampleTick(gap);
    }
    std::memcpy(previousDrops,dropTotals,sizeof(previousDrops));previousTick=now;tickMeasured=true;
    previousPhases=SessionWriter::TickPause{};previousPhases.scannerMs=phaseAt-now;
    uint32_t id;Action a=ui.takeAction(id);if(a!=Action::None)action(a,id);
    auto& b=dev->button;
    if(b.Up.pressed())ui.move(-1);if(b.Down.pressed())ui.move(1);
    if(b.Left.pressed())ui.horizontal(-1);if(b.Right.pressed())ui.horizontal(1);
    if(b.A.pressed())ui.activate();if(b.B.pressed())ui.back();
    previousPhases.inputMs=millis()-phaseAt;phaseAt=millis();
    if(now-lastSensor>=1000){
#ifndef PUSSYSENSE_APP_HOST_TEST
        lastSensor=now;power_tick();status.battery=power_battery_pct();
        auto mask=dev->imu.update();status.imu=(mask&IMU_Class::sensor_mask_gyro)!=0;
        if(status.imu){const auto& data=dev->imu.getImuData();status.moving=std::fabs(data.gyro.x)+std::fabs(data.gyro.y)+std::fabs(data.gyro.z)>8.0f;}
        RTC_Time t;uint8_t seconds=0;
        status.clockValid=dev->rtc.readRegister(PCF8563_REG_SEC,&seconds,1)&&!(seconds&0x80)&&dev->rtc.getTime(t)&&dev->rtc.isTimeValid(t)&&t.year>=2024;
        if(status.clockValid)snprintf(status.clock,sizeof(status.clock),"%04u-%02u-%02u %02u:%02u:%02u",t.year,t.month,t.day,t.hour,t.min,t.sec);
    #endif
    }
    previousPhases.sensorMs=millis()-phaseAt;phaseAt=millis();
    if(audio){if(lowBattery())cancelPreview();audio->tick(now);if(audio->failures()!=audioFailures){audioFailures=audio->failures();message("Audio stopped: write failure or timeout.");}}
    alarmTick(now);
    previousPhases.alarmMs=millis()-phaseAt;phaseAt=millis();
    if(model->alertRevision!=alertSeen){alertSeen=model->alertRevision;
        if(status.alerts&&(!visualAlertSent||uint32_t(now-lastAlert)>=10000)){visualAlertSent=true;lastAlert=now;ledUntil=now+1200;

        }
    }
    pussysense_status_led(status.alerts&&int32_t(ledUntil-now)>0);
    if(now-lastUI>=200){lastUI=now;status.now=now;status.running=scanner->running();status.opened=scanner->isOpen();status.focused=focusId!=0;
        status.ir=scanner->irAvailable&&status.running;status.quiet=scanner->quiet;status.channel=scanner->channel();status.drops=scanner->drops();status.truncated=scanner->truncated();status.listening=scanner->listening();
        if(now-messageAt>6000)status.message[0]=0;
        if(scanner->error()[0])snprintf(status.message,sizeof(status.message),"%s",scanner->error());
        ui.update(status);
    }
    lv_timer_handler();previousEnd=millis();previousPhases.uiMs=previousEnd-phaseAt;delay(2);
}
void PussySenseApp::onClose(){
    cancelPreview();notifications.close();finishAlarms();
#ifndef PUSSYSENSE_APP_HOST_TEST
    if(speakerOwned){clearDeviceAlarmBackend(audio);delete audio;audio=nullptr;speakerOwned=false;}
#endif
    if(scanner){scanner->stop();delete scanner;scanner=nullptr;}
    pussysense_status_led(false);ui.destroy(previous);if(failureScreen){lv_scr_load(previous);lv_obj_del(failureScreen);failureScreen=nullptr;}delete model;model=nullptr;
}
}
