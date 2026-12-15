#pragma once
#include <cstddef>
#include <cstdint>
#include <algorithm>
namespace pkdev {
// Each write callback must be nonblocking. Yield between packets so the USB
// task can drain its FIFO; never keep the UI here longer than the time budget.
template<class Clock,class Connected,class Write,class Yield>
size_t pump(const uint8_t* data,size_t size,Clock now,Connected connected,Write write,Yield pause){
 const uint32_t begin=now();size_t sent=0;
 while(sent<size && connected() && uint32_t(now()-begin)<12){
  sent+=write(data+sent,std::min(size_t(64),size-sent));
  if(sent<size)pause();
 }
 return sent;
}
inline bool stalled(uint32_t now,uint32_t last){return uint32_t(now-last)>=1000;}
}
