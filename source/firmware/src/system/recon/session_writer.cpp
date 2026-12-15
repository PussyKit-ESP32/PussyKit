#include "session_writer.h"
#include <algorithm>
#include <cstdio>
#include <new>
#include <cstring>
namespace PussyRecon {
bool SessionWriter::all(const uint8_t*p,size_t n){unsigned attempts=0;while(n&&attempts++<256){size_t got=io.write(p,n);if(!got||got>n)return false;p+=got;n-=got;}return n==0;}
bool SessionWriter::manifest(bool complete,bool initial){char path[96],line[1024];snprintf(path,sizeof(path),"%s/manifest-%s.json",directory,initial?"start":complete?"complete":"partial");
 int n=snprintf(line,sizeof(line),"{\"schema\":1,\"session\":%lu,\"firmware\":\"%s\",\"profile\":\"%s\",\"time_quality\":\"%s\",\"state\":\"%s\",\"records\":%lu,\"bytes\":%lu,\"drops\":%lu,\"event_drops\":%lu,\"receiver_drops\":%lu,\"oversized\":%lu,\"wifi_ms\":%llu,\"ble_ms\":%llu,\"snaplen\":768,\"linktype\":105,\"rules\":\"%s\",\"coverage_scope\":\"scanner_lifetime\",\"uptime_bits\":32,\"filter\":\"%s\",\"fcs\":\"excluded\"}\n",(unsigned long)session,version,raw?"raw_management":alarms?"alarm_summary":"summary",raw?"relative_uptime":"uptime",complete?"complete":"partial",(unsigned long)saved,(unsigned long)written,(unsigned long)drops(),(unsigned long)eventDrops,(unsigned long)receiveDrops,(unsigned long)oversized,(unsigned long long)wifiMs,(unsigned long long)bleMs,alarms?PussySense::RulesVersion:"PS-1.2",alarms?"alarm_state_and_notification":"beacon_probe_response_probe_disconnect");
 if(n<=0||size_t(n)>=sizeof(line)||!io.open(path))return false;bool ok=all(reinterpret_cast<const uint8_t*>(line),size_t(n));io.close();
 // Keep distinct initial/final manifests; never replace a previous file silently.
 return ok;}
bool SessionWriter::begin(uint32_t id,bool capture,const char*firmware){return start(id,capture,false,firmware);}
bool SessionWriter::beginAlarms(uint32_t id,const char*firmware){return start(id,false,true,firmware);}
bool SessionWriter::start(uint32_t id,bool capture,bool alarm,const char*firmware){if(opened||!id||!firmware||strlen(firmware)>=sizeof(version))return false;for(const char*p=firmware;*p;++p)if((*p<'a'||*p>'z')&&(*p<'0'||*p>'9')&&*p!='.'&&*p!='-')return false;
 delete windows;windows=nullptr;maxPause=TickPause{};
 for(auto& channel:channelSummary)channel=ChannelSummary{};
 session=id;raw=capture;alarms=alarm;error=false;stalls=written=saved=receiveDrops=eventDrops=oversized=0;wifiMs=bleMs=0;packetSize=packetOffset=0;summaries.reset();delete captures;captures=nullptr;captureDrops=0;memset(channels,0,sizeof(channels));strcpy(version,firmware);snprintf(directory,sizeof(directory),"/recon/sessions/s-%08lx",(unsigned long)id);
 if(io.exists(directory)||!io.admitSession())return false;if((!io.exists("/recon")&&!io.mkdir("/recon"))||(!io.exists("/recon/sessions")&&!io.mkdir("/recon/sessions"))||!io.mkdir(directory))return false;
 if(!manifest(false,true))return false;char path[96];snprintf(path,sizeof(path),"%s/%s.partial",directory,dataFile());if(!io.open(path))return false;
 if(raw){captures=new(std::nothrow) CaptureQueue;if(!captures){io.close();error=true;return false;}uint8_t h[24];size_t n=pcapHeader(h,sizeof(h),768);if(!all(h,n)){io.close();delete captures;captures=nullptr;error=true;return false;}written=n;}
 if(alarms)windows=new(std::nothrow) WindowSamples;
 opened=true;return true;}
bool SessionWriter::enqueue(const Event&e){return opened&&!raw&&!alarms&&!error&&summaries.enqueue(Event{session,e.sequence,e.observation});}
bool SessionWriter::enqueue(const AlarmRecord&r){if(!opened||!alarms||error)return false;AlarmRecord persisted=r;persisted.session=session;char line[512];size_t n=alarmSummary(line,sizeof(line),persisted);return n&&summaries.enqueueText(line,n);}
void SessionWriter::beginBeaconTotals(const PussySense::BeaconRxTotal (&totals)[15]){
 for(unsigned ch=1;ch<15;++ch)channelSummary[ch].rx=totals[ch];
}
void SessionWriter::endBeaconTotals(const PussySense::BeaconRxTotal (&totals)[15]){
 for(unsigned ch=1;ch<15;++ch){
  auto& rx=channelSummary[ch].rx;
  rx.received=totals[ch].received-rx.received;rx.dropped=totals[ch].dropped-rx.dropped;
 }
}
static void accumulate(uint32_t& counter,uint32_t count=1){counter+=std::min(count,UINT32_MAX-counter);}
void SessionWriter::sample(const PussySense::DetectionWindow& w){
 if(!opened||!alarms||error||!w.channel||w.channel>14)return;
 using PussySense::WindowEvent;
 using PussySense::BeaconDecision;
 const bool beacon=w.beacon.decision!=BeaconDecision::None;
 auto& summary=channelSummary[w.channel];
 if(beacon||w.rule==PussySense::ManyNames){
  summary.maxWindow=std::max(summary.maxWindow,w.listeningMs);
  summary.maxTick=std::max(summary.maxTick,w.beacon.maxTickMs);
  if(w.beacon.decision==BeaconDecision::Coverage){
   if(w.beacon.occupied==32)accumulate(summary.full);
   accumulate(summary.untracked,w.beacon.untracked);
  }else{
   if(w.apEntryMissing||w.beacon.decision==BeaconDecision::NoEntry)accumulate(summary.missing);
   if(w.enabled&&!w.expected&&((w.warningChanged&&w.warning)||(w.beacon.warningChanged&&
       (w.beacon.decision==BeaconDecision::Warning||w.beacon.decision==BeaconDecision::AwaitingSecond))))accumulate(summary.warnings);
   if(w.event==WindowEvent::Activated&&w.enabled&&!w.expected)accumulate(summary.alerts);
   if(w.event==WindowEvent::Cleared)accumulate(summary.cleared);
   if(!w.enabled)accumulate(summary.disabled);
   else if(w.expected)accumulate(summary.expected);
   else if(w.reached&&w.runs==1)accumulate(summary.waiting);
   else if(w.beacon.decision==BeaconDecision::BelowWarning||(!beacon&&!w.warning&&!w.reached))accumulate(summary.below);
  }
 }
 if(!windows){accumulate(summary.skipped);return;}
 auto& samples=*windows;
 if(samples.seen!=UINT32_MAX)++samples.seen;
 if(beacon&&samples.beaconSeen!=UINT32_MAX)++samples.beaconSeen;
 const bool priority=w.reached||w.event!=WindowEvent::Rate||w.beacon.warningChanged||w.warningChanged;
 const bool transition=w.event==WindowEvent::Activated||w.event==WindowEvent::Cleared||
     w.event==WindowEvent::KarmaConfirmed||w.event==WindowEvent::FocusStart||w.event==WindowEvent::FocusEnd||
     w.beacon.warningChanged||w.warningChanged;
 const unsigned rule=w.rule==PussySense::DisconnectBurst?0:w.rule==PussySense::ManyNames?1:
     w.rule==PussySense::KarmaPattern?3:w.beacon.decision==BeaconDecision::Coverage?4:2;
 auto& next=samples.nextAt[rule][w.channel];
 if(!transition){
  const bool sameBeaconWindow=beacon&&rule==2&&next&&samples.beaconSampleAt[w.channel]==w.at;
  if(next&&int32_t(w.at-next)<0&&
      ((!priority&&!sameBeaconWindow)||w.event==WindowEvent::KarmaPartial)){accumulate(summary.skipped);return;}
  next=w.at+5000;
  if(beacon&&rule==2)samples.beaconSampleAt[w.channel]=w.at;
 }
 if(samples.sampled==UINT32_MAX){accumulate(summary.skipped);return;}
 ++samples.sampled;
 accumulate(summary.sampled);
 if(beacon)++samples.beaconSampled;
 const unsigned index=priority?samples.prioritySeen++%WindowSamples::PriorityCapacity:
     WindowSamples::PriorityCapacity+samples.ordinarySeen++%(WindowSamples::Capacity-WindowSamples::PriorityCapacity);
 if(samples.rows[index].beacon.decision!=BeaconDecision::None)++samples.beaconOverwritten;
 if(samples.rows[index].channel)accumulate(channelSummary[samples.rows[index].channel].overwritten);
 samples.rows[index]=w;
}
static const char* beaconDecision(PussySense::BeaconDecision decision){
 using PussySense::BeaconDecision;
 switch(decision){
 case BeaconDecision::BelowWarning:return "below_warning";
 case BeaconDecision::Warning:return "warning";
 case BeaconDecision::AwaitingSecond:return "awaiting_second_window";
 case BeaconDecision::Alert:return "alert";
 case BeaconDecision::NoEntry:return "no_ap_entry";
 case BeaconDecision::Disabled:return "rule_disabled";
 case BeaconDecision::Expected:return "expected";
 case BeaconDecision::Coverage:return "channel_coverage";
 default:return "";
 }
}
bool SessionWriter::saveWindows(){
 if(!alarms)return true;
 char path[96],line[1152];
 snprintf(path,sizeof(path),"%s/windows.jsonl.partial",directory);
 if(!io.open(path))return false;
 const unsigned priority=windows?std::min(windows->prioritySeen,uint32_t(WindowSamples::PriorityCapacity)):0;
 const unsigned ordinary=windows?std::min(windows->ordinarySeen,uint32_t(WindowSamples::Capacity-WindowSamples::PriorityCapacity)):0;
 const unsigned count=priority+ordinary;
 const uint32_t seen=windows?windows->seen:0,sampled=windows?windows->sampled:0;
 const uint32_t beaconSeen=windows?windows->beaconSeen:0,beaconSampled=windows?windows->beaconSampled:0;
 auto write=[&](int n){return n>0&&size_t(n)<sizeof(line)&&all(reinterpret_cast<const uint8_t*>(line),size_t(n));};
 bool ok=write(snprintf(line,sizeof(line),"{\"window_schema\":1,\"session\":%lu,\"sampling_ms\":5000,\"capacity\":%u,\"candidates\":%lu,\"sampled\":%lu,\"retained\":%u,\"available\":%s,\"priority_retained\":%u,\"rx_queue_drops\":%lu,\"rx_drop_meaning\":\"receiver enqueue failed; scanner lifetime\",\"skipped\":%lu,\"overwritten\":%lu,\"beacon_candidates\":%lu,\"beacon_sampled\":%lu,\"beacon_skipped\":%lu,\"beacon_overwritten\":%lu}\n",
     (unsigned long)session,WindowSamples::Capacity,(unsigned long)seen,(unsigned long)sampled,
     count,windows?"true":"false",priority,(unsigned long)receiveDrops,(unsigned long)(seen-sampled),
     (unsigned long)(sampled-count),(unsigned long)beaconSeen,(unsigned long)beaconSampled,
     (unsigned long)(beaconSeen-beaconSampled),(unsigned long)(windows?windows->beaconOverwritten:0)));
 for(unsigned i=0;ok&&i<count;++i){
  const unsigned index=i<priority?(windows->prioritySeen-priority+i)%WindowSamples::PriorityCapacity:
      WindowSamples::PriorityCapacity+(windows->ordinarySeen-ordinary+i-priority)%(WindowSamples::Capacity-WindowSamples::PriorityCapacity);
  const auto& w=windows->rows[index];
  using PussySense::WindowEvent;
  using PussySense::BeaconDecision;
  const auto& b=w.beacon;
  const bool beacon=b.decision!=BeaconDecision::None;
  const char* decision=beacon?beaconDecision(b.decision):
      w.event==WindowEvent::FocusStart?"focus_start":w.event==WindowEvent::FocusEnd?"focus_end":
      w.event==WindowEvent::Activated?"activated":w.event==WindowEvent::Cleared?"cleared":
      w.event==WindowEvent::KarmaConfirmed?"karma_confirmed":
      w.event==WindowEvent::KarmaPartial?(w.count<3?"karma_needs_names":"karma_needs_clients"):
      (!w.entry&&w.rule!=PussySense::ManyNames)?"no_entry":!w.enabled?"rule_disabled":w.expected?"expected":
      w.active?"active":w.warning&&!w.reached?"warning":!w.reached?"below_rate":"awaiting_second_window";
  char bssid[24]="null";
  if(w.rule&&w.rule!=PussySense::ManyNames&&b.decision!=BeaconDecision::Coverage)snprintf(bssid,sizeof(bssid),"\"%02x:%02x:%02x:%02x:%02x:%02x\"",
      w.bssid[0],w.bssid[1],w.bssid[2],w.bssid[3],w.bssid[4],w.bssid[5]);
  int length=snprintf(line,sizeof(line),"{\"at_ms\":%lu,\"channel\":%u,\"channel_ms\":%llu,\"window_ms\":%lu,\"entry\":%lu,\"rule\":%u,\"bssid\":%s,\"count\":%u,\"deauth\":%u,\"disassoc\":%u,\"broadcast\":%u,\"peers\":%u,\"threshold_per_s\":%u,\"reached\":%s,\"runs\":%u,\"decision\":\"%s\"",
      (unsigned long)w.at,w.channel,(unsigned long long)w.channelMs,(unsigned long)w.listeningMs,
      (unsigned long)w.entry,w.rule,bssid,w.count,w.deauth,w.disassoc,w.broadcast,w.peers,
      w.threshold,w.reached?"true":"false",w.runs,decision);
  if(length<=0||size_t(length)>=sizeof(line)){ok=false;break;}
  if(beacon){
   const auto rate=w.listeningMs?uint64_t(w.count)*1000000/w.listeningMs:0;
   const int extra=snprintf(line+length,sizeof(line)-length,
       ",\"window_start_ms\":%lu,\"first_beacon_ms\":%lu,\"last_beacon_ms\":%lu,\"rate_milli_hz\":%llu,\"warn_per_s\":25,\"runs_before\":%u,\"warning_changed\":%s,\"transition\":\"%s\",\"radio_listen_ms\":%lu,\"max_tick_ms\":%lu,\"channel_enter_ms\":%lu,\"channel_exit_ms\":%lu,\"channel_visits\":%lu,\"channel_exits\":%lu,\"channel_rx\":%lu,\"channel_rx_drops\":%lu,\"channel_counted\":%lu,\"tracked_bssids\":%u,\"table_occupied\":%u,\"untracked_frames\":%lu",
       (unsigned long)b.start,(unsigned long)b.first,(unsigned long)b.last,(unsigned long long)rate,
       b.runsBefore,b.warningChanged?"true":"false",
       w.event==WindowEvent::Activated?"activated":w.event==WindowEvent::Cleared?"cleared":"none",
       (unsigned long)b.listenMs,(unsigned long)b.maxTickMs,(unsigned long)b.enteredAt,(unsigned long)b.exitedAt,
       (unsigned long)b.visits,(unsigned long)b.exits,(unsigned long)b.received,(unsigned long)b.dropped,
       (unsigned long)b.counted,b.tracked,b.occupied,(unsigned long)b.untracked);
   if(extra<0||size_t(extra)>=sizeof(line)-length){ok=false;break;}
   length+=extra;
  }
  if(w.rule==PussySense::ManyNames){
   const int extra=snprintf(line+length,sizeof(line)-length,",\"ap_entry_missing\":%s,\"warning\":%s,\"warning_changed\":%s",
       w.apEntryMissing?"true":"false",w.warning?"true":"false",w.warningChanged?"true":"false");
   if(extra<0||size_t(extra)>=sizeof(line)-length){ok=false;break;}
   length+=extra;
  }
  if(size_t(length)+2>sizeof(line)){ok=false;break;}
  line[length++]='}';line[length++]='\n';
  ok=write(length);
 }
 io.close();
 char finalPath[96];snprintf(finalPath,sizeof(finalPath),"%s/windows.jsonl",directory);
 return ok&&io.rename(path,finalPath);
}
bool SessionWriter::saveWindowSummary(){
 if(!alarms)return true;
 char path[96],line[640];
 snprintf(path,sizeof(path),"%s/windows-summary.jsonl.partial",directory);
 if(!io.open(path))return false;
 auto write=[&](int n){return n>0&&size_t(n)<sizeof(line)&&all(reinterpret_cast<const uint8_t*>(line),size_t(n));};
 bool ok=write(snprintf(line,sizeof(line),"{\"summary_schema\":1,\"session\":%lu,\"coverage_scope\":\"recording\",\"retention_capacity\":96}\n",(unsigned long)session));
 // The interval ends at at_ms; phases describe the preceding foreground loop.
 if(ok&&maxPause.pauseMs){
  ok=write(snprintf(line,sizeof(line),"{\"event\":\"max_tick_pause\",\"at_ms\":%lu,\"pause_ms\":%lu,\"scanner_ms\":%lu,\"input_ms\":%lu,\"sensor_ms\":%lu,\"alarm_ms\":%lu,\"ui_ms\":%lu,\"wait_ms\":%lu,\"rx_drop_delta\":[",
   (unsigned long)maxPause.at,(unsigned long)maxPause.pauseMs,(unsigned long)maxPause.scannerMs,
   (unsigned long)maxPause.inputMs,(unsigned long)maxPause.sensorMs,(unsigned long)maxPause.alarmMs,
   (unsigned long)maxPause.uiMs,(unsigned long)maxPause.waitMs));
  for(unsigned ch=1;ok&&ch<15;++ch)ok=write(snprintf(line,sizeof(line),"%s{\"channel\":%u,\"drops\":%lu}",ch==1?"":",",ch,(unsigned long)maxPause.rxDropDelta[ch]));
  if(ok)ok=write(snprintf(line,sizeof(line),"]}\n"));
 }
 for(unsigned ch=1;ok&&ch<15;++ch){
  const auto& s=channelSummary[ch];
  ok=write(snprintf(line,sizeof(line),"{\"channel\":%u,\"beacon_rx\":%lu,\"beacon_rx_drops\":%lu,\"max_window_ms\":%lu,\"max_tick_ms\":%lu,\"full_beacon_table_windows\":%lu,\"untracked_beacons\":%lu,\"missing_ap_entry\":%lu,\"warnings\":%lu,\"alerts\":%lu,\"cleared\":%lu,\"below_rate\":%lu,\"awaiting_second\":%lu,\"rule_disabled\":%lu,\"expected\":%lu,\"sampled\":%lu,\"skipped\":%lu,\"overwritten\":%lu}\n",
      ch,(unsigned long)s.rx.received,(unsigned long)s.rx.dropped,(unsigned long)s.maxWindow,
      (unsigned long)s.maxTick,(unsigned long)s.full,(unsigned long)s.untracked,(unsigned long)s.missing,
      (unsigned long)s.warnings,(unsigned long)s.alerts,(unsigned long)s.cleared,(unsigned long)s.below,
      (unsigned long)s.waiting,(unsigned long)s.disabled,(unsigned long)s.expected,(unsigned long)s.sampled,
      (unsigned long)s.skipped,(unsigned long)s.overwritten));
 }
 io.close();
 char finalPath[96];snprintf(finalPath,sizeof(finalPath),"%s/windows-summary.jsonl",directory);
 return ok&&io.rename(path,finalPath);
}
bool SessionWriter::frame(const uint8_t*p,size_t n,uint32_t at,uint8_t channel){if(!opened||!raw||error)return false;if(channel<15)channels[channel]=1;return captures&&captures->pushRelative(p,n,uint32_t(n),at/1000,(at%1000)*1000);}
size_t SessionWriter::append(const uint8_t*p,size_t n){if(error||!opened)return 0;if(n>Limit-written){error=true;return 0;}size_t got=io.write(p,n);if(got>n){error=true;return 0;}if(!got){if(++stalls>=3)error=true;return 0;}stalls=0;written+=uint32_t(got);return got;}
size_t SessionWriter::sink(void*ctx,const uint8_t*p,size_t n){return static_cast<SessionWriter*>(ctx)->append(p,n);}
void SessionWriter::tick(){if(!opened||error)return;for(unsigned budget=0;budget<4&&!error;++budget){if(raw){if(!packetSize){packetSize=captures->pop(packet,sizeof(packet));packetOffset=0;if(!packetSize)break;}size_t remaining=packetSize-packetOffset;size_t got=append(packet+packetOffset,remaining>256?256:remaining);if(!got)break;packetOffset+=got;if(packetOffset==packetSize){packetSize=0;++saved;}}
 else{unsigned before=summaries.pending();if(!before)break;bool progress=summaries.drain(sink,this);if(summaries.pending()<before)++saved;if(!progress)break;}}}
bool SessionWriter::finish(){if(!opened)return false;for(unsigned budget=0;budget<64&&!error&&(raw?(packetSize||captures->pending()):summaries.pending());++budget)tick();bool complete=!error&&!(raw?(packetSize||captures->pending()):summaries.pending());io.close();opened=false;
 if(complete){char from[96],to[96];snprintf(from,sizeof(from),"%s/%s.partial",directory,dataFile());snprintf(to,sizeof(to),"%s/%s",directory,dataFile());complete=io.rename(from,to);}
 const bool windowsSaved=saveWindows();
 const bool diagnostics=saveWindowSummary()&&windowsSaved;
 error=!complete;bool meta=manifest(complete);error=error||!meta;if(captures){captureDrops=captures->drops();delete captures;captures=nullptr;}packetSize=packetOffset=0;return complete&&meta&&diagnostics;}
}
