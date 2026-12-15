#pragma once
#include "../pussysense/sense_model.h"
#include <cstdint>
#include <cstddef>
namespace PussyRecon {
struct Event { uint32_t session=0,sequence=0; PussySense::Observation observation{}; };
struct Token { uint32_t session=0,generation=0; uint8_t slot=255; };
// Caller owns synchronization; callbacks never use this consumer queue directly.
class Events {
public:
 static constexpr unsigned Consumers=3,Depth=8;
 void begin(uint32_t session);
 Token subscribe();
 bool unsubscribe(Token token);
 bool pop(Token token,Event& event);
 bool publish(const PussySense::Observation& observation);
 uint32_t drops(Token token)const;
private:
 struct Slot {Event events[Depth]{};uint32_t generation=0,dropped=0;unsigned head=0,count=0;bool active=false;};
 Slot slots[Consumers]{};uint32_t session=0,sequence=0;
 bool valid(Token t)const;
};
enum class TargetState { Empty,Live,Waiting,Lost,Paused,Expired };
class Target {
public:
 bool select(uint32_t session,const PussySense::Entry& e);
 bool update(uint32_t session,const PussySense::Entry& e);
 bool selectEffective(uint32_t session,const PussySense::Entry& e);
 bool updateEffective(uint32_t session,const PussySense::Entry& e);
 // Use the target channel's useful RX clock (BLE: useful BLE RX clock).
 TargetState state(uint32_t session,uint32_t now,bool listening)const;
 bool strength(int& dbm)const;
 // Difference between oldest and newest recent filtered samples, never distance.
 bool trend(uint32_t now,int& db)const;
 unsigned samples(uint32_t now,int* output,unsigned capacity)const;
 void clear();
private:
 struct Sample {uint32_t at;int db;}; Sample history[8]{};unsigned head=0,count=0;
 uint32_t session=0,id=0,at=0;int filtered=0;bool sample=false;PussySense::Medium medium=PussySense::Medium::All;
};
struct WifiFields { bool available=false,pmfCapable=false,pmfRequired=false,pmfCapableKnown=false,pmfRequiredKnown=false,channelKnown=false,rssiKnown=false;uint8_t channel=0;int8_t rssi=0;uint16_t security=0,frequencyMhz=0;char name[33]{}; };
WifiFields inspect(const PussySense::Observation& observation);
// Foreground-only queues; neither class may be called from radio interrupts.
class WriterQueue {
public:
 using Write=size_t(*)(void*,const uint8_t*,size_t);
 bool enqueue(const Event& event);
 bool enqueueText(const char* data,size_t size); // Validated serializer output, copied by value.
 bool drain(Write write,void* context); // Retains offset after short write; zero progress is retryable.
 unsigned pending()const{return count;}
 uint32_t drops()const{return dropped;}
 void reset(){*this=WriterQueue{};}
private:
 struct Record {char data[512]{};size_t size=0,offset=0;};Record records[8]{};
 unsigned head=0,count=0;uint32_t dropped=0;
};
class CaptureQueue {
public:
 static constexpr unsigned Depth=4,Snaplen=768;
 bool push(const uint8_t* frame,size_t captured,uint32_t original,uint32_t seconds,uint32_t microseconds,bool epochKnown);
 bool pushRelative(const uint8_t* frame,size_t captured,uint32_t original,uint32_t seconds,uint32_t microseconds);
 size_t pop(uint8_t* output,size_t capacity); // Small output buffer does not consume record.
 uint32_t drops()const{return dropped;}
 unsigned pending()const{return count;}
 void reset(){*this=CaptureQueue{};}
private:
 struct Record {uint8_t data[Snaplen+16]{};size_t size=0;};Record records[Depth]{};
 unsigned head=0,count=0;uint32_t dropped=0;
};
// Summary schema deliberately excludes names, MAC addresses and probe interests.
size_t summary(char* output,size_t capacity,const Event& event);
// PCAP bytes encode little endian IEEE802.11; timestamp is supplied by caller.
size_t pcapHeader(uint8_t* output,size_t capacity,uint32_t snaplen);
size_t pcapRecord(uint8_t* output,size_t capacity,const uint8_t* frame,size_t captured,uint32_t original,uint32_t seconds,uint32_t microseconds,uint32_t snaplen);
}
