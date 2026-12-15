#pragma once
#include "../../system/pussysense/sense_model.h"
#include <cstddef>
#include <cstdint>
namespace PussySnatcher {
struct CounterStorage {virtual ~CounterStorage()=default;virtual int read(unsigned slot,uint8_t*,size_t)=0;virtual bool write(unsigned slot,const uint8_t*,size_t)=0;};
enum class Attempt {Proposed,Simulated,Succeeded,Failed};
enum class Seen {Ignored,Known,Added,Full,StorageError};
// Exact BSSID identities are retained, never evicted or approximated. At the
// fixed lifetime capacity we stop instead of inventing uniqueness after restart.
class Ledger {
public:
 static constexpr unsigned Capacity=256,Bytes=40+Capacity*6+4;
 explicit Ledger(CounterStorage&s):storage(s){}
 bool open();Seen observe(const PussySense::Observation&);
 // Receipt ID is issued by the executor, not by scan/proposal/simulation paths.
 bool executedAttempt(uint64_t receipt,Attempt outcome);
 uint64_t targets()const{return state.targets;}uint64_t attempts()const{return state.attempts;}
 uint64_t nextReceipt()const{return state.lastReceipt==UINT64_MAX?0:state.lastReceipt+1;}
 bool healthy()const{return ready;}bool full()const{return state.used==Capacity;}
 static bool openAP(const PussySense::Observation&);
private:
 struct State {uint64_t revision=0,targets=0,attempts=0,lastReceipt=0;unsigned used=0;uint8_t addresses[Capacity][6]{};};
 CounterStorage&storage;State state{},staging{};uint8_t wire[Bytes]{},verified[Bytes]{};unsigned active=0;bool ready=false;
 bool commit();static void encode(const State&,uint8_t*);static bool decode(const uint8_t*,State&);
};
}
