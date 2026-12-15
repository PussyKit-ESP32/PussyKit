#pragma once
#include "endpoint_model.h"
#include "portal_model.h"
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <limits>
#include <new>

namespace PussySnatcher {
inline std::string trim(std::string s){auto a=s.find_first_not_of(" \t\r\n");if(a==s.npos)return {};return s.substr(a,s.find_last_not_of(" \t\r\n")-a+1);}
inline bool decimal(const std::string&s,size_t& n){if(s.empty())return false;n=0;for(unsigned char c:s){if(c<'0'||c>'9'||n>10000000)return false;n=n*10+c-'0';}return true;}
inline std::string safeUrl(const LabUrl& u){return u.origin()+u.path.substr(0,u.path.find('?'));}
inline std::string jsonText(const std::string&s){std::string o="\"";for(unsigned char c:s){if(c=='"'||c=='\\'){o+='\\';o+=char(c);}else if(c=='\n')o+="\\n";else if(c=='\r')o+="\\r";else if(c=='\t')o+="\\t";else if(c<32){char b[7];snprintf(b,sizeof(b),"\\u%04x",c);o+=b;}else o+=char(c);}return o+'"';}
inline std::string csvText(std::string s){if(!s.empty()&&(s[0]=='='||s[0]=='+'||s[0]=='-'||s[0]=='@'))s="'"+s;std::string o="\"";for(char c:s){if(c=='"')o+='"';o+=c;}return o+'"';}

// Incremental HTTP/1.x response framing. One bounded response, no browser execution.
struct LabResponse {
 static constexpr size_t HeaderLimit=8192,BodyLimit=32768;
 std::string raw,body,error,location,contentType;
 std::vector<std::pair<std::string,std::string>> headers;
 unsigned interim=0,status=0;bool complete=false,head=false,chunked=false,encoded=false;size_t offset=0,length=0;bool hasLength=false;
 void reset(){*this=LabResponse{};}
 bool fail(const char* why){error=why;return false;}
 bool feed(const char* bytes,size_t count,bool eof=false){
  if(complete||!error.empty())return error.empty();
  if(raw.size()+count>HeaderLimit+BodyLimit+8192)return fail("HTTP_RESPONSE_LIMIT");
  if(count)raw.append(bytes,count);
  if(!head){
   auto end=raw.find("\r\n\r\n");
   if(end==raw.npos){if(raw.size()>HeaderLimit)return fail("HTTP_HEADER_LIMIT");return eof?fail("HTTP_HEADERS_INCOMPLETE"):true;}
   if(end+4>HeaderLimit)return fail("HTTP_HEADER_LIMIT");
   auto line=raw.find("\r\n");
   if(line<12||raw.compare(0,7,"HTTP/1.")||raw[8]!=' '||raw[9]<'1'||raw[9]>'5'||raw[10]<'0'||raw[10]>'9'||raw[11]<'0'||raw[11]>'9')return fail("HTTP_STATUS_INVALID");
   status=unsigned((raw[9]-'0')*100+(raw[10]-'0')*10+raw[11]-'0');
   for(size_t p=line+2;p<end;){auto e=raw.find("\r\n",p),colon=raw.find(':',p);if(e==raw.npos||colon>=e)return fail("HTTP_HEADER_INVALID");
    auto key=lower(trim(raw.substr(p,colon-p))),value=trim(raw.substr(colon+1,e-colon-1));
    if(headers.size()>=48)return fail("HTTP_HEADER_COUNT");headers.emplace_back(key,value);
    if(key=="content-length"){size_t valueLength=0;if(!decimal(value,valueLength)||valueLength>BodyLimit||(hasLength&&length!=valueLength))return fail("HTTP_CONTENT_LENGTH_INVALID");hasLength=true;length=valueLength;}
    if(key=="transfer-encoding"){if(lower(value)!="chunked")return fail("HTTP_TRANSFER_ENCODING_UNSUPPORTED");chunked=true;}
    if(key=="content-encoding"&&lower(value)!="identity")encoded=true;
    if(key=="location")location=value;
    if(key=="content-type")contentType=lower(value);
    p=e+2;
   }
   if(chunked&&hasLength)return fail("HTTP_AMBIGUOUS_FRAMING");
   head=true;offset=end+4;
   if(status>=100&&status<200){if(status==101)return fail("HTTP_UPGRADE_UNSUPPORTED");if(interim>=4)return fail("HTTP_INTERIM_LIMIT");auto rest=raw.substr(offset);unsigned seen=interim+1;reset();interim=seen;return feed(rest.data(),rest.size(),eof);}
   if(status==204||status==304){complete=true;return true;}
  }
  if(chunked){
   size_t p=offset;std::string decoded;
   for(;;){auto e=raw.find("\r\n",p);if(e==raw.npos)return eof?fail("HTTP_CHUNK_INCOMPLETE"):true;
    auto token=raw.substr(p,e-p);token=token.substr(0,token.find(';'));if(token.empty()||token.size()>8)return fail("HTTP_CHUNK_INVALID");
    size_t n=0;for(char c:token){unsigned d=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:16;if(d==16||n>BodyLimit)return fail("HTTP_CHUNK_INVALID");n=n*16+d;}
    if(n>BodyLimit-decoded.size())return fail("HTTP_BODY_LIMIT");p=e+2;
    if(!n){if(raw.size()<p+2)return eof?fail("HTTP_CHUNK_INCOMPLETE"):true;
     if(raw.compare(p,2,"\r\n")!=0&&raw.find("\r\n\r\n",p)==raw.npos)return eof?fail("HTTP_TRAILER_INCOMPLETE"):true;
     body.swap(decoded);complete=true;return true;}
    if(raw.size()<p+n+2)return eof?fail("HTTP_CHUNK_INCOMPLETE"):true;
    if(raw.compare(p+n,2,"\r\n"))return fail("HTTP_CHUNK_INVALID");decoded.append(raw,p,n);p+=n+2;
   }
  }
  const auto size=raw.size()-offset;
  if(size>BodyLimit)return fail("HTTP_BODY_LIMIT");
  if(hasLength){if(size>=length){body=raw.substr(offset,length);complete=true;return true;}return eof?fail("HTTP_BODY_INCOMPLETE"):true;}
  if(eof){body=raw.substr(offset);complete=true;}
  return true;
 }
 bool redirect()const{return status==301||status==302||status==303||status==307||status==308;}
};

// IMF-fixdate in UTC, independent of the device timezone or uninitialized RTC.
inline uint64_t httpDate(const std::string& value){
 unsigned day=0,year=0,hour=0,minute=0,second=0;char monthText[4]{},zone[4]{};
 if(sscanf(value.c_str(),"%*3s, %u %3s %u %u:%u:%u %3s",&day,monthText,&year,&hour,&minute,&second,zone)!=7||std::string(zone)!="GMT"||year<1970||year>9999||hour>23||minute>59||second>59)return 0;
 const std::string months="JanFebMarAprMayJunJulAugSepOctNovDec";auto pos=months.find(monthText);if(pos==months.npos||pos%3)return 0;unsigned month=unsigned(pos/3+1);
 static const unsigned lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};unsigned days=lengths[month-1]+(month==2&&year%4==0&&(year%100!=0||year%400==0));if(!day||day>days)return 0;
 int y=int(year)-(month<=2),era=y/400;unsigned yo=unsigned(y-era*400),shifted=month>2?month-3:month+9;
 int64_t civil=int64_t(era)*146097+yo*365+yo/4-yo/100+(153*shifted+2)/5+day-1-719468;
 return civil<0?0:uint64_t(civil)*86400+hour*3600+minute*60+second;
}
struct LabCookie {std::string name,value,path,host;uint32_t setAt=0,maxAge=0;bool secure=false,session=true;};
struct LabCookies {
 std::vector<LabCookie> items;
 bool accept(const LabUrl& u,const std::string& header,uint32_t now,uint64_t utcNow=0){
  auto split=header.find(';');auto pair=header.substr(0,split);auto eq=pair.find('=');if(eq==pair.npos||!eq||pair.size()>512)return false;
  LabCookie c;c.name=trim(pair.substr(0,eq));c.value=trim(pair.substr(eq+1));c.host=u.host;c.setAt=now;
  c.path=u.path.substr(0,u.path.find('?'));auto slash=c.path.rfind('/');c.path=slash==c.path.npos||slash==0?"/":c.path.substr(0,slash);
  for(unsigned char ch:c.name+c.value)if(ch<32||ch==127)return false;
  if(c.name.empty()||c.name.find_first_of(" \r\n\t,=")!=c.name.npos||c.value.find_first_of("\r\n")!=c.value.npos)return false;
  std::string expires;bool hasMaxAge=false;
  while(split!=header.npos){auto p=split+1;split=header.find(';',p);auto a=trim(header.substr(p,split==header.npos?split:split-p));eq=a.find('=');auto key=lower(trim(a.substr(0,eq))),value=eq==a.npos?"":trim(a.substr(eq+1));
   if(key=="domain"){if(!value.empty()&&value[0]=='.')value.erase(0,1);if(lower(value)!=u.host)return false;}
   if(key=="path"){if(value.empty()||value[0]!='/')return false;c.path=value;}
   if(key=="secure")c.secure=true;
   if(key=="expires")expires=value;
   if(key=="max-age"){hasMaxAge=true;size_t n=0;c.session=false;if(value=="0"||(!value.empty()&&value[0]=='-'))c.maxAge=0;else if(!decimal(value,n))return false;else c.maxAge=uint32_t(std::min(size_t(86400),n));}
  }
  if(!hasMaxAge&&!expires.empty()){auto end=httpDate(expires);if(!end||!utcNow)return false;c.session=false;c.maxAge=end<=utcNow?0:uint32_t(std::min(uint64_t(86400),end-utcNow));}
  if(c.path.size()>256||c.name.size()+c.value.size()+c.path.size()>768)return false;
  for(auto it=items.begin();it!=items.end();++it)if(it->name==c.name&&it->host==c.host&&it->path==c.path){if(!c.session&&!c.maxAge)items.erase(it);else *it=c;return true;}
  if(!c.session&&!c.maxAge)return true;if(items.size()>=8)return false;items.push_back(c);return true;
 }
 std::string header(const LabUrl& u,uint32_t now){std::string out;auto p=u.path.substr(0,u.path.find('?'));
  for(auto it=items.begin();it!=items.end();){auto& c=*it;if(!c.session&&uint32_t(now-c.setAt)/1000>=c.maxAge){it=items.erase(it);continue;}
   const bool path=p.compare(0,c.path.size(),c.path)==0&&(p.size()==c.path.size()||c.path.back()=='/'||p[c.path.size()]=='/');
   if(c.host==u.host&&(!c.secure||u.scheme=="https")&&path){if(!out.empty())out+="; ";out+=c.name+"="+c.value;}++it;
  }return out;
 }
};

