#pragma once
#include "session_metadata.h"
#include "alarm_record.h"
namespace PussyRecon {
enum class SessionFilter:uint8_t {All,Alarm,Summary,Raw,Complete,Partial,Unknown,Count};
bool sessionMatches(SessionFilter,const SessionMetadata&,bool supported);
const char* sessionFilterName(SessionFilter);
enum class SessionSort:uint8_t {Id,Records,Bytes,Count};
const char* sessionSortName(SessionSort);
// IDs are random session identifiers, never a chronological timestamp.
unsigned sessionList(const SessionMetadata*,const bool*,const uint32_t*,unsigned,SessionFilter,SessionSort,unsigned*,unsigned);
class AlarmPreview {
public:
 static constexpr unsigned Capacity=8,ByteBudget=4096;
 using Read=size_t(*)(void*,uint8_t*,size_t);
 void load(uint32_t session,size_t size,Read,void*,uint32_t previousSequence=0);
 bool more()const{return count&&limited&&!invalid&&!truncated&&!readError&&resumeBytes;}
 size_t resumeBytes=0;uint32_t lastSequence=0;
 AlarmRecord records[Capacity]{};unsigned count=0;size_t consumed=0;
 bool invalid=false,truncated=false,limited=false,readError=false;
};
}
