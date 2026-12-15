#pragma once
#include "recon_contracts.h"
namespace PussyRecon {
enum class WifiFilter:uint8_t {All,Open,Protected,Hidden,PmfUnknown,Count};
enum class WifiSort:uint8_t {Received,Strongest,Name,Recent,Count};
const char* filterName(WifiFilter);const char* sortName(WifiSort);
// Presentation-only. Never changes live model counts, Expected or enabled rules.
unsigned wifiList(const PussySense::Model&,WifiFilter,WifiSort,uint32_t* ids,unsigned capacity);
struct ChannelView {unsigned retained=0,recent=0,unknownChannel=0;uint64_t listenedMs=0;};
// Recent means heard within ten seconds of wall uptime, not channel utilization.
ChannelView channelView(const PussySense::Model&,uint8_t,uint32_t);
void wifiMeasurements(const WifiFields&,char* out,size_t capacity);
}
