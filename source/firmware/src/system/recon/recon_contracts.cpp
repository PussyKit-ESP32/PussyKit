#include "recon_contracts.h"
#include <cstring>
#include <cstdio>
#include <algorithm>
#include <limits>
namespace PussyRecon {
void Events::begin(uint32_t value){session=value;sequence=0;for(auto& s:slots){s.active=false;s.count=s.head=s.dropped=0; if(++s.generation==0)++s.generation;}}
bool Events::valid(Token t)const{return t.slot<Consumers&&session&&t.session==session&&slots[t.slot].active&&t.generation==slots[t.slot].generation;}
Token Events::subscribe(){if(!session)return {};for(unsigned i=0;i<Consumers;++i)if(!slots[i].active){auto&s=slots[i];s.active=true;s.head=s.count=s.dropped=0;if(++s.generation==0)++s.generation;return {session,s.generation,uint8_t(i)};}return {};}
bool Events::unsubscribe(Token t){if(!valid(t))return false;slots[t.slot].active=false;slots[t.slot].count=0;return true;}
bool Events::publish(const PussySense::Observation&o){if(!session||sequence==UINT32_MAX)return false;Event e{session,++sequence,o};for(auto&s:slots)if(s.active){if(s.count==Depth){if(s.dropped!=UINT32_MAX)++s.dropped;}else{s.events[(s.head+s.count)%Depth]=e;++s.count;}}return true;}
bool Events::pop(Token t,Event&e){if(!valid(t)||!slots[t.slot].count)return false;auto&s=slots[t.slot];e=s.events[s.head];s.head=(s.head+1)%Depth;--s.count;return true;}
uint32_t Events::drops(Token t)const{return valid(t)?slots[t.slot].dropped:0;}
void Target::clear(){*this=Target{};}
bool Target::select(uint32_t s,const PussySense::Entry&e){clear();if(!s||!e.id||(e.obs.medium!=PussySense::Medium::Wifi&&e.obs.medium!=PussySense::Medium::Ble))return false;session=s;id=e.id;medium=e.obs.medium;return update(s,e);}
bool Target::update(uint32_t s,const PussySense::Entry&e){if(s!=session||e.id!=id||e.obs.medium!=medium)return false;if(e.obs.rssi < -127||e.obs.rssi>=0){sample=false;head=count=0;at=e.last;return false;}if(sample&&e.last==at)return true;filtered=sample&&uint32_t(e.last-at)<5000?(filtered*3+e.obs.rssi)/4:e.obs.rssi;if(sample&&uint32_t(e.last-at)>=5000)head=count=0;at=e.last;sample=true;history[(head+count)%8]={at,filtered};if(count<8)++count;else head=(head+1)%8;return true;}
bool Target::selectEffective(uint32_t s,const PussySense::Entry&e){auto snapshot=e;snapshot.last=uint32_t(e.heardAt);return select(s,snapshot);}
bool Target::updateEffective(uint32_t s,const PussySense::Entry&e){auto snapshot=e;snapshot.last=uint32_t(e.heardAt);return update(s,snapshot);}
TargetState Target::state(uint32_t s,uint32_t now,bool listening)const{if(!id)return TargetState::Empty;if(s!=session)return TargetState::Expired;if(!listening)return TargetState::Paused;auto age=uint32_t(now-at);if(!sample||age>10000)return TargetState::Lost;return age>2500?TargetState::Waiting:TargetState::Live;}
bool Target::strength(int&dbm)const{if(!sample)return false;dbm=filtered;return true;}
bool Target::trend(uint32_t now,int&db)const{if(count<4||uint32_t(now-at)>2500)return false;const auto&old=history[head];if(uint32_t(now-old.at)>5000||uint32_t(at-old.at)<1500)return false;db=filtered-old.db;return true;}
unsigned Target::samples(uint32_t now,int*out,unsigned cap)const{if(!out||!sample||uint32_t(now-at)>2500)return 0;unsigned n=0;for(unsigned i=0;i<count&&n<cap;++i){const auto&s=history[(head+i)%8];if(uint32_t(now-s.at)<=5000)out[n++]=s.db;}return n;}
WifiFields inspect(const PussySense::Observation&o){WifiFields f;if(o.medium!=PussySense::Medium::Wifi||o.kind!=PussySense::Kind::AP)return f;f.available=true;f.channelKnown=o.channel>=1&&o.channel<=14;f.rssiKnown=o.rssi>=-127&&o.rssi<0;f.channel=o.channel;f.frequencyMhz=f.channelKnown?(o.channel==14?2484:uint16_t(2407+5*o.channel)):0;f.rssi=o.rssi;f.security=o.security;f.pmfCapable=o.security&PussySense::PMFCapable;f.pmfRequired=o.security&PussySense::PMFRequired;f.pmfCapableKnown=f.pmfCapable;f.pmfRequiredKnown=f.pmfRequired;std::memcpy(f.name,o.name,sizeof(f.name));f.name[32]=0;return f;}
size_t summary(char*out,size_t cap,const Event&e){if(!out||!cap||!e.session||!e.sequence)return 0;int n=std::snprintf(out,cap,"{\"schema\":1,\"session\":%lu,\"sequence\":%lu,\"time_quality\":\"uptime\",\"at_ms\":%lu,\"medium\":%u,\"kind\":%u,\"channel\":%u,\"rssi\":%d}\n",(unsigned long)e.session,(unsigned long)e.sequence,(unsigned long)e.observation.at,unsigned(e.observation.medium),unsigned(e.observation.kind),e.observation.channel,e.observation.rssi);if(n<0||size_t(n)>=cap){out[0]=0;return 0;}return size_t(n);}
bool WriterQueue::enqueue(const Event&e){if(count==8){if(dropped!=UINT32_MAX)++dropped;return false;}auto&r=records[(head+count)%8];r.size=summary(r.data,sizeof(r.data),e);r.offset=0;if(!r.size)return false;++count;return true;}
bool WriterQueue::enqueueText(const char*data,size_t size){if(count==8){if(dropped!=UINT32_MAX)++dropped;return false;}if(!data||!size||size>=sizeof(records[0].data))return false;auto&r=records[(head+count)%8];std::memcpy(r.data,data,size);r.size=size;r.offset=0;++count;return true;}
bool WriterQueue::drain(Write write,void*ctx){if(!write||!count)return false;auto&r=records[head];size_t remaining=r.size-r.offset,n=write(ctx,reinterpret_cast<const uint8_t*>(r.data)+r.offset,remaining);if(n>remaining)return false;r.offset+=n;if(r.offset==r.size){head=(head+1)%8;--count;}return n>0;}
bool CaptureQueue::push(const uint8_t*f,size_t n,uint32_t original,uint32_t sec,uint32_t us,bool epoch){if(!epoch||count==Depth){if(dropped!=UINT32_MAX)++dropped;return false;}auto&r=records[(head+count)%Depth];r.size=pcapRecord(r.data,sizeof(r.data),f,n,original,sec,us,Snaplen);if(!r.size){if(dropped!=UINT32_MAX)++dropped;return false;}++count;return true;}
bool CaptureQueue::pushRelative(const uint8_t*f,size_t n,uint32_t original,uint32_t sec,uint32_t us){return push(f,n,original,sec,us,true);}
size_t CaptureQueue::pop(uint8_t*out,size_t cap){if(!count||!out)return 0;auto&r=records[head];if(cap<r.size)return 0;std::memcpy(out,r.data,r.size);size_t n=r.size;head=(head+1)%Depth;--count;return n;}
static void le(uint8_t*p,uint32_t n,unsigned count=4){for(unsigned i=0;i<count;++i)p[i]=uint8_t(n>>(i*8));}
size_t pcapHeader(uint8_t*out,size_t cap,uint32_t snap){if(!out||cap<24||!snap)return 0;std::memset(out,0,24);le(out,0xa1b2c3d4);le(out+4,2,2);le(out+6,4,2);le(out+16,snap);le(out+20,105);return 24;}
size_t pcapRecord(uint8_t*out,size_t cap,const uint8_t*frame,size_t n,uint32_t original,uint32_t sec,uint32_t us,uint32_t snap){if(!out||!frame||!n||n>snap||n>UINT32_MAX||original<n||us>=1000000||cap<16||n>cap-16)return 0;le(out,sec);le(out+4,us);le(out+8,uint32_t(n));le(out+12,original);std::memcpy(out+16,frame,n);return n+16;}
}
