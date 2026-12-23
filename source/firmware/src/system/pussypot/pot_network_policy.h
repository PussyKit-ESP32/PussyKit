#pragma once
#include <cstdint>
namespace PussyPot {
// Addresses are canonical network order: a.b.c.d = (a<<24)|(b<<16)|(c<<8)|d.
inline bool localSubnetPeer(uint32_t peer,uint32_t local,uint32_t mask){
 if(!mask||mask==0xffffffffu||!local||!peer)return false;
 uint32_t inverse=~mask;if((inverse&(inverse+1))!=0)return false;
 if((local>>24)==127||(local>>24)==0||(local>>24)>=224)return false;
 if((peer&mask)!=(local&mask))return false;
 uint32_t host=peer&inverse;
 return host!=0&&host!=inverse&&peer!=local;
}
}
