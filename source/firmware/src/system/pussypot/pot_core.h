#pragma once
#include <cstdint>
#include <string>
#include <array>
namespace PussyPot {
enum class Profile:uint8_t{Linux,Iot,Router,Nas,Custom};enum class Service:uint8_t{Telnet,Http};
enum class Kind:uint8_t{Visitor,Repeated,MultiPort,Login,Command,End,Summary,Error};
struct Command {uint32_t at=0,session=0,source=0,order=0,seq=0;char input[129]{},reply[97]{},category[28]{};};
struct Event {uint32_t at=0,source=0,session=0,seq=0;Kind kind=Kind::Visitor;Service service=Service::Telnet;uint8_t severity=0;};
struct Visitor {uint32_t source=0,first=0,last=0,connections=0;uint8_t services=0;};
struct Session {uint32_t id=0,source=0,started=0,last=0,commands=0;Service service=Service::Telnet;bool open=false;};
enum class Decode {More,Line,Overflow,Invalid};
class Decoder {std::string line;unsigned state=0,sub=0;bool cr=false;public:Decode feed(uint8_t,bool);std::string take(){auto s=line;clear();return s;}void clear(){line.clear();state=sub=0;cr=false;}void release(){std::string{}.swap(line);state=sub=0;cr=false;}};
class HttpRequest {unsigned lines=0,bytes=0;bool finished=false,head=false,good=false,auth=false;unsigned code=200;public:bool line(const std::string&);bool done()const{return finished;}bool loginAttempt()const{return auth;}std::string response()const;void clear(){*this=HttpRequest{};}};
std::string envelope(const std::string&);bool readEnvelope(const std::string&,std::string&);
enum class Delivery {Sent,Rejected,Uncertain,Retry};Delivery deliveryOutcome(unsigned,bool);std::string notificationJson(Kind,uint32_t,uint32_t,uint32_t,uint32_t);
class Core {
 char identity[25]="Lab device";bool active=false;Profile persona=Profile::Linux;uint32_t run=0,next=0,seq=0,drops=0;unsigned ch=0,cn=0,eh=0,en=0,vn=0,sh=0,sn=0;std::array<Session,32> sessions{};
 std::array<Command,64> history{};std::array<Event,64> events{};std::array<Visitor,32> visitors{};std::array<Session,2> clients{};
 public:bool start(uint32_t,Profile,const std::string& custom="Lab device");void stop(const char*);bool running()const{return active;}
 int accept(uint32_t,Service,uint32_t);bool line(int,const std::string&,uint32_t,std::string&);void end(int,uint32_t);void tick(uint32_t);
 void event(Kind,Service,uint32_t,uint32_t,uint32_t,uint8_t=0);
 const Session&session(unsigned i)const{return clients[i%2];}const Command&command(unsigned i)const{return history[(ch+63-i%64)%64];}
 const Event&eventAt(unsigned i)const{return events[(eh+63-i%64)%64];}const Visitor&visitor(unsigned i)const{return visitors[i%32];}
 unsigned sessionHistoryCount()const{return sn;}const Session&sessionAt(unsigned i)const{return sessions[(sh+31-i%32)%32];}
 unsigned commandCount()const{return cn;}unsigned eventCount()const{return en;}unsigned visitorCount()const{return vn;}uint32_t historyDrops()const{return drops;}uint32_t runId()const{return run;}
 std::string exportHistory(const char*)const;static const char*profileName(Profile);static const char*kindName(Kind);static std::string address(uint32_t);
};
}
