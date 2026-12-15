#include "session_view.h"
#include <algorithm>
namespace PussyRecon {
bool sessionMatches(SessionFilter f,const SessionMetadata&m,bool supported){switch(f){case SessionFilter::All:return true;case SessionFilter::Unknown:return !supported;case SessionFilter::Alarm:return supported&&m.alarm;case SessionFilter::Summary:return supported&&!m.raw&&!m.alarm;case SessionFilter::Raw:return supported&&m.raw;case SessionFilter::Complete:return supported&&m.complete;case SessionFilter::Partial:return supported&&!m.complete;default:return false;}}
const char* sessionFilterName(SessionFilter f){const char*n[]={"All sessions","Alarm history","Summary","Raw management","Complete","Partial","Unknown schema"};return unsigned(f)<unsigned(SessionFilter::Count)?n[unsigned(f)]:"Unknown";}
const char* sessionSortName(SessionSort s){const char*n[]={"Session ID","Records descending","Bytes descending"};return unsigned(s)<unsigned(SessionSort::Count)?n[unsigned(s)]:"Unknown";}
unsigned sessionList(const SessionMetadata*m,const bool*known,const uint32_t*ids,unsigned n,SessionFilter filter,SessionSort sort,unsigned*out,unsigned cap){if(!m||!known||!ids||!out)return 0;unsigned indices[32];unsigned count=0;for(unsigned i=0;i<n&&i<32;++i)if(sessionMatches(filter,m[i],known[i]))indices[count++]=i;
 std::sort(indices,indices+count,[&](unsigned a,unsigned b){if(sort!=SessionSort::Id){if(known[a]!=known[b])return known[a];if(known[a]){uint32_t av=sort==SessionSort::Records?m[a].records:m[a].bytes,bv=sort==SessionSort::Records?m[b].records:m[b].bytes;if(av!=bv)return av>bv;}}return ids[a]<ids[b];});unsigned copied=std::min(count,cap);for(unsigned i=0;i<copied;++i)out[i]=indices[i];return copied;}
void AlarmPreview::load(uint32_t session,size_t size,Read read,void*ctx,uint32_t previousSequence){*this=AlarmPreview{};if(!session||!read){invalid=true;return;}char line[512]{};size_t used=0;uint32_t sequence=previousSequence;uint8_t chunk[128];
 while(consumed<size&&consumed<ByteBudget&&count<Capacity&&!invalid&&!readError){size_t request=std::min<size_t>(sizeof(chunk),std::min<size_t>(size-consumed,ByteBudget-consumed));size_t n=read(ctx,chunk,request);if(!n||n>request){readError=true;break;}
  for(size_t i=0;i<n;++i){++consumed;char c=char(chunk[i]);if(c=='\n'){line[used++]='\n';AlarmRecord record;if(!readAlarmRecord(line,used,record)||record.session!=session||record.sequence<=sequence){invalid=true;break;}sequence=lastSequence=record.sequence;records[count++]=record;resumeBytes=consumed;used=0;if(count==Capacity)break;}else if(used+1>=sizeof(line)){invalid=true;break;}else line[used++]=c;}
 }
 if(!invalid&&!readError){limited=consumed<size;truncated=!limited&&used!=0;}
}
}
