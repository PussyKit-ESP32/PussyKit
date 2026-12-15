#include "snatcher_ledger.h"
#include <cstring>
#include <algorithm>
namespace PussySnatcher {
namespace {
uint32_t checksum(const uint8_t*p,size_t n){uint32_t h=2166136261u;while(n--){h^=*p++;h*=16777619u;}return h;}
void put(uint8_t*p,uint64_t v,unsigned n){for(unsigned i=0;i<n;++i)p[i]=uint8_t(v>>(8*i));}
uint64_t get(const uint8_t*p,unsigned n){uint64_t v=0;for(unsigned i=0;i<n;++i)v|=uint64_t(p[i])<<(8*i);return v;}
bool address(const uint8_t*p){uint8_t any=0;for(unsigned i=0;i<6;++i)any|=p[i];return any&&!(p[0]&1);}
}
bool Ledger::openAP(const PussySense::Observation&o){return o.medium==PussySense::Medium::Wifi&&o.kind==PussySense::Kind::AP&&o.channel>=1&&o.channel<=14&&address(o.address)&&!(o.security&(PussySense::Privacy|PussySense::WPA|PussySense::RSN|PussySense::SAE|PussySense::OWE));}
void Ledger::encode(const State&s,uint8_t*p){std::memset(p,0,Bytes);put(p,0x32534b50,4);put(p+4,1,2);put(p+6,s.used,2);put(p+8,s.revision,8);put(p+16,s.targets,8);put(p+24,s.attempts,8);put(p+32,s.lastReceipt,8);std::memcpy(p+40,s.addresses,sizeof(s.addresses));put(p+Bytes-4,checksum(p,Bytes-4),4);}
bool Ledger::decode(const uint8_t*p,State&s){if(get(p,4)!=0x32534b50||get(p+4,2)!=1||get(p+Bytes-4,4)!=checksum(p,Bytes-4))return false;s.used=unsigned(get(p+6,2));s.revision=get(p+8,8);s.targets=get(p+16,8);s.attempts=get(p+24,8);s.lastReceipt=get(p+32,8);if(!s.revision||s.used>Capacity||s.targets!=s.used||s.attempts>s.lastReceipt)return false;std::memcpy(s.addresses,p+40,sizeof(s.addresses));for(unsigned i=0;i<s.used;++i){if(!address(s.addresses[i]))return false;for(unsigned j=0;j<i;++j)if(!std::memcmp(s.addresses[i],s.addresses[j],6))return false;}return true;}
bool Ledger::open(){ready=false;int a=storage.read(0,wire,Bytes),b=storage.read(1,verified,Bytes);bool av=a==int(Bytes)&&decode(wire,state),bv=b==int(Bytes)&&decode(verified,staging);
 if(!av&&!bv){if(a||b)return false;active=1;staging=state;ready=true;return commit();}
 if(av&&bv&&state.revision==staging.revision&&std::memcmp(wire,verified,Bytes))return false;
 if(bv&&(!av||staging.revision>state.revision)){state=staging;active=1;}else active=0;ready=true;return true;}
bool Ledger::commit(){if(!ready||state.revision==UINT64_MAX){ready=false;return false;}staging.revision=state.revision+1;encode(staging,wire);unsigned next=1-active;if(!storage.write(next,wire,Bytes)||storage.read(next,verified,Bytes)!=int(Bytes)||std::memcmp(wire,verified,Bytes)){ready=false;return false;}state=staging;active=next;return true;}
Seen Ledger::observe(const PussySense::Observation&o){if(!openAP(o))return Seen::Ignored;if(!ready)return Seen::StorageError;for(unsigned i=0;i<state.used;++i)if(!std::memcmp(state.addresses[i],o.address,6))return Seen::Known;if(full())return Seen::Full;staging=state;std::memcpy(staging.addresses[staging.used++],o.address,6);++staging.targets;return commit()?Seen::Added:Seen::StorageError;}
bool Ledger::executedAttempt(uint64_t receipt,Attempt outcome){if(outcome==Attempt::Proposed||outcome==Attempt::Simulated)return true;if(outcome!=Attempt::Succeeded&&outcome!=Attempt::Failed)return false;if(!ready||!receipt)return false;if(receipt<=state.lastReceipt)return true;if(state.attempts==UINT64_MAX)return false;staging=state;staging.lastReceipt=receipt;++staging.attempts;return commit();}
}