inline bool booleanAttr(const std::string& tag,const std::string& name){auto t=lower(tag);size_t p=0;while((p=t.find(name,p))!=t.npos){bool left=p&&std::isspace((unsigned char)t[p-1]);size_t end=p+name.size();if(left&&(end==t.size()||std::isspace((unsigned char)t[end])||t[end]=='='||t[end]=='>'||t[end]=='/'))return true;p=end;}return false;}
inline std::string entities(std::string s){for(auto pair:{std::make_pair("&amp;","&"),{"&quot;","\""},{"&#39;","'"},{"&lt;","<"},{"&gt;",">"}}){size_t p=0;while((p=s.find(pair.first,p))!=s.npos){s.replace(p,std::char_traits<char>::length(pair.first),pair.second);p+=std::char_traits<char>::length(pair.second);}}return s;}
struct LabField {std::string name,value;int kind=-1;bool hidden=false,required=false;unsigned maximum=128;};
struct LabForm {
 LabUrl action;std::string method="get",enctype="application/x-www-form-urlencoded",reason="UNKNOWN";std::vector<LabField> fields;bool supported=false,password=false,dynamic=false;
 static std::string fictive(int kind,const std::string&,unsigned){
  return kind==0||kind==2?"gotcha@pussykit.com":"You've been PUSSYSNATCHED!";
 }
 bool payload(const std::string& session,unsigned number,std::string& body,std::string* preview=nullptr)const{
  body.clear();if(!supported)return false;for(const auto& f:fields){if(!f.required&&!f.hidden&&f.kind<0)continue;auto value=f.hidden?f.value:fictive(f.kind,session,number);
   if(value.size()>f.maximum)return false;
   if(!body.empty())body+='&';body+=encode(f.name)+"="+encode(value);
   if(preview)*preview+=f.name+"="+(f.hidden?"[session value]":value)+"\n";
  }return body.size()<=4096;
 }
};
struct LabForms {
 std::vector<LabForm> items;std::string status="UNKNOWN",reason="No form detected";bool partial=false;
 void parse(const std::string& html,const LabUrl& base){
  *this=LabForms{};std::string clean=html;auto text=lower(clean);size_t p=0;
  for(auto marker:{"<!--","<script"}){p=0;while((p=text.find(marker,p))!=text.npos){auto end=text.find(marker[1]=='!'?"-->":"</script",p);if(end==text.npos){clean.replace(p,clean.size()-p,clean.size()-p,' ');break;}end=text.find('>',end);if(end==text.npos)break;std::fill(clean.begin()+p,clean.begin()+end+1,' ');p=end+1;}text=lower(clean);}
  p=0;while((p=text.find("<form",p))!=text.npos){if(items.size()>=4){partial=true;reason="FORM_COUNT_LIMIT";break;}auto end=tagEnd(clean,p),close=text.find("</form",end);if(end==text.npos||close==text.npos){partial=true;reason="FORM_INCOMPLETE";break;}
   auto tag=clean.substr(p,end-p+1);LabForm f;f.supported=true;f.reason="SUPPORTED";auto method=lower(attr(tag,"method"));if(!method.empty())f.method=method;auto enc=lower(attr(tag,"enctype"));if(!enc.empty())f.enctype=enc;
   if(f.method!="get"&&f.method!="post"){f.supported=false;f.reason="FORM_METHOD_UNSUPPORTED";}
   if(f.enctype!="application/x-www-form-urlencoded"){f.supported=false;f.reason="FORM_ENCODING_UNSUPPORTED";}
   if(!base.resolve(entities(attr(tag,"action")),f.action)||!base.sameOrigin(f.action)){f.supported=false;f.reason="FORM_ACTION_OUT_OF_SCOPE";}
   if(booleanAttr(tag,"onsubmit")){f.dynamic=true;f.supported=false;f.reason="FORM_SCRIPT_DEPENDENCY";}
   for(size_t q=end+1;(q=text.find('<',q))<close;){bool input=text.compare(q,6,"<input")==0,area=text.compare(q,9,"<textarea")==0,select=text.compare(q,7,"<select")==0;auto e=tagEnd(clean,q);if(e==clean.npos||e>close){f.supported=false;f.reason="FORM_INCOMPLETE";break;}tag=clean.substr(q,e-q+1);q=e+1;if(!input&&!area&&!select)continue;if(booleanAttr(tag,"disabled"))continue;
    LabField x;x.name=entities(attr(tag,"name"));if(x.name.empty())continue;auto type=lower(attr(tag,"type"));if(type=="submit"||type=="button"||type=="reset")continue;
    x.required=booleanAttr(tag,"required");x.hidden=type=="hidden";x.value=entities(attr(tag,"value"));auto name=lower(x.name);
    if(x.hidden)x.required=true;else if(area||name.find("message")!=name.npos||name.find("comment")!=name.npos)x.kind=3;else if(type=="password"||name.find("pass")!=name.npos){x.kind=1;f.password=true;}else if(type=="email"||name.find("email")!=name.npos||name=="mail")x.kind=2;else if(name.find("user")!=name.npos||name.find("login")!=name.npos)x.kind=0;
    auto maximum=attr(tag,"maxlength");size_t limit=0;if(!maximum.empty()){if(!decimal(maximum,limit)||limit<2){f.supported=false;f.reason="FIELD_LENGTH_UNSUPPORTED";}else x.maximum=unsigned(std::min(limit,size_t(512)));}
    if(x.name.size()>80||x.value.size()>512||f.fields.size()>=24){f.supported=false;f.reason="FORM_FIELD_LIMIT";break;}
    if(x.required&&!x.hidden&&(x.kind<0||select||type=="checkbox"||type=="radio"||type=="file"||type=="number"||type=="date")){f.supported=false;f.reason="MISSING_REQUIRED_FIELD";}
    if(!x.hidden&&(select||type=="checkbox"||type=="radio"||type=="file"||type=="number"||type=="date"))x.kind=-2;
    f.fields.push_back(x);
   }
   // A known user/password pair is necessary for a conventional authentication form.
   if(f.password)for(auto& field:f.fields)if(field.kind==0||field.kind==1)field.required=true;
   if(f.fields.empty()){f.supported=false;f.reason="FORM_FIELDS_UNKNOWN";}
   std::string check;if(f.supported&&!f.payload("preview",10,check)){f.supported=false;f.reason="FORM_PAYLOAD_LIMIT";}
   items.push_back(f);p=close+6;
  }
  if(items.empty()){status=partial?"PARTIAL":"UNKNOWN";return;}
  status="DETECTED";reason="No supported form; configured lab POST remains available";
  if(supported()){status=partial?"PARTIAL":"SUPPORTED";reason="Supported form; synthetic mapping ready";return;}
  for(const auto& f:items)if(f.supported){status="AMBIGUOUS";reason="Multiple supported forms; no target guessed";return;}
  partial=true;status="PARTIAL";reason=items.front().reason;
 }
 const LabForm* supported()const{const LabForm* login=nullptr;for(const auto& f:items)if(f.supported&&f.password){if(login)return nullptr;login=&f;}if(login)return login;const LabForm* only=nullptr;for(const auto& f:items)if(f.supported){if(only)return nullptr;only=&f;}return only;}
};

