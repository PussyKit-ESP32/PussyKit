#pragma once
#include "../../system/pussysense/sense_model.h"
namespace PussySnatcher {
inline const char* scanStatus(const PussySense::Entry& e){
 if(e.obs.medium!=PussySense::Medium::Wifi||e.obs.kind!=PussySense::Kind::AP||!e.count||!e.obs.channel)return "UNKNOWN";
 return (e.flags|e.evidenceFlags)&PussySense::AlertRules?"SUSPICIOUS":"OBSERVED";
}
// CONFIRMED applies only to the optional HTTP form actually received, never to
// malicious intent or portal contents inferred from an SSID/open radio network.
inline const char* formStatus(bool receivedSupportedForm){return receivedSupportedForm?"CONFIRMED HTTP form / intent UNKNOWN":"UNKNOWN";}
}
