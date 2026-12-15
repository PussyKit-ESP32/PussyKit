#pragma once
#include "recon_contracts.h"
#include "alarm_record.h"
namespace PussyRecon {
// One foreground owner. Backend keeps a single open file; no operations in RX callbacks.
struct StorageBackend {
 virtual ~StorageBackend()=default;
 virtual bool exists(const char*)=0;virtual bool mkdir(const char*)=0;
 virtual bool open(const char*)=0;virtual size_t write(const uint8_t*,size_t)=0;
 virtual void close()=0;virtual bool rename(const char*,const char*)=0;
 // Admission only; existing evidence is never automatically removed.
 virtual bool admitSession(){return true;}
};
class SessionWriter {
public:
 static constexpr uint32_t Limit=2*1024*1024;
 explicit SessionWriter(StorageBackend& io):io(io){}
 ~SessionWriter(){delete captures;delete windows;}
 SessionWriter(const SessionWriter&)=delete;SessionWriter&operator=(const SessionWriter&)=delete;
 size_t captureBufferBytes()const{return captures?sizeof(CaptureQueue):0;}
 bool begin(uint32_t id,bool capture,const char* firmware);
 bool beginAlarms(uint32_t id,const char* firmware);
 bool enqueue(const AlarmRecord& record);
 void sample(const PussySense::DetectionWindow& window);
 void beginBeaconTotals(const PussySense::BeaconRxTotal (&totals)[15]);
 void endBeaconTotals(const PussySense::BeaconRxTotal (&totals)[15]);
 bool enqueue(const Event& event);
 bool frame(const uint8_t*,size_t,uint32_t at,uint8_t channel);
 struct TickPause {
  uint32_t at=0,pauseMs=0,scannerMs=0,inputMs=0,sensorMs=0,alarmMs=0,uiMs=0,waitMs=0;
  uint32_t rxDropDelta[15]{};
 };
 void sampleTick(const TickPause& value){if(opened&&alarms&&!error&&value.pauseMs>maxPause.pauseMs)maxPause=value;}
 void tick();bool finish();
 bool active()const{return opened;}
 bool failed()const{return error;}
 const char* path()const{return directory;}
 uint32_t bytes()const{return written;}
 uint32_t records()const{return saved;}
 uint32_t drops()const{return raw?(captures?captures->drops():captureDrops):summaries.drops();}
 uint32_t receiveDrops=0,eventDrops=0,oversized=0;uint64_t wifiMs=0,bleMs=0;
private:
 StorageBackend& io;WriterQueue summaries;CaptureQueue* captures=nullptr;
 bool raw=false,alarms=false,opened=false,error=false;unsigned stalls=0;
 uint32_t written=0,saved=0,session=0,captureDrops=0;uint8_t channels[15]{};
 char directory[64]{},version[24]{};
 uint8_t packet[784]{};size_t packetSize=0,packetOffset=0;
 // Keep a fixed rolling sample in the alarm session. Diagnostics never consume
 // slots in the alarm queue or reduce its storage budget.
 struct WindowSamples {
  static constexpr unsigned Capacity=96;
  PussySense::DetectionWindow rows[Capacity]{};
  static constexpr unsigned PriorityCapacity=64;
  uint32_t nextAt[5][15]{},beaconSampleAt[15]{},seen=0,sampled=0,prioritySeen=0,ordinarySeen=0;
  uint32_t beaconSeen=0,beaconSampled=0,beaconOverwritten=0;
 };
 WindowSamples* windows=nullptr;
 struct ChannelSummary {
  PussySense::BeaconRxTotal rx{};
  uint32_t maxWindow=0,maxTick=0,full=0,untracked=0,missing=0;
  uint32_t warnings=0,alerts=0,cleared=0,below=0,waiting=0,disabled=0,expected=0;
  uint32_t sampled=0,skipped=0,overwritten=0;
 };
 ChannelSummary channelSummary[15]{};
 TickPause maxPause{};
 bool saveWindowSummary();
 bool saveWindows();
 bool manifest(bool complete,bool initial=false);bool all(const uint8_t*,size_t);
 bool start(uint32_t id,bool capture,bool alarm,const char* firmware);
 const char* dataFile()const{return raw?"capture.pcap":alarms?"alarms.jsonl":"observations.jsonl";}
 size_t append(const uint8_t*,size_t);
 static size_t sink(void*,const uint8_t*,size_t);
};
}