struct LabHop {std::string method,url,error;unsigned status=0;uint32_t started=0,duration=0;bool refresh=false;};
struct LabAttempt {
 std::vector<LabHop> hops;
 unsigned number=0,firstStatus=0,lastStatus=0,redirects=0,transactions=0;uint32_t started=0,duration=0;uint64_t receipt=0;size_t sent=0,received=0;std::string destination,method,error,storage="NOT_ATTEMPTED";bool finished=false,completeSent=false;
 std::string state()const{return !finished?"RUNNING":!error.empty()?"ERROR":lastStatus?"HTTP_RESPONSE":sent?"BYTES_SENT":"NOT_SENT";}
};
struct LabRun {
 enum class Phase {Idle,Ready,Running,Recovering,Stopped,Completed,Failed};
 Phase phase=Phase::Idle;LabUrl binding;std::string id,error,storage="NOT_ATTEMPTED";unsigned total=1,index=0,recoveries=0,transactions=0,interval=1000;uint32_t stopAt=0;uint32_t startAt=0,lastPrimaryAt=0;size_t sent=0,received=0;bool stopLatch=false;LabAttempt attempts[40]{};
 static bool validCount(unsigned n){return n==1||n==2||n==5||n==10||n==20||n==40;}
 static unsigned nextCount(unsigned n){return n==1?2:n==2?5:n==5?10:n==10?20:n==20?40:1;}
 bool active()const{return phase==Phase::Running||phase==Phase::Recovering;}
 const char* status()const{switch(phase){case Phase::Ready:return "READY";case Phase::Running:return "RUNNING";case Phase::Recovering:return "RECOVERING";case Phase::Stopped:return "STOPPED";case Phase::Completed:return "COMPLETED";case Phase::Failed:return "ERROR";default:return "IDLE";}}
 void begin(const LabUrl& target,const std::string& session,unsigned count,uint32_t now,unsigned spacing=1000){LabUrl nextBinding=target;std::string nextId=session;this->~LabRun();new(this) LabRun();binding=nextBinding;id=nextId;total=validCount(count)?count:0;if(!total){fail("REQUEST_COUNT_INVALID");return;}interval=std::max(1000u,std::min(5000u,spacing));startAt=now;phase=Phase::Running;}
 void stop(const std::string& why="USER_STOP"){stopLatch=true;error=why;phase=Phase::Stopped;}
 void fail(const std::string& why){stopLatch=true;error=why;phase=Phase::Failed;}
 bool allowed(uint32_t now){if(!active()||stopLatch)return false;if(uint32_t(now-startAt)>=60000){fail("RUN_DEADLINE");return false;}if(transactions>50||sent>=65536||received>=524288){fail("TRAFFIC_LIMIT");return false;}return true;}
 bool next(uint32_t now)const{return active()&&!stopLatch&&index<total&&(index==0||uint32_t(now-lastPrimaryAt)>=interval);}
 bool recover(){if(!active()||recoveries>=1){fail("WIFI_RECONNECT_FAILED");return false;}++recoveries;phase=Phase::Recovering;return true;}
 void finish(uint32_t now,const std::string& why={}){if(index>=total)return;auto& a=attempts[index];a.finished=true;a.duration=now-a.started;a.error=why;++index;if(index>=total)phase=Phase::Completed;}
 unsigned sentCount()const{unsigned n=0;for(auto&a:attempts)if(a.completeSent)++n;return n;}
 unsigned responseCount()const{unsigned n=0;for(auto&a:attempts)if(a.lastStatus)++n;return n;}
 unsigned failedCount()const{unsigned n=0;for(auto&a:attempts)if(a.finished&&(!a.error.empty()||a.lastStatus>=400))++n;return n;}
 unsigned timeoutCount()const{unsigned n=0;for(auto&a:attempts)if(a.error.find("TIMEOUT")!=a.error.npos)++n;return n;}
 std::string summaryJson()const{return "{\"planned\":"+std::to_string(total)+",\"sent_complete\":"+std::to_string(sentCount())+",\"http_responses\":"+std::to_string(responseCount())+",\"failed\":"+std::to_string(failedCount())+",\"timeouts\":"+std::to_string(timeoutCount())+",\"processed_confirmed\":0,\"server_processing\":\"UNKNOWN\"}";}
 std::string csv()const{std::string s="session,attempt,method,url,send_status,initial_http,final_http,redirects,transactions,sent_bytes,received_bytes,duration_ms,error,server_acceptance,receipt,planned\r\n";for(unsigned i=0;i<total;++i){auto&a=attempts[i];if(!a.number)continue;s+=csvText(id)+","+std::to_string(a.number)+","+csvText(a.method)+","+csvText(a.destination)+","+csvText(a.state())+","+std::to_string(a.firstStatus)+","+std::to_string(a.lastStatus)+","+std::to_string(a.redirects)+","+std::to_string(a.transactions)+","+std::to_string(a.sent)+","+std::to_string(a.received)+","+std::to_string(a.duration)+","+csvText(a.error)+",UNKNOWN,"+std::to_string(a.receipt)+","+std::to_string(total)+"\r\n";}return s;}
 std::string json()const{std::string s="{\"schema\":2,\"summary\":"+summaryJson()+",\"stop_at_ms\":"+std::to_string(stopAt)+",\"session\":"+jsonText(id)+",\"time_basis\":\"relative_uptime\",\"state\":"+jsonText(status())+",\"error\":"+jsonText(error)+",\"storage\":"+jsonText(storage)+",\"recoveries\":"+std::to_string(recoveries)+",\"attempts\":[";bool first=true;for(unsigned i=0;i<total;++i){auto&a=attempts[i];if(!a.number)continue;if(!first)s+=',';first=false;s+="{\"number\":"+std::to_string(a.number)+",\"method\":"+jsonText(a.method)+",\"url\":"+jsonText(a.destination)+",\"state\":"+jsonText(a.state())+",\"initial_http\":"+std::to_string(a.firstStatus)+",\"final_http\":"+std::to_string(a.lastStatus)+",\"redirects\":"+std::to_string(a.redirects)+",\"transactions\":"+std::to_string(a.transactions)+",\"sent_bytes\":"+std::to_string(a.sent)+",\"received_bytes\":"+std::to_string(a.received)+",\"duration_ms\":"+std::to_string(a.duration)+",\"error\":"+jsonText(a.error)+",\"server_acceptance\":\"UNKNOWN\",\"receipt\":"+std::to_string(a.receipt)+",\"hops\":[";bool firstHop=true;for(const auto& h:a.hops){if(!firstHop)s+=',';firstHop=false;s+="{\"method\":"+jsonText(h.method)+",\"url\":"+jsonText(h.url)+",\"http\":"+std::to_string(h.status)+",\"duration_ms\":"+std::to_string(h.duration)+",\"refresh\":"+(h.refresh?"true":"false")+",\"error\":"+jsonText(h.error)+"}";}s+="]}";}return s+"]}";}
};
}
