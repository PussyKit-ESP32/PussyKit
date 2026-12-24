#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <cstddef>
namespace PussyIR {
constexpr unsigned MaxRaw=1024,MaxState=128,MaxButtons=128,PageSize=24;
constexpr uint32_t MaxFile=1024*1024,MaxFrameUs=2000000;
enum class Category {TV,AC,Audio,Projector,Fan,Lighting,Other};
enum class Key {Unknown,Power,On,Off,VolumeUp,VolumeDown,ChannelUp,ChannelDown,Mute,Up,Down,Left,Right,OK,Home,Menu,Back,Input,TempUp,TempDown,Mode,Fan,Swing,Play,Pause,Next,Previous,SpeedUp,SpeedDown,BrightnessUp,BrightnessDown};
struct Signal {
 std::string name,protocol;bool raw=false,native=false;uint32_t address=0,command=0,frequency=38000;
 uint64_t value=0;uint16_t bits=0;unsigned duty=33;std::vector<uint32_t> timings;std::vector<uint8_t> state;
};
struct Reader {virtual ~Reader()=default;virtual bool line(std::string&,uint32_t&)=0;virtual bool bad()const=0;};
class TextReader:public Reader {
 std::string text;size_t pos=0;bool failed=false;
public:explicit TextReader(std::string s):text(std::move(s)){}bool line(std::string&,uint32_t&)override;bool bad()const override{return failed;}
};
enum class ReadResult {Record,End,Invalid};
class Parser {
 Reader&r;bool filetype=false,version=false,stopped=false,pending=false;std::string saved,why;uint32_t savedAt=0;
public:explicit Parser(Reader&reader,bool headerVerified=false):r(reader),filetype(headerVerified),version(headerVerified){}
 ReadResult next(Signal&,uint32_t&);const std::string&error()const{return why;}
};
uint32_t necExtended(uint16_t address,uint16_t command);
std::string validate(const Signal&),serialize(const Signal&),lower(std::string),trim(std::string);
bool safePath(const std::string&),safeName(const std::string&);
std::string slug(const std::string&),baseName(const std::string&),categoryName(Category);
Category categoryFor(const std::string&);
bool matches(const std::string&,Category,const std::string&,const std::string&);
Key keyFor(const std::string&);
struct ButtonRef {std::string name;uint32_t offset=0;std::string protocol;bool raw=false,native=false,enabled=true;};
struct Rect {int x=0,y=0,w=0,h=0;};
struct Control {Key key=Key::Unknown;unsigned index=0;Rect box;};
std::vector<Control> makeLayout(Category,const std::vector<ButtonRef>&);
int layoutIndex(const std::vector<Control>&,Key);
bool layoutContains(const std::vector<Control>&,Key);
unsigned navigate(const std::vector<Control>&,unsigned,int,int);
class SearchCycle {
 enum class State {Stopped,Running,Paused};State state=State::Stopped;uint32_t next=0,interval=1500;
 std::vector<std::pair<std::string,uint32_t>> seen;
public:void start(uint32_t,unsigned);void pause(){state=State::Paused;}void resume(uint32_t now){if(state==State::Paused){state=State::Running;next=now;}}void stop(){state=State::Stopped;}
 bool due(uint32_t)const;bool admit(const std::string&,uint32_t);void sent(uint32_t now){next=now+interval;}bool running()const{return state==State::Running;}bool paused()const{return state==State::Paused;}unsigned count()const{return unsigned(seen.size());}
};
}
