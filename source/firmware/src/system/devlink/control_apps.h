#pragma once
#include <cstring>
namespace pkcontrol {
// Default deny for unclassified side effects. Add future app capabilities here,
// preserving the Mooncake catalog and dispatch IDs.
inline bool canOpen(const char* name){
 return name&&(!strcmp(name,"Matrix Rain")||
 !strcmp(name,"VU Meter")||!strcmp(name,"PCMonitor")||
 !strcmp(name,"USB Dev")||!strcmp(name,"PussySnatcher"));
}
inline bool lvglRenderer(const char* name){
 return name&&(!strcmp(name,"PCMonitor")||!strcmp(name,"USB Dev")||
 !strcmp(name,"PussySnatcher")||!strcmp(name,"PussySense")||
 !strcmp(name,"PussyFox")||!strcmp(name,"PussyWiFi")||
 !strcmp(name,"PussyLoot")||!strcmp(name,"Capture")||!strcmp(name,"PussyInk")||!strcmp(name,"PussyPot")||!strcmp(name,"PussyIR"));
}
}
