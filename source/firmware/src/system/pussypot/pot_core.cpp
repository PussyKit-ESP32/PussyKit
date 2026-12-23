#include "pot_core.h"
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <new>
namespace PussyPot {
template<size_t N>static void text(char(&out)[N],const std::string&s){std::snprintf(out,N,"%s",s.c_str());}
const char*Core::profileName(Profile p){static const char*n[]={"Linux Server","IoT Device","Router","NAS","Custom"};return n[unsigned(p)%5];}
const char*Core::kindName(Kind k){static const char*n[]={"New visitor","Repeated connection","Multi-port activity","Login attempt","Command detected","Session ended","Periodic summary","Error"};return n[unsigned(k)%8];}
std::string Core::address(uint32_t x){char b[20];std::snprintf(b,sizeof(b),"%u.%u.%u.%u",unsigned(x>>24),unsigned(x>>16)&255,unsigned(x>>8)&255,unsigned(x)&255);return b;}
bool Core::start(uint32_t id,Profile p,const std::string& custom){if(active||!id||unsigned(p)>4)return false;this->~Core();::new(static_cast<void*>(this)) Core();active=true;run=id;persona=p;text(identity,custom);return true;}
void Core::stop(const char*){for(auto&s:clients)if(s.open)end(int(&s-clients.data()),s.last);active=false;}
void Core::event(Kind k,Service svc,uint32_t src,uint32_t sid,uint32_t at,uint8_t sev){events[eh]={at,src,sid,++seq,k,svc,sev};eh=(eh+1)%64;if(en<64)++en;else ++drops;}
int Core::accept(uint32_t ip,Service svc,uint32_t at){if(!active)return -1;for(auto&s:clients)if(s.open&&svc==Service::Telnet&&s.service==svc)return -1;int slot=-1;for(unsigned i=0;i<2;++i)if(!clients[i].open){slot=int(i);break;}if(slot<0)return -1;
 auto&s=clients[slot];s={++next,ip,at,at,0,svc,true};sessions[sh]=s;sh=(sh+1)%32;if(sn<32)++sn;Visitor*v=nullptr;for(unsigned i=0;i<vn;++i)if(visitors[i].source==ip)v=&visitors[i];bool repeated=v; if(!v&&vn<32){v=&visitors[vn++];v->source=ip;v->first=at;}
 if(v){if(v->services&&!(v->services&(1<<unsigned(svc))))event(Kind::MultiPort,svc,ip,s.id,at,1);v->last=at;++v->connections;v->services|=1<<unsigned(svc);}else ++drops;event(repeated?Kind::Repeated:Kind::Visitor,svc,ip,s.id,at);return slot;
}
void Core::end(int i,uint32_t now){if(i<0||i>1||!clients[i].open)return;auto&s=clients[i];event(Kind::End,s.service,s.source,s.id,now);s.open=false;for(auto&h:sessions)if(h.id==s.id)h=s;}
void Core::tick(uint32_t now){if(!active)return;for(int i=0;i<2;++i){auto&s=clients[i];if(s.open&&(uint32_t(now-s.last)>=30000||uint32_t(now-s.started)>=300000))end(i,now);}}
bool Core::line(int i,const std::string&raw,uint32_t now,std::string&out){out.clear();if(!active||i<0||i>1||!clients[i].open||clients[i].service!=Service::Telnet||raw.size()>512||raw.find('\0')!=raw.npos)return false;auto&s=clients[i];if(s.commands>=200){end(i,now);return false;}s.last=now;
 std::string input,reply,cat="Unknown";if(raw=="pwd"){input=raw;reply="/home/lab";cat="File exploration";}else if(raw=="whoami"||raw=="id"){input=raw;reply="lab-user";cat="System discovery";}else if(raw=="uname"||raw=="uname -a"){input=raw;reply=std::string("Linux ")+(persona==Profile::Custom?identity:profileName(persona))+" simulated 1.0";cat="System discovery";}else if(raw=="ls"||raw=="ls -la"){input=raw;reply="notes.txt  demo";cat="File exploration";}else if(raw=="help"){input=raw;reply="pwd whoami id uname ls help exit (simulation only)";cat="Help";}else if(raw=="exit"||raw=="quit"){input=raw;reply="Goodbye";cat="Session control";}else if(raw.rfind("wget ",0)==0||raw.rfind("curl ",0)==0){input=raw.substr(0,4)+" [URL_REDACTED]";reply="Download simulated; no network request";cat="Transfer attempt";}else if(raw.rfind("login",0)==0||raw.rfind("password",0)==0||raw.rfind("user ",0)==0||raw.rfind("pass ",0)==0){input="[REDACTED_AUTH_INPUT]";reply="Fictional session; no credentials required";cat="Authentication attempt";event(Kind::Login,s.service,s.source,s.id,now,2);}else{input="[REDACTED_UNRECOGNIZED_INPUT]";reply="Command unavailable in simulation";}
 auto&c=history[ch];c={};c.at=now;c.session=s.id;c.source=s.source;c.order=++s.commands;c.seq=seq+1;text(c.input,input);text(c.reply,reply);text(c.category,cat);ch=(ch+1)%64;if(cn<64)++cn;else ++drops;event(Kind::Command,s.service,s.source,s.id,now,2);for(auto&h:sessions)if(h.id==s.id)h=s;out=reply+"\r\nlab$ ";if(raw=="exit"||raw=="quit")end(i,now);return true;
}
static std::string quoted(const char*s,bool csv){std::string out="\"";if(csv&&(*s=='='||*s=='+'||*s=='-'||*s=='@'))out+="'";for(unsigned char c:std::string(s)){if(c=='"')out+=csv?"\"\"":"\\\"";else if(!csv&&c=='\\')out+="\\\\";else if(c>=32&&c<127)out+=char(c);}return out+"\"";}
std::string Core::exportHistory(const char*format)const{bool csv=!strcmp(format,"csv"),json=!strcmp(format,"json");std::string out=json?"{\"schema\":1,\"time_quality\":\"uptime\",\"run\":"+std::to_string(run)+",\"drops\":"+std::to_string(drops)+",\"commands\":[":csv?"timestamp_ms,session,source,service,order,command,response,classification\n":"PussyPot history; monotonic uptime, not UTC\n";
 for(unsigned i=cn;i>0;--i){const auto&c=command(i-1);if(json){if(i!=cn)out+=',';out+="{\"at_ms\":"+std::to_string(c.at)+",\"session\":"+std::to_string(c.session)+",\"source\":\""+address(c.source)+"\",\"service\":\"Telnet\",\"order\":"+std::to_string(c.order)+",\"command\":"+quoted(c.input,false)+",\"response\":"+quoted(c.reply,false)+",\"classification\":"+quoted(c.category,false)+"}";}else out+=std::to_string(c.at)+(csv?",":" S")+std::to_string(c.session)+(csv?",":" ")+address(c.source)+(csv?",Telnet,":" Telnet #")+std::to_string(c.order)+(csv?",":" ")+quoted(c.input,csv)+(csv?",":" => ")+quoted(c.reply,csv)+(csv?",":" ")+quoted(c.category,csv)+"\n";
 }return out+(json?"]}":"");}
Decode Decoder::feed(uint8_t c,bool telnet){if(telnet){if(state){if(state==1){state=c==250?3:(c>=251&&c<=254?2:0);if(state==3)sub=0;}else if(state==2)state=0;else if(state==3){if(c==255)state=4;if(++sub>512)return Decode::Overflow;}else if(state==4)state=c==240?0:3;return Decode::More;}if(c==255){state=1;return Decode::More;}if(c==8||c==127){if(!line.empty())line.pop_back();return Decode::More;}}
 if(cr){cr=false;return c=='\n'||(telnet&&c==0)?Decode::Line:Decode::Invalid;}if(c=='\r'){cr=true;return Decode::More;}if(c=='\n')return telnet?Decode::Line:Decode::Invalid;if(c<32||c>=127)return Decode::Invalid;if(line.size()==512)return Decode::Overflow;line+=char(c);return Decode::More;}
Delivery deliveryOutcome(unsigned status,bool confirmed){return status==200&&confirmed?Delivery::Sent:status==429?Delivery::Retry:status>=400&&status<500?Delivery::Rejected:Delivery::Uncertain;}
std::string notificationJson(Kind kind,uint32_t session,uint32_t visitors,uint32_t commands,uint32_t at){return "{\"allowed_mentions\":{\"parse\":[]},\"content\":\"PussyPot "+std::string(Core::kindName(kind))+"; session "+std::to_string(session)+"; visitors "+std::to_string(visitors)+"; commands "+std::to_string(commands)+"; uptime-ms "+std::to_string(at)+"\"}";}

namespace {
bool httpToken(unsigned char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||std::string("!#$%&'*+-.^_`|~").find(c)!=std::string::npos;}
bool hexDigit(unsigned char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F');}
}
bool HttpRequest::line(const std::string&s){
 if(finished)return true;
 if(s.size()>512||bytes>2048-s.size()-2||++lines>16){code=431;return finished=true;}bytes+=s.size()+2;
 auto bad=[this](){code=400;return finished=true;};
 if(lines==1){
  auto first=s.find(' ');if(first==s.npos||first==0)return bad();
  auto second=s.find(' ',first+1);if(second==s.npos||second==first+1||s.find(' ',second+1)!=s.npos)return bad();
  for(size_t i=0;i<first;++i)if(!httpToken(static_cast<unsigned char>(s[i])))return bad();
  auto version=s.substr(second+1);if(version!="HTTP/1.1"&&version!="HTTP/1.0")return bad();
  if(s[first+1]!='/')return bad();
  for(size_t i=first+1;i<second;++i){unsigned char c=s[i];if(c<=32||c>=127||c=='#')return bad();if(c=='%'){if(i+2>=second||!hexDigit(s[i+1])||!hexDigit(s[i+2]))return bad();i+=2;}}
  auto method=s.substr(0,first);head=method=="HEAD";good=head||method=="GET";if(!good)code=405;return false;
 }
 if(s.empty())return finished=true;
 auto colon=s.find(':');if(colon==s.npos||colon==0)return bad();
 for(size_t i=0;i<colon;++i)if(!httpToken(static_cast<unsigned char>(s[i])))return bad();
 for(size_t i=colon+1;i<s.size();++i){unsigned char c=s[i];if((c<32&&c!='\t')||c==127)return bad();}
 std::string key=s.substr(0,colon);for(auto&c:key)if(c>='A'&&c<='Z')c+=32;
 if(key=="authorization"||key=="proxy-authorization")auth=true;return false;
}
std::string HttpRequest::response()const{std::string body=code==200?"PussyPot fictional lab device\n":"";return "HTTP/1.1 "+std::to_string(code)+(code==200?" OK":code==431?" Request Header Fields Too Large":code==405?" Method Not Allowed":" Bad Request")+"\r\nContent-Type: text/plain\r\nContent-Length: "+std::to_string(body.size())+"\r\nConnection: close\r\n\r\n"+(head?"":body);}
static uint32_t recordCrc(const std::string&s){uint32_t n=~0u;for(unsigned char c:s){n^=c;for(int i=0;i<8;++i)n=(n>>1)^(0xedb88320u&uint32_t(-int(n&1)));}return ~n;}
std::string envelope(const std::string&s){char h[12];std::snprintf(h,sizeof(h),"%08lx",(unsigned long)recordCrc(s));return "{\"crc32\":\""+std::string(h)+"\",\"record\":"+s+"}";}
bool readEnvelope(const std::string&s,std::string&out){out.clear();if(s.size()<32||s.size()>768||s.rfind("{\"crc32\":\"",0)!=0||s.compare(18,11,"\",\"record\":")||s.back()!='}')return false;uint32_t n=0;for(size_t i=10;i<18;++i){char c=s[i];if(c>='0'&&c<='9')n=n*16+c-'0';else if(c>='a'&&c<='f')n=n*16+c-'a'+10;else return false;}auto value=s.substr(29,s.size()-30);if(value.size()<2||value.front()!='{'||value.back()!='}'||recordCrc(value)!=n)return false;for(unsigned char c:value)if(c<32||c>=127)return false;out=value;return true;}

}
