#pragma once
#include <cstdint>
#include "pot_discord.h"
namespace PussyPot {
// Main-loop-only bounded admission window. A full queue still consumes identity:
// absence of a local acknowledgement must never cause implicit resubmission.
class DeliveryGate {
 struct Id {uint32_t run=0,seq=0;}; Id ids[16]{};unsigned next=0;
public:
 bool admit(uint32_t run,uint32_t seq){for(const auto&i:ids)if(i.run==run&&i.seq==seq)return false;ids[next]={run,seq};next=(next+1)%16;return true;}
};
}
