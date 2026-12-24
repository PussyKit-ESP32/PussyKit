#include "ir_model.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <climits>
namespace PussyIR {
uint32_t necExtended(uint16_t address,uint16_t command){uint32_t wire=uint32_t(address)|(uint32_t(command)<<16),out=0;for(unsigned i=0;i<32;++i){out=(out<<1)|(wire&1);wire>>=1;}return out;}
std::string trim(std::string s){auto a=s.find_first_not_of(" \t\r\n");return a==s.npos?std::string():s.substr(a,s.find_last_not_of(" \t\r\n")-a+1);}
std::string lower(std::string s){for(char&c:s)if(c>='A'&&c<='Z')c+=32;return s;}
bool safeName(const std::string&s){if(s.empty()||s.size()>48||s=="."||s=="..")return false;for(unsigned char c:s)if(c<32||c==127||c=='/'||c=='\\'||c==':'||c=='*'||c=='?'||c=='"'||c=='<'||c=='>'||c=='|')return false;return true;}
bool safePath(const std::string&s){if(s.empty()||s.size()>192||s[0]!='/'||s.find('\\')!=s.npos||s.find("//")!=s.npos)return false;size_t at=1;while(at<s.size()){auto end=s.find('/',at);if(end==s.npos)end=s.size();auto part=s.substr(at,end-at);if(!safeName(part)||part.back()=='.'||part.back()==' ')return false;at=end+1;}return true;}
std::string slug(const std::string&s){if(!safeName(s))return {};auto o=trim(s);for(char&c:o)if(c==' ')c='_';return o;}
std::string baseName(const std::string&p){auto at=p.find_last_of('/');auto n=p.substr(at==p.npos?0:at+1);if(n.size()>3&&lower(n.substr(n.size()-3))==".ir")n.resize(n.size()-3);for(char&c:n)if(c=='_')c=' ';return n;}
bool TextReader::line(std::string&out,uint32_t&start){if(pos>=text.size()||failed)return false;start=uint32_t(pos);auto end=text.find('\n',pos);if(end==text.npos)end=text.size();if(end-pos>16384||text.find('\0',pos)<end){failed=true;return false;}out=text.substr(pos,end-pos);pos=end<text.size()?end+1:end;return true;}
static bool number(const std::string&s,uint64_t&out,unsigned base=10){if(s.empty())return false;out=0;size_t at=0;if(base==16&&s.size()>2&&s[0]=='0'&&(s[1]=='x'||s[1]=='X'))at=2;if(at==s.size())return false;for(;at<s.size();++at){unsigned char c=s[at];unsigned n=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:99;if(n>=base||out>(UINT64_MAX-n)/base)return false;out=out*base+n;}return true;}
static bool bytes(const std::string&s,std::vector<uint8_t>&out,unsigned maximum){out.clear();size_t at=0;while(at<s.size()){while(at<s.size()&&(s[at]==' '||s[at]=='\t'))++at;if(at==s.size())break;auto end=s.find_first_of(" \t",at);if(end==s.npos)end=s.size();uint64_t n;if(end-at!=2||!number(s.substr(at,2),n,16)||out.size()>=maximum)return false;out.push_back(uint8_t(n));at=end;}return !out.empty();}
std::string validate(const Signal&s){
 if(s.name.empty()||s.name.size()>63||s.name.find_first_of("\r\n")!=s.name.npos)return "Invalid signal name";
 if(s.raw){if(s.frequency<1000||s.frequency>100000||s.duty<1||s.duty>99||s.timings.empty()||s.timings.size()>MaxRaw)return "Invalid RAW carrier or length";uint64_t total=0;for(auto n:s.timings){if(!n||n>MaxFrameUs)return "Invalid RAW duration";total+=n;}if(total>MaxFrameUs)return "RAW frame exceeds two seconds";}
 else {if(s.protocol.empty()||s.protocol.size()>31)return "Missing protocol";for(unsigned char c:s.protocol)if(!std::isalnum(c)&&c!='_'&&c!='-')return "Invalid protocol";if(s.native){if(!s.bits||s.bits>1024||s.state.size()>MaxState||(!s.state.empty()&&s.bits!=s.state.size()*8)|| (s.state.empty()&&s.bits>64))return "Invalid native state";}}
 return {};
}
ReadResult Parser::next(Signal&output,uint32_t&offset){
 if(stopped)return ReadResult::End;Signal s;why.clear();bool named=false;unsigned flags=0;std::string line;uint32_t pos=0;
 auto reject=[&](const char*e){if(why.empty())why=e;};
 while(true){
  if(pending){line=saved;pos=savedAt;pending=false;}else if(!r.line(line,pos))break;
  line=trim(line);if(line.empty())continue;
  if(line[0]=='#'){if(line=="#"&&named&&(flags&1))break;continue;}
  auto colon=line.find(':');if(colon==line.npos){reject("Malformed field");continue;}
  auto key=lower(trim(line.substr(0,colon))),val=trim(line.substr(colon+1));
  if(key=="filetype"){if(named||filetype||val!="IR signals file"){stopped=true;why="Invalid filetype";return ReadResult::Invalid;}filetype=true;continue;}
  if(key=="version"){if(named||version||val!="1"){stopped=true;why="Unsupported file version";return ReadResult::Invalid;}version=true;continue;}
  if(key=="name"){
   if(!filetype||!version){stopped=true;why="Missing Flipper header";return ReadResult::Invalid;}
   if(named){pending=true;saved=line;savedAt=pos;break;}named=true;s.name=val;offset=pos;continue;
  }
  if(!named)continue;
  unsigned bit=key=="type"?1:key=="protocol"?2:key=="address"?4:key=="command"?8:key=="frequency"?16:key=="duty_cycle"?32:key=="data"?64:key=="value"?128:key=="bits"?256:key=="state"?512:key=="encoding"?1024:0;
  if(bit&&(flags&bit)){reject("Duplicate signal field");continue;}flags|=bit;uint64_t n=0;
  if(key=="type"){if(val!="raw"&&val!="parsed")reject("Unsupported signal type");s.raw=val=="raw";}
  else if(key=="protocol")s.protocol=val;
  else if(key=="encoding"){if(val!="native")reject("Unsupported encoding");s.native=val=="native";}
  else if(key=="address"||key=="command"){std::vector<uint8_t>b;if(!bytes(val,b,4))reject("Invalid little-endian field");else{uint32_t result=0;for(unsigned i=0;i<b.size();++i)result|=uint32_t(b[i])<<(8*i);if(key=="address")s.address=result;else s.command=result;}}
  else if(key=="frequency"){if(!number(val,n)||n>100000)reject("Invalid frequency");else s.frequency=uint32_t(n);}
  else if(key=="duty_cycle"){char*end=nullptr;float f=strtof(val.c_str(),&end);if(end!=val.c_str()+val.size()||!(f>0&&f<1))reject("Invalid duty cycle");else s.duty=unsigned(f*100+0.5f);}
  else if(key=="bits"){if(!number(val,n)||n>1024)reject("Invalid bit count");else s.bits=uint16_t(n);}
  else if(key=="value"){if(!number(val,n,16))reject("Invalid native value");else s.value=n;}
  else if(key=="state"){if(!bytes(val,s.state,MaxState))reject("Invalid native state");}
  else if(key=="data"){size_t at=0;while(at<val.size()){while(at<val.size()&&(val[at]==' '||val[at]=='\t'))++at;if(at==val.size())break;auto end=val.find_first_of(" \t",at);if(end==val.npos)end=val.size();if(!number(val.substr(at,end-at),n)||!n||n>MaxFrameUs||s.timings.size()>=MaxRaw){reject("Invalid RAW data");break;}s.timings.push_back(uint32_t(n));at=end;}}
 }
 if(r.bad()){stopped=true;why="Oversized or damaged input";return ReadResult::Invalid;}
 if(!named){stopped=true;return ReadResult::End;}
 if(!(flags&1))reject("Missing signal type");
 if(s.raw){if(!(flags&64)||!(flags&16))reject("Missing RAW data");}
 else if(s.native){if(!(flags&256)||(!(flags&128)&&!(flags&512)))reject("Missing native payload");}
 else if((flags&(2|4|8))!=(2|4|8))reject("Missing parsed fields");
 if(why.empty())why=validate(s);if(why.empty()){output=std::move(s);return ReadResult::Record;}return ReadResult::Invalid;
}
static std::string hexBytes(const std::vector<uint8_t>&b){char h[4];std::string o;for(auto n:b){snprintf(h,sizeof(h),"%02X",n);if(!o.empty())o+=' ';o+=h;}return o;}
std::string serialize(const Signal&s){if(!validate(s).empty())return {};std::string o="#\nname: "+s.name+"\ntype: "+(s.raw?"raw\n":"parsed\n");
 if(s.raw){char duty[16];snprintf(duty,sizeof(duty),"0.%02u",s.duty);o+="frequency: "+std::to_string(s.frequency)+"\nduty_cycle: "+duty+"\ndata:";for(auto n:s.timings)o+=" "+std::to_string(n);o+='\n';}
 else {o+="protocol: "+s.protocol+'\n';if(s.native){o+="encoding: native\nbits: "+std::to_string(s.bits)+'\n';if(!s.state.empty())o+="state: "+hexBytes(s.state)+'\n';else{char value[24];snprintf(value,sizeof(value),"0x%llX",(unsigned long long)s.value);o+="value: "+std::string(value)+'\n';}}
 else {std::vector<uint8_t>a(4),c(4);for(unsigned i=0;i<4;++i){a[i]=uint8_t(s.address>>(8*i));c[i]=uint8_t(s.command>>(8*i));}o+="address: "+hexBytes(a)+"\ncommand: "+hexBytes(c)+'\n';}}return o;
}
std::string categoryName(Category c){static const char*n[]={"TV","AC","Audio","Projector","Fan","Lighting","Other"};return n[unsigned(c)<7?unsigned(c):6];}
Category categoryFor(const std::string&p){auto n=lower(p);
 // Prefer actual category folders over ambiguous manufacturer/model words.
 Category folder=Category::Other;bool known=false;size_t at=0;
 while(at<n.size()){auto end=n.find('/',at);if(end==n.npos)break;auto part=n.substr(at,end-at);at=end+1;
  if(part=="tv"||part=="tvs"||part=="televisions"){folder=Category::TV;known=true;}
  else if(part=="ac"||part=="acs"||part=="air_conditioners"){folder=Category::AC;known=true;}
  else if(part=="audio"||part=="speakers"||part=="receivers"||part=="soundbars"){folder=Category::Audio;known=true;}
  else if(part=="projector"||part=="projectors"){folder=Category::Projector;known=true;}
  else if(part=="fan"||part=="fans"){folder=Category::Fan;known=true;}
  else if(part=="lighting"||part=="led_lighting"){folder=Category::Lighting;known=true;}
 }if(known)return folder;
if(n.find("condition")!=n.npos||n.find("/ac/")!=n.npos||n.rfind("ac/",0)==0||n.find("/acs/")!=n.npos)return Category::AC;if(n.find("projector")!=n.npos)return Category::Projector;if(n.find("audio")!=n.npos||n.find("speaker")!=n.npos||n.find("receiver")!=n.npos||n.find("soundbar")!=n.npos)return Category::Audio;if(n.find("fan")!=n.npos)return Category::Fan;if(n.find("led")!=n.npos||n.find("light")!=n.npos)return Category::Lighting;if(n.find("tv")!=n.npos||n.find("television")!=n.npos)return Category::TV;return Category::Other;}
bool matches(const std::string&p,Category c,const std::string&brand,const std::string&model){auto n=lower(p);return (c==Category::Other||categoryFor(n)==c)&&n.find(lower(brand))!=n.npos&&n.find(lower(model))!=n.npos;}
Key keyFor(const std::string&name){std::string n;for(unsigned char c:lower(name))if(std::isalnum(c)||c=='+'||c=='-')n+=char(c);
 static const struct{const char*s;Key k;} names[]={
 {"power",Key::Power},{"poweron",Key::On},{"on",Key::On},{"off",Key::Off},{"poweroff",Key::Off},
 {"vol+",Key::VolumeUp},{"volup",Key::VolumeUp},{"volumeup",Key::VolumeUp},{"volume+",Key::VolumeUp},
 {"vol-",Key::VolumeDown},{"voldn",Key::VolumeDown},{"voldown",Key::VolumeDown},{"volumedown",Key::VolumeDown},{"volume-",Key::VolumeDown},
 {"ch+",Key::ChannelUp},{"chnext",Key::ChannelUp},{"channelup",Key::ChannelUp},{"ch-",Key::ChannelDown},{"chprev",Key::ChannelDown},{"channeldown",Key::ChannelDown},
 {"mute",Key::Mute},{"up",Key::Up},{"down",Key::Down},{"left",Key::Left},{"right",Key::Right},{"ok",Key::OK},{"enter",Key::OK},{"select",Key::OK},
 {"home",Key::Home},{"menu",Key::Menu},{"back",Key::Back},{"return",Key::Back},{"source",Key::Input},{"input",Key::Input},{"inputnext",Key::Input},
 {"temp+",Key::TempUp},{"tempup",Key::TempUp},{"temperatureup",Key::TempUp},{"temp-",Key::TempDown},{"tempdown",Key::TempDown},{"temperaturedown",Key::TempDown},
 {"mode",Key::Mode},{"fan",Key::Fan},{"fanspeed",Key::Fan},{"swing",Key::Swing},{"play",Key::Play},{"pause",Key::Pause},{"next",Key::Next},{"prev",Key::Previous},{"previous",Key::Previous},
 {"speedup",Key::SpeedUp},{"speed+",Key::SpeedUp},{"speeddn",Key::SpeedDown},{"speeddown",Key::SpeedDown},{"speed-",Key::SpeedDown},{"brightnessup",Key::BrightnessUp},{"brt+",Key::BrightnessUp},{"brightnessdn",Key::BrightnessDown},{"brightnessdown",Key::BrightnessDown},{"brt-",Key::BrightnessDown}};
 for(auto&i:names)if(n==i.s)return i.k;return Key::Unknown;
}
std::vector<Control> makeLayout(Category cat,const std::vector<ButtonRef>&keys){
 std::vector<Control> out;auto add=[&](Key k,Rect b){for(unsigned i=0;i<keys.size();++i)if(keys[i].enabled&&keyFor(keys[i].name)==k){out.push_back({k,i,b});return;}};
 if(cat==Category::TV){add(Key::Power,{0,18,70,26});add(Key::On,{76,18,70,26});add(Key::Off,{152,18,70,26});add(Key::Input,{228,18,74,26});add(Key::Mute,{0,49,56,26});add(Key::Up,{122,49,58,26});add(Key::Menu,{246,49,56,26});add(Key::VolumeDown,{0,80,56,26});add(Key::Left,{61,80,56,26});add(Key::OK,{122,80,58,26});add(Key::Right,{185,80,56,26});add(Key::VolumeUp,{246,80,56,26});add(Key::ChannelDown,{0,111,56,26});add(Key::Back,{61,111,56,26});add(Key::Down,{122,111,58,26});add(Key::Home,{185,111,56,26});add(Key::ChannelUp,{246,111,56,26});}
 else if(cat==Category::AC){add(Key::Power,{0,20,96,29});add(Key::On,{102,20,96,29});add(Key::Off,{204,20,98,29});add(Key::TempDown,{0,57,147,44});add(Key::TempUp,{155,57,147,44});add(Key::Mode,{0,109,96,29});add(Key::Fan,{102,109,96,29});add(Key::Swing,{204,109,98,29});}
 else {const Key order[]={Key::Power,Key::On,Key::Off,Key::Mute,Key::VolumeDown,Key::VolumeUp,Key::Play,Key::Pause,Key::Next,Key::Previous,Key::Input,Key::Fan,Key::Swing,Key::SpeedDown,Key::SpeedUp,Key::BrightnessDown,Key::BrightnessUp,Key::Mode};for(auto k:order){if(out.size()>=12)break;unsigned i=out.size();add(k,{int(i%3)*103,int(i/3)*31+16,96,27});}}
 if(out.empty())for(unsigned k=0;k<keys.size()&&out.size()<12;++k)if(keys[k].enabled){unsigned i=out.size();out.push_back({Key::Unknown,k,{int(i%3)*103,int(i/3)*31+16,96,27}});}
 return out;
}
int layoutIndex(const std::vector<Control>&v,Key k){for(unsigned i=0;i<v.size();++i)if(v[i].key==k)return int(i);return -1;}
bool layoutContains(const std::vector<Control>&v,Key k){return layoutIndex(v,k)>=0;}
unsigned navigate(const std::vector<Control>&v,unsigned at,int dx,int dy){if(v.empty()||at>=v.size())return 0;auto a=v[at].box;int ax=a.x+a.w/2,ay=a.y+a.h/2;long best=LONG_MAX;unsigned result=at;
 for(unsigned i=0;i<v.size();++i){if(i==at)continue;auto b=v[i].box;int x=b.x+b.w/2-ax,y=b.y+b.h/2-ay;int main=dx?x*dx:y*dy,cross=dx?abs(y):abs(x);if(main<=0)continue;long score=long(main)+long(cross)*4;if(score<best){best=score;result=i;}}
 return result;
}
void SearchCycle::start(uint32_t now,unsigned ms){state=State::Running;next=now;interval=std::max(500u,std::min(5000u,ms));seen.clear();}
bool SearchCycle::due(uint32_t now)const{return state==State::Running&&seen.size()<32&&int32_t(now-next)>=0;}
bool SearchCycle::admit(const std::string&p,uint32_t offset){if(seen.size()>=32)return false;for(auto&i:seen)if(i.first==p&&i.second==offset)return false;seen.emplace_back(p,offset);return true;}
}
