#pragma once
#include "sense_model.h"
namespace PussySense {
enum class Confidence:uint8_t {Unknown,NameHint,PayloadMatch,BehaviorEvidence};
enum class Severity:uint8_t {Information,Review};
struct RuleEvidence {
 uint32_t entry=0,lastMs=0,count=0,windowMs=0;uint16_t rules=0,referenceSecurity=0,observedSecurity=0;
 uint16_t directed=0,broadcast=0;
 uint8_t peers=0,channel=0;Medium medium=Medium::All;Confidence confidence=Confidence::Unknown;Severity severity=Severity::Information;
 bool active=false,earlier=false,expected=false,acknowledged=false,nameChanged=false;
 const char*ruleVersion=RulesVersion;const char*timeQuality="uptime";
 const char*reason=nullptr;const char*ordinaryExplanation=nullptr;
};
RuleEvidence evidence(const Model&,const Entry&);
const char* confidenceName(Confidence);const char* severityName(Severity);
}
