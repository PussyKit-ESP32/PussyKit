#include "rule_evidence.h"
namespace PussySense {
RuleEvidence evidence(const Model&m,const Entry&e){RuleEvidence out;out.entry=e.id;out.lastMs=e.last;out.medium=e.obs.medium;out.count=e.measuredCount;out.windowMs=e.windowMs;out.peers=e.measuredPeers;out.channel=e.obs.channel;out.directed=e.measuredDirected;out.broadcast=e.measuredBroadcast;out.referenceSecurity=e.referenceSecurity;out.observedSecurity=e.obs.security;out.nameChanged=e.baselineNameChanged;out.rules=uint16_t((e.flags|e.evidenceFlags)&AlertRules);out.active=m.attention(e)!=0;out.earlier=out.rules&&!out.active;out.expected=e.ignored;out.acknowledged=e.acknowledged;out.reason=reason(e);out.ordinaryExplanation=explanation(e);
 // Evidence class describes the observed pattern, never a probability or identity.
 if(out.rules)out.confidence=Confidence::BehaviorEvidence;else if(e.flags&(Tracker|PwnGridHint))out.confidence=Confidence::PayloadMatch;else if(e.flags&FlipperName)out.confidence=Confidence::NameHint;
 out.severity=out.active?Severity::Review:Severity::Information;return out;}
const char*confidenceName(Confidence c){switch(c){case Confidence::NameHint:return "Name hint";case Confidence::PayloadMatch:return "Payload match";case Confidence::BehaviorEvidence:return "Behavior evidence";default:return "Unknown";}}
const char*severityName(Severity s){return s==Severity::Review?"Review":"Information";}
}
