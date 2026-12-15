#pragma once
#include "wifi_details.h"
#include "wifi_view.h"
#include "../pussysense/sense_coordinator.h"
#include "../../ui/pussykit/recon_ui.h"
namespace PussyRecon {
struct WifiInspectorRecord {
 uint32_t id=0,at=0;
 WifiDetails details{};
 PussySense::WifiRxMetadata rx{};
};
class WifiInspectorCache {
public:
 // Model has a 32-entry Wi-Fi quota, including non-AP observations.
 static constexpr unsigned Capacity=32;
 WifiInspectorRecord records[Capacity]{};
 void update(const PussySense::Model&,const PussySense::Entry&,const uint8_t*,size_t,const PussySense::WifiRxMetadata&);
 const WifiInspectorRecord* find(uint32_t id)const;
};
static_assert(sizeof(WifiInspectorCache)<=4096,"Inspector sidecar exceeds 4 KiB");
constexpr unsigned WifiInspectorSections=10;
const char* wifiInspectorSection(unsigned section);
void wifiInspectorPage(UiPage&,const PussySense::Model&,const PussySense::Entry&,const WifiInspectorCache*,uint32_t now,unsigned section,bool paused);
void wifiNetworkRow(const PussySense::Entry&,char* out,size_t capacity);
void wifiChannelRow(const PussySense::Model&,const WifiInspectorCache*,unsigned channel,uint32_t now,char* out,size_t capacity);
}
