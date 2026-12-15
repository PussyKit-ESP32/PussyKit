#include "alarm_policy.h"
#include <cstring>
namespace PussySense {
namespace {
void increment(uint32_t& n){if(n!=UINT32_MAX)++n;}
// Exact rational comparison: no rounded rate, floating point or 64-bit overflow.
bool doubled(uint32_t count,uint32_t window,uint32_t previous,uint32_t previousWindow){if(!previous||window<1000||previousWindow<1000)return false;uint64_t base=uint64_t(previous)*window;return base<=UINT64_MAX/2&&uint64_t(count)*previousWindow>=base*2;}
}
const char* outcomeName(Outcome o){const char*n[]={"none","play","silent","cooldown","expected","acknowledged","low_battery","busy","unavailable","stale","capacity","invalid","snoozed","queued","expired","backend_failure"};return unsigned(o)<unsigned(Outcome::Count)?n[unsigned(o)]:"invalid";}
void NotificationPolicy::begin(uint32_t s,uint32_t g){
 // Reset in place: a temporary 256-record policy exceeds the ESP32 task stack.
 for(auto&r:records)r=Record{};for(auto&r:snoozed)r=Record{};for(auto&c:counters)c=0;
 snoozeAt=0;played=0;std::memset(lastPlay,0,sizeof(lastPlay));snoozeActive=pending=false;request=PlayRequest{};session=s;generation=g;
}
void NotificationPolicy::retireInactive(const Model&m){for(auto&r:records){if(!r.entry)continue;const auto*e=m.find(r.entry);if(!e||!m.recent(*e)||!(e->flags&m.enabledRules&AlertRules))r=Record{};}}
void NotificationPolicy::snooze(uint32_t now){std::memcpy(snoozed,records,sizeof(records));snoozeAt=now;snoozeActive=true;cancel();}
AlarmDecision NotificationPolicy::result(Outcome o){increment(counters[unsigned(o)]);AlarmDecision d;d.outcome=o;return d;}
AlarmDecision NotificationPolicy::evaluate(const AlarmInput&i,const AlarmSettings&s){
 if(!session||!generation||i.session!=session||i.generation!=generation)return result(Outcome::Stale);
 if(!i.active||!i.rules)return {};
 if(!i.entry||!i.episode)return result(Outcome::Invalid);
 Record*slot=nullptr;for(auto&r:records)if(r.entry==i.entry){slot=&r;break;}
 if(slot&&slot->episode==i.episode)return {};
 if(slot&&i.episode<slot->episode)return result(Outcome::Stale);
 if(!slot)for(auto&r:records)if(!r.entry){slot=&r;break;}
 // Never evict an active/consumed identity. New identities fail closed until reset.
 if(!slot)return result(Outcome::Capacity);
 *slot={i.entry,i.episode,i.rules,i.measuredCount,i.windowMs};
 if(i.expected)return result(Outcome::Expected);if(i.acknowledged)return result(Outcome::Acknowledged);
 if(s.silent)return result(Outcome::Silent);
 // Only previously known identities/rules may be snoozed. New evidence always escapes.
 if(snoozing(i.now))for(const auto&r:snoozed)if(r.entry==i.entry&&!(i.rules&~r.rules)&&!(doubled(i.measuredCount,i.windowMs,r.measuredCount,r.windowMs)))return result(Outcome::Snoozed);
 if(i.lowBattery)return result(Outcome::LowBattery);
 if(!i.available)return result(Outcome::Unavailable);if(pending||(i.busy&&!i.canQueue))return result(Outcome::Busy);
 if(s.volume>100)return result(Outcome::Invalid);
 uint16_t eligible=0;
 for(unsigned bit=0;bit<16;++bit){
     const uint16_t rule=uint16_t(1u<<bit);
     if((i.rules&rule)&&(!(played&rule)||uint32_t(i.now-lastPlay[bit])>=CooldownMs))eligible|=rule;
 }
 if(!eligible)return result(i.busy?Outcome::Busy:Outcome::Cooldown);
 for(unsigned bit=0;bit<16;++bit)if(eligible&(1u<<bit))lastPlay[bit]=i.now;
 played|=eligible;
 pending=!i.busy;
 request={generation,i.entry,i.episode,s.volume,eligible,i.now};
 auto d=result(i.busy?Outcome::Queued:Outcome::Play);d.request=request;return d;
}
bool NotificationPolicy::take(PlayRequest&out){if(!pending)return false;out=request;pending=false;return true;}
void AttentionEpisodes::begin(uint32_t s,uint32_t g){*this=AttentionEpisodes{};session=s;generation=g;}
AlarmInput AttentionEpisodes::input(const Model&m,const Entry&e,uint32_t now){
 AlarmInput out;out.session=session;out.generation=generation;out.entry=e.id;out.now=now;out.expected=e.ignored;out.acknowledged=e.acknowledged;
 uint16_t active=m.recent(e)?uint16_t(e.flags&m.enabledRules&AlertRules):0;out.active=active!=0;out.rules=active;
 Slot*slot=nullptr;for(auto&s:slots)if(s.id==e.id){slot=&s;break;}
 if(!slot&&!active)return out;
 if(!slot)for(auto&s:slots)if(!m.liveAlarmIdentity(s.id)){slot=&s;*slot={e.id,0,0};break;}
 if(!slot)return out;
 if(active&&(!slot->active||(active&~slot->active))){if(nextEpisode!=UINT32_MAX)slot->episode=++nextEpisode;else slot->episode=0;}
 // Only quantitative burst evidence can escalate; retain the peak anchor until inactive.
 const uint16_t quantified=DisconnectBurst|PairingBurst|ProbeBurst|ManyNames|BeaconBurst;
 uint32_t count=(active&quantified)&&e.windowMs>=1000?e.measuredCount:0,window=count?e.windowMs:0;
 if(active==slot->active&&doubled(count,window,slot->measuredCount,slot->windowMs)){if(nextEpisode!=UINT32_MAX)slot->episode=++nextEpisode;else slot->episode=0;slot->measuredCount=count;slot->windowMs=window;}
 else if(active!=slot->active||!slot->measuredCount){slot->measuredCount=count;slot->windowMs=window;}
 slot->active=active;out.measuredCount=count;out.windowMs=window;out.episode=slot->episode;return out;
}
Outcome preview(AlarmBackend&b,const AlarmSettings&s,uint32_t generation,bool low){
 if(!generation||s.volume>100)return Outcome::Invalid;
 if(low)return Outcome::LowBattery;if(!b.available())return Outcome::Unavailable;if(b.busy())return Outcome::Busy;
 return b.start(s.volume,generation)?Outcome::Play:Outcome::Unavailable;
}
}
