#pragma once
#include "../pussysense/alarm_policy.h"
#include "../pussysense/rule_evidence.h"
#include <cstddef>
namespace PussyRecon {
struct AlarmRecord {
 uint32_t session=0,sequence=0,episode=0,at=0;
 PussySense::RuleEvidence evidence{};PussySense::Outcome outcome=PussySense::Outcome::None;
};
// Privacy summary: no names, addresses, secrets or portal fields.
size_t alarmSummary(char*,size_t,const AlarmRecord&);
bool readAlarmRecord(const char*,size_t,AlarmRecord&);
struct AlarmRecovery {size_t validBytes=0;uint32_t records=0;bool truncated=false,invalid=false;};
// Read-only prefix inspection; never truncates or overwrites the original file.
AlarmRecovery recoverAlarms(const char*,size_t);
}
