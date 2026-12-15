#pragma once
#include <cstdint>
namespace pkremote {
struct Input {
 uint32_t id=0,until=0;uint8_t kind=0,mask=0,originalMask=0,downSeen=0,upSeen=0;
 bool touch=false,physicalOverride=false,lease=false;int16_t x=0,y=0;
 bool live(uint32_t now)const{return id&&int32_t(now-until)<0;}
};
inline Input& state(){static Input value;return value;}
inline void physical(){auto& s=state();if(s.id||s.lease){s.mask=0;s.touch=false;s.physicalOverride=true;}}
inline void clear(){state()=Input{};}
inline bool button(uint8_t bit,uint32_t now){auto& s=state();if(!s.id||s.kind!=1)return false;bool on=s.live(now)&&!s.physicalOverride&&(s.mask&bit);if(s.originalMask&bit){if(on)s.downSeen|=bit;else s.upSeen|=bit;}return on;}
inline bool touch(uint32_t now,int&x,int&y){auto& s=state();if(!s.id||s.kind!=2)return false;bool on=s.live(now)&&!s.physicalOverride&&s.touch;if(on){s.downSeen=1;x=s.x;y=s.y;}else s.upSeen=1;return on;}
}
