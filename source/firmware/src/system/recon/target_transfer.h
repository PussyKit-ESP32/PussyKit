#pragma once
#include "../pussysense/sense_model.h"
namespace PussyRecon {
struct FoxTransfer {PussySense::Observation target{};uint32_t sourceSession=0,sourceEntry=0,requestedAt=0;};
// Foreground only, one copied transfer. No borrowed model pointers or disk data.
bool queueFoxTarget(uint32_t session,const PussySense::Entry&,uint32_t now);
bool foxTransferPending(uint32_t now);
bool consumeFoxTarget(FoxTransfer&,uint32_t now);
void cancelFoxTransfer();
bool seedFoxTarget(PussySense::Model&,const FoxTransfer&,uint32_t now,uint32_t& id);
}
