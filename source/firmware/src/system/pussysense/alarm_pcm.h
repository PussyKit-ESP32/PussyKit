#pragma once
#include "alarm_policy.h"
#include <cstddef>
namespace PussySense {
struct PcmSink {
 virtual ~PcmSink()=default;
 virtual bool available()const=0;
 virtual bool occupied()const=0;
 virtual bool begin()=0;
 // Stereo signed-16 frames; zero is backpressure, negative is failure.
 virtual int write(const int16_t*,unsigned frames)=0;
 virtual void end()=0;
};
// Bounded pump: up to 16 small writes per tick, stops on DMA backpressure.
// Production uses an independent worker, outside radio/UI timing.
class PcmAlarm final:public AlarmBackend {
public:
 explicit PcmAlarm(PcmSink& sink):sink(sink){}
 ~PcmAlarm(){stop();}
 bool available()const override{return sink.available();}
 bool busy()const override{return playing||sink.occupied();}
 bool start(uint8_t,uint32_t)override;
 void cancel(uint32_t)override;
 void tick(uint32_t now)override;
 void suspend()override{stop();}
 uint32_t failures()const{return failed;}
 static constexpr unsigned Rate=22050,DmaCount=8,DmaFrames=256;
private:
 static constexpr unsigned Chunk=128;
 PcmSink&sink;int16_t pcm[Chunk*2]{};
 unsigned frame=0,pending=0,offset=0;uint8_t volume=0;
 uint32_t generation=0,started=0,drainAt=0,failed=0;
 bool playing=false,clockStarted=false,draining=false;
 void stop();void fail();void generate();
};
}
