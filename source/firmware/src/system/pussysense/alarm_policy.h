#pragma once
#include <cstdint>
#include "sense_model.h"
namespace PussySense {
struct AlarmSettings {uint8_t volume=25;bool silent=true;};
enum class Outcome:uint8_t {None,Play,Silent,Cooldown,Expected,Acknowledged,LowBattery,Busy,Unavailable,Stale,Capacity,Invalid,Snoozed,Queued,Expired,BackendFailure,Count};
const char* outcomeName(Outcome);
struct AlarmInput {
 uint32_t session=0,generation=0,entry=0,episode=0,now=0;
 uint32_t measuredCount=0,windowMs=0;uint16_t rules=0;bool active=false,acknowledged=false,expected=false,lowBattery=false,available=false,busy=false,canQueue=false;
};
struct PlayRequest {uint32_t generation=0,entry=0,episode=0;uint8_t volume=0;uint16_t rules=0;uint32_t queuedAt=0;};
struct AlarmDecision {Outcome outcome=Outcome::None;PlayRequest request{};};
// Foreground only. Suppressions consume the episode; no deferred queue/replay.
class NotificationPolicy {
public:
 static constexpr unsigned Records=256;static constexpr uint32_t CooldownMs=10000;
 void begin(uint32_t session,uint32_t generation);
 void retireInactive(const Model&);
 void snooze(uint32_t now);void cancelSnooze(){snoozeActive=false;}
 bool snoozing(uint32_t now)const{return snoozeActive&&uint32_t(now-snoozeAt)<60000;}
 AlarmDecision evaluate(const AlarmInput&,const AlarmSettings&);
 bool take(PlayRequest&);void cancel(){pending=false;}
 void close(){cancel();session=generation=0;}
 uint32_t count(Outcome o)const{return unsigned(o)<unsigned(Outcome::Count)?counters[unsigned(o)]:0;}
private:
 struct Record {uint32_t entry=0,episode=0;uint16_t rules=0;uint32_t measuredCount=0,windowMs=0;};Record records[Records]{},snoozed[Records]{};
 uint32_t snoozeAt=0;bool snoozeActive=false;
 uint32_t counters[unsigned(Outcome::Count)]{},session=0,generation=0,lastPlay[16]{};
 uint16_t played=0;
 bool pending=false;PlayRequest request{};
 AlarmDecision result(Outcome);
};
// Bounded adapter: raw active rules define episodes, independently of Expected/ack.
// No entry pointers retained. An additional rule starts a new attention episode.
class AttentionEpisodes {
public:
 void begin(uint32_t session,uint32_t generation);
 AlarmInput input(const Model&,const Entry&,uint32_t now);
private:
 struct Slot {uint32_t id=0,episode=0;uint16_t active=0;uint32_t measuredCount=0,windowMs=0;};Slot slots[Capacity+14]{};
 uint32_t session=0,generation=0,nextEpisode=0;
};
// Cooperative backend boundary, exercised with a fake backend. No speaker driver.
struct AlarmBackend {
 virtual ~AlarmBackend()=default;
 virtual bool available()const=0;virtual bool busy()const=0;
 virtual bool start(uint8_t volume,uint32_t generation)=0;
 virtual void cancel(uint32_t generation)=0;
 virtual void tick(uint32_t){};virtual void suspend(){};virtual uint32_t failures()const{return 0;}
};
Outcome preview(AlarmBackend&,const AlarmSettings&,uint32_t generation,bool lowBattery);
}
