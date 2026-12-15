#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <cmath>
#include <cstdio>

// Portable Pulse v1 contract. No allocation, GPIO, USB or LVGL calls.
namespace PussyPulse {
constexpr unsigned Metrics=32, Slots=150, MaxPayload=768, MaxLine=1280;
enum class State:uint8_t { Valid, NotAvailable, PermissionDenied, Warmup, Error, Stale };
struct Metric {float value=0;uint16_t age=0;State state=State::NotAvailable;};
struct Descriptor {uint8_t id=0,unit=0,category=0,provider=0;uint64_t entity=0,sensor=0;char name[49]{};};
struct Slot {uint32_t at=0,valid=0;float values[Metrics]{};};
static_assert(sizeof(Slot)==136,"Pulse ring accounting changed");
inline uint16_t get16(const uint8_t*p){return uint16_t(p[0])|uint16_t(p[1])<<8;}
inline uint32_t get32(const uint8_t*p){return uint32_t(get16(p))|uint32_t(get16(p+2))<<16;}
inline uint64_t get64(const uint8_t*p){return uint64_t(get32(p))|uint64_t(get32(p+4))<<32;}
inline void put16(uint8_t*p,uint16_t v){p[0]=uint8_t(v);p[1]=uint8_t(v>>8);}
inline void put32(uint8_t*p,uint32_t v){put16(p,uint16_t(v));put16(p+2,uint16_t(v>>16));}
inline void put64(uint8_t*p,uint64_t v){put32(p,uint32_t(v));put32(p+4,uint32_t(v>>32));}
inline uint32_t crcAdd(uint32_t c,const uint8_t*p,size_t n){while(n--){c^=*p++;for(unsigned b=0;b<8;++b)c=(c>>1)^((c&1)?0xEDB88320u:0);}return c;}
inline uint32_t crc32(const uint8_t*p,size_t n){return ~crcAdd(0xffffffffu,p,n);}
inline uint32_t frameCRC(uint64_t session,uint32_t seq,const uint8_t*p,uint16_t n){uint8_t h[15]{1};put64(h+1,session);put32(h+9,seq);put16(h+13,n);return ~crcAdd(crcAdd(0xffffffffu,h,15),p,n);}
inline bool percent(unsigned id){return id==1||id==4||id==8||id==11||id==13;}
inline uint8_t expectedUnit(unsigned id){return percent(id)?1:(id==3||id==5||id==20)?2:id==2?3:(id==6||id==7||id==9||id==10)?4:(id>=14&&id<=17)?5:(id==18||id==19)?6:id==12?7:0;}
inline bool validValue(unsigned id,float v){if(!std::isfinite(v))return false;if(percent(id))return v>=0&&v<=100;if(id==3||id==5||id==20)return v>=-100&&v<=250;if(id==12)return v>=0&&v<=3&&std::floor(v)==v;return v>=0;}

inline size_t encode64(const uint8_t*p,size_t n,char*out,size_t cap){static const char a[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";size_t need=4*((n+2)/3);if(cap<=need)return 0;size_t w=0;for(size_t i=0;i<n;i+=3){uint32_t v=uint32_t(p[i])<<16;if(i+1<n)v|=uint32_t(p[i+1])<<8;if(i+2<n)v|=p[i+2];out[w++]=a[(v>>18)&63];out[w++]=a[(v>>12)&63];out[w++]=i+1<n?a[(v>>6)&63]:'=';out[w++]=i+2<n?a[v&63]:'=';}out[w]=0;return w;}
inline int digit64(char c){if(c>='A'&&c<='Z')return c-'A';if(c>='a'&&c<='z')return c-'a'+26;if(c>='0'&&c<='9')return c-'0'+52;return c=='+'?62:c=='/'?63:-1;}
inline bool decode64(const char*p,size_t n,uint8_t*out,size_t expected){if(!n||n%4||n!=4*((expected+2)/3))return false;size_t w=0;for(size_t i=0;i<n;i+=4){int a=digit64(p[i]),b=digit64(p[i+1]),c=p[i+2]=='='?0:digit64(p[i+2]),d=p[i+3]=='='?0:digit64(p[i+3]);if(a<0||b<0||c<0||d<0)return false;bool last=i+4==n;if((p[i+2]=='='&&(!last||p[i+3]!='='||(b&15)))||(p[i+3]=='='&&(!last||(p[i+2]!='='&&(c&3)))))return false;uint32_t v=(a<<18)|(b<<12)|(c<<6)|d;if(w<expected)out[w++]=uint8_t(v>>16);else return false;if(p[i+2]!='='){if(w>=expected)return false;out[w++]=uint8_t(v>>8);}if(p[i+3]!='='){if(w>=expected)return false;out[w++]=uint8_t(v);}}return w==expected;}
inline bool decimal(const char*p,size_t n,uint32_t&v){if(!n||n>10||(n>1&&p[0]=='0'))return false;v=0;for(size_t i=0;i<n;++i){if(p[i]<'0'||p[i]>'9')return false;unsigned d=p[i]-'0';if(v>(0xffffffffu-d)/10)return false;v=v*10+d;}return true;}
inline bool hex(const char*p,size_t n,uint64_t&v){v=0;for(size_t i=0;i<n;++i){unsigned d=p[i]>='0'&&p[i]<='9'?p[i]-'0':p[i]>='A'&&p[i]<='F'?p[i]-'A'+10:16;if(d==16)return false;v=(v<<4)|d;}return true;}
struct Frame {uint64_t session=0;uint32_t seq=0,crc=0;uint16_t size=0;uint8_t payload[MaxPayload]{};};
inline bool parseLine(const char*line,size_t n,Frame&f){if(n&&line[n-1]=='\r')--n;if(n<44||n>=MaxLine||std::memcmp(line,"PKPULSE 1 ",10))return false;size_t a=10;uint64_t v=0;if(a+17>n||line[a+16]!=' '||!hex(line+a,16,f.session))return false;a+=17;size_t b=a;while(b<n&&line[b]!=' ')++b;if(b==n||!decimal(line+a,b-a,f.seq))return false;a=b+1;b=a;while(b<n&&line[b]!=' ')++b;uint32_t len=0;if(b==n||!decimal(line+a,b-a,len)||!len||len>MaxPayload)return false;f.size=uint16_t(len);a=b+1;if(a+9>n||line[a+8]!=' '||!hex(line+a,8,v))return false;f.crc=uint32_t(v);a+=9;if(!decode64(line+a,n-a,f.payload,f.size))return false;return frameCRC(f.session,f.seq,f.payload,f.size)==f.crc;}
inline size_t makeLine(uint64_t session,uint32_t seq,const uint8_t*p,size_t n,char*out,size_t cap){if(!n||n>MaxPayload)return 0;int h=std::snprintf(out,cap,"PKPULSE 1 %08lX%08lX %lu %u %08lX ",(unsigned long)(session>>32),(unsigned long)(uint32_t)session,(unsigned long)seq,unsigned(n),(unsigned long)frameCRC(session,seq,p,uint16_t(n)));if(h<0||size_t(h)>=cap)return 0;size_t b=encode64(p,n,out+h,cap-size_t(h));if(!b||size_t(h)+b+2>cap)return 0;out[h+b]='\n';out[h+b+1]=0;return size_t(h)+b+1;}

class Engine {
public:
 Descriptor descriptors[Metrics]{};Metric metrics[Metrics]{};Slot ring[Slots]{};
 uint64_t session=0,lastHostTick=0;uint32_t receivedAt=0,lastTraffic=0,revision=0,errors=0,duplicates=0;
 unsigned metricCount=0,ringCount=0,head=0;bool active=false,connected=false,streaming=false,hasSample=false;
 void open(uint32_t now){active=true;clearSession();resetRing(now);}
 void close(){active=false;clearSession();ringCount=0;}
 void link(bool on,uint32_t now){connected=on;if(!on){streaming=false;session=0;}tick(now);}
 void tick(uint32_t now){if(!active)return;advance(now);if(session&&uint32_t(now-lastTraffic)>=10000){session=0;streaming=false;}}
 const char*status(uint32_t now)const{return !connected?"Disconnected":!hasSample?"Waiting for PC":!session||!streaming||uint32_t(now-receivedAt)>=6000?"Stale":"Live";}
 State state(unsigned id,uint32_t now)const {if(!id||id>Metrics)return State::NotAvailable;const Metric&m=metrics[id-1];if(m.state==State::Valid&&(!hasSample||!connected||!session||!streaming||uint32_t(now-receivedAt)>=6000||uint32_t(m.age)+uint32_t(now-receivedAt)>6000))return State::Stale;return m.state;}
 unsigned history(unsigned id,float*out,bool*valid,unsigned cap)const{if(!id||id>Metrics)return 0;unsigned n=ringCount<cap?ringCount:cap;for(unsigned i=0;i<n;++i){unsigned at=(head+Slots+1-n+i)%Slots;out[i]=ring[at].values[id-1];valid[i]=(ring[at].valid&(uint32_t(1)<<(id-1)))!=0;}return n;}
 bool handle(const Frame&f,uint32_t now,uint64_t token,uint64_t boot,char*out,size_t cap){
  if(!f.size)return false;uint8_t type=f.payload[0];uint8_t response[24]{};size_t size=0;uint32_t responseSeq=++txSeq;
  if(type==1){if(f.session||f.seq||f.size!=11||get16(f.payload+9)!=1)return fail();clearSession();response[0]=2;std::memcpy(response+1,f.payload+1,8);put64(response+9,boot);put16(response+17,1);response[19]=active?1:0;if(active){session=token?token:1;lastTraffic=now;resetRing(now);}return makeLine(session,0,response,20,out,cap)!=0;}
  if(!active||!session||f.session!=session)return fail();
  if(f.seq==lastSeq){if(f.crc==lastCRC){++duplicates;ack(f.seq,type,response);return makeLine(session,responseSeq,response,6,out,cap)!=0;}nack(f.seq,4,response);makeLine(session,responseSeq,response,6,out,cap);streaming=false;return true;}
  if(!f.seq||f.seq<lastSeq)return fail();
  bool ok=false;
  if(type==3){ok=f.size==6&&get16(f.payload+1)==2000&&get16(f.payload+3)==150&&f.payload[5]==32;if(ok){started=true;streaming=false;metricCount=0;chunks=0;expectedChunks=0;descriptorCRC=0xffffffffu;std::memset(descriptors,0,sizeof(descriptors));for(auto&m:metrics)m=Metric{};resetRing(now);}}
  else if(type==4&&started&&!streaming){unsigned index=f.size>1?f.payload[1]:255,total=f.size>2?f.payload[2]:0,count=f.size>3?f.payload[3]:0;ok=index==chunks&&total>=1&&total<=4&&count>=1&&count<=8&&f.size==4+count*72&&metricCount+count<=Metrics&&(!expectedChunks||expectedChunks==total);Descriptor parsed[8]{};if(ok)for(unsigned i=0;i<count;++i){const uint8_t*d=f.payload+4+i*72;unsigned id=d[0];if(!id||id>Metrics||d[20]>48||d[70]||d[71]||!d[1]||d[1]>7||(expectedUnit(id)&&d[1]!=expectedUnit(id))){ok=false;break;}for(unsigned j=0;j<metricCount;++j)if(descriptors[j].id==id)ok=false;for(unsigned j=0;j<i;++j)if(parsed[j].id==id)ok=false;for(unsigned j=d[20];j<48;++j)if(d[21+j])ok=false;parsed[i].id=id;parsed[i].unit=d[1];parsed[i].category=d[2];parsed[i].provider=d[3];parsed[i].entity=get64(d+4);parsed[i].sensor=get64(d+12);std::memcpy(parsed[i].name,d+21,d[20]);}if(ok){for(unsigned i=0;i<count;++i)descriptors[metricCount++]=parsed[i];expectedChunks=total;++chunks;descriptorCRC=crcAdd(descriptorCRC,f.payload+4,count*72);}}
  else if(type==5&&started&&!streaming){ok=f.size==8&&get16(f.payload+1)==1&&f.payload[3]==metricCount&&chunks==expectedChunks&&metricCount>=20&&get32(f.payload+4)==~descriptorCRC;if(ok){for(unsigned id=1;id<=20;++id){bool found=false;for(unsigned j=0;j<metricCount;++j)found|=descriptors[j].id==id;if(!found)ok=false;}streaming=ok;}}
  else if(type==6&&streaming){ok=snapshot(f.payload,f.size,now);}
  else if(type==9&&f.size==2){ok=true;streaming=false;started=false;}
  if(ok){lastSeq=f.seq;lastCRC=f.crc;lastTraffic=now;ack(f.seq,type,response);}else{++errors;nack(f.seq,3,response);}size=6;return makeLine(session,responseSeq,response,size,out,cap)!=0;
 }
private:
 uint32_t epoch=0,slotNumber=0,lastSeq=0,lastCRC=0,txSeq=0,descriptorCRC=0xffffffffu;unsigned chunks=0,expectedChunks=0;bool started=false;
 bool fail(){++errors;return false;}
 static void ack(uint32_t seq,uint8_t type,uint8_t*p){p[0]=7;put32(p+1,seq);p[5]=type;}
 static void nack(uint32_t seq,uint8_t reason,uint8_t*p){p[0]=8;put32(p+1,seq);p[5]=reason;}
 void clearSession(){session=0;streaming=false;started=false;hasSample=false;lastSeq=lastCRC=txSeq=0;lastHostTick=0;metricCount=0;for(auto&m:metrics)m=Metric{};}
 void resetRing(uint32_t now){std::memset(ring,0,sizeof(ring));epoch=now;slotNumber=0;head=0;ringCount=1;ring[0].at=now;hasSample=false;lastHostTick=0;}
 void advance(uint32_t now){uint32_t wanted=uint32_t(now-epoch)/2000,steps=wanted-slotNumber;if(!steps)return;if(steps>=Slots){std::memset(ring,0,sizeof(ring));ringCount=Slots;head=0;for(unsigned i=0;i<Slots;++i)ring[(i+1)%Slots].at=now-(Slots-1-i)*2000;}else for(uint32_t i=0;i<steps;++i){head=(head+1)%Slots;ring[head]=Slot{};ring[head].at=epoch+(slotNumber+i+1)*2000;if(ringCount<Slots)++ringCount;}slotNumber=wanted;}
 bool snapshot(const uint8_t*p,size_t n,uint32_t now){if(n<16||get16(p+1)!=1||get32(p+11)!=1||p[15]!=metricCount||n!=16+metricCount*8)return false;uint64_t tick=get64(p+3);if(hasSample&&tick<=lastHostTick)return false;Metric pending[Metrics]{};uint32_t present=0;for(unsigned i=0;i<metricCount;++i){const uint8_t*d=p+16+i*8;unsigned id=d[0];if(!id||id>Metrics||present&(uint32_t(1)<<(id-1))||d[1]>5)return false;bool described=false;for(unsigned j=0;j<metricCount;++j)described|=descriptors[j].id==id;if(!described)return false;present|=uint32_t(1)<<(id-1);float v;std::memcpy(&v,d+4,4);if(d[1]==0?!validValue(id,v):get32(d+4)!=0)return false;pending[id-1]={v,get16(d+2),State(d[1])};}advance(now);std::memcpy(metrics,pending,sizeof(metrics));ring[head].valid=0;for(unsigned id=1;id<=Metrics;++id){ring[head].values[id-1]=metrics[id-1].value;if(metrics[id-1].state==State::Valid&&metrics[id-1].age<=6000)ring[head].valid|=uint32_t(1)<<(id-1);}lastHostTick=tick;receivedAt=now;hasSample=true;++revision;return true;}
};
static_assert(sizeof(Engine)<32768,"Pulse portable engine exceeds budget");
}
