#pragma once
#include "sense_model.h"
#include <cstddef>
namespace PussySense {
// Keep the legacy sound byte for the v1 layout and checksum.
// Version1 preserves an explicit zero rule mask / mute. Newly supported bits are not forced on.
struct SavedPreferences {uint32_t magic=0x50535031,version=1;uint16_t rules=AlertRules;uint8_t alerts=2,silent=0,legacySound=0,volume=25;uint16_t reserved=0;uint32_t checksum=0;};
inline uint32_t preferenceChecksum(const SavedPreferences&p){uint32_t h=2166136261u;const auto*b=reinterpret_cast<const uint8_t*>(&p);for(size_t i=0;i<offsetof(SavedPreferences,checksum);++i){h^=b[i];h*=16777619u;}return h;}
inline bool validPreferences(const SavedPreferences&p){return p.magic==0x50535031&&p.version==1&&!(p.rules&~AlertRules)&&p.alerts<=2&&p.silent<=1&&p.legacySound<4&&p.volume<=100&&!p.reserved&&p.checksum==preferenceChecksum(p);}
}
