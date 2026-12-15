#pragma once
#include "lab_protocol.h"
#ifndef PUSSYSNATCHER_HOST_TEST
#include <Arduino.h>
#include <WiFi.h>
#include <lwip/sockets.h>
#include <lwip/dns.h>
#include <lwip/tcpip.h>
#include <fcntl.h>
#include <cerrno>
#include <atomic>
#endif
namespace PussySnatcher {
#ifndef PUSSYSNATCHER_HOST_TEST
namespace LabDns {
inline portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
inline std::atomic<unsigned> generation{1},state{0};
inline char name[254]{};inline uint32_t address=0;
inline void found(const char*,const ip_addr_t* ip,void* arg){
 auto token=unsigned(reinterpret_cast<uintptr_t>(arg));portENTER_CRITICAL(&lock);
 if(generation.load()==token){address=ip&&IP_IS_V4(ip)?ip4_addr_get_u32(ip_2_ip4(ip)):0;state.store(address?2:3);}
 portEXIT_CRITICAL(&lock);
}
inline void launch(void* arg){char host[254];portENTER_CRITICAL(&lock);if(generation.load()!=unsigned(reinterpret_cast<uintptr_t>(arg))){portEXIT_CRITICAL(&lock);return;}memcpy(host,name,sizeof(host));portEXIT_CRITICAL(&lock);
 ip_addr_t ip{};auto result=dns_gethostbyname(host,&ip,found,arg);if(result==ERR_OK)found(host,&ip,arg);else if(result!=ERR_INPROGRESS)found(host,nullptr,arg);
}
inline unsigned begin(const std::string& host){portENTER_CRITICAL(&lock);unsigned token=++generation;snprintf(name,sizeof(name),"%s",host.c_str());address=0;state=1;portEXIT_CRITICAL(&lock);if(tcpip_callback(launch,reinterpret_cast<void*>(uintptr_t(token)))!=ERR_OK)state=3;return token;}
inline void cancel(){portENTER_CRITICAL(&lock);++generation;state=0;portEXIT_CRITICAL(&lock);}
}
#endif
class LabTransport {
public:
 LabResponse response;std::string request,error;size_t sent=0,received=0;bool pending=false,done=false;uint32_t remote=0;
 ~LabTransport(){cancel();}
 bool start(const LabUrl& url,const std::string& method,const std::string& body,const std::string& cookie,uint32_t now,uint32_t pinned=0,size_t txBudget=65536,size_t rxBudget=524288){
  cancel();txLimit=txBudget;rxLimit=rxBudget;response.reset();error.clear();sent=received=0;done=false;started=now;target=url;remote=pinned;
  if(url.scheme!="http"){error="TLS_ENDPOINT_UNSUPPORTED";done=true;return false;}
  if(method!="get"&&method!="post"){error="HTTP_METHOD_UNSUPPORTED";done=true;return false;}
  auto path=url.path;if(method=="get"&&!body.empty())path+=(path.find('?')==path.npos?"?":"&")+body;
  request=(method=="post"?"POST ":"GET ")+path+" HTTP/1.1\r\nHost: "+url.host+":"+std::to_string(url.port)+"\r\nConnection: close\r\nAccept: text/html,application/json\r\nAccept-Encoding: identity\r\n";
  if(!cookie.empty())request+="Cookie: "+cookie+"\r\n";
  if(method=="post")request+="Content-Type: application/x-www-form-urlencoded\r\nContent-Length: "+std::to_string(body.size())+"\r\n";
  request+="\r\n";if(method=="post")request+=body;
  if(request.size()>txLimit){error="TX_LIMIT";done=true;return false;}
  if(request.size()>8192){error="HTTP_REQUEST_LIMIT";done=true;return false;}
  pending=true;
#ifdef PUSSYSNATCHER_HOST_TEST
  sent=request.size();snatcherTestActionRequest=request;++snatcherTestActionStarts;
#else
  if(!remote){IPAddress ip;if(ip.fromString(url.host.c_str()))remote=uint32_t(ip);else dnsToken=LabDns::begin(url.host);}
#endif
  return true;
 }
 void tick(uint32_t now){if(!pending)return;
  // A caller with a cached clock must never expire a just-started transaction.
  // Signed delta distinguishes a slightly stale clock from normal millis rollover.
  if(int32_t(now-started)>=8000){finish("HTTP_TRANSACTION_TIMEOUT");return;}
#ifndef PUSSYSNATCHER_HOST_TEST
  if(!remote){if(LabDns::generation.load()!=dnsToken){finish("DNS_CANCELLED");return;}auto state=LabDns::state.load();if(state==3){finish("DNS_LOOKUP_FAILED");return;}if(state!=2)return;remote=LabDns::address;}
  if(fd<0){fd=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);if(fd<0){finish("SOCKET_CREATE_FAILED");return;}auto flags=fcntl(fd,F_GETFL,0);if(flags<0||fcntl(fd,F_SETFL,flags|O_NONBLOCK)<0){finish("SOCKET_NONBLOCK_FAILED");return;}
   sockaddr_in address{};address.sin_family=AF_INET;address.sin_port=htons(target.port);address.sin_addr.s_addr=remote;
   auto rc=connect(fd,reinterpret_cast<sockaddr*>(&address),sizeof(address));if(rc<0&&errno!=EINPROGRESS&&errno!=EWOULDBLOCK){finish("HTTP_CONNECT_FAILED");return;}
  }
  if(sent<request.size()){
   fd_set set;FD_ZERO(&set);FD_SET(fd,&set);timeval timeout{};auto ready=select(fd+1,nullptr,&set,nullptr,&timeout);if(ready<0){finish("HTTP_SELECT_FAILED");return;}if(!ready)return;
   int code=0;socklen_t length=sizeof(code);if(getsockopt(fd,SOL_SOCKET,SO_ERROR,&code,&length)<0||code){finish("HTTP_CONNECT_FAILED");return;}
   int n=send(fd,request.data()+sent,std::min(size_t(256),request.size()-sent),0);if(n<0){if(errno==EWOULDBLOCK||errno==EAGAIN)return;finish("HTTP_SEND_FAILED");return;}sent+=n;return;
  }
  if(received>=rxLimit){finish("RX_LIMIT");return;}char buffer[512];int n=recv(fd,buffer,std::min(sizeof(buffer),rxLimit-received),0);if(n<0){if(errno==EWOULDBLOCK||errno==EAGAIN)return;finish("HTTP_READ_FAILED");return;}received+=n;
  if(!response.feed(buffer,size_t(n),n==0)){finish(response.error);return;}if(response.complete)finish({});
#endif
 }
 void finish(const std::string& why){error=why;pending=false;done=true;closeSocket();}
 void cancel(){pending=false;closeSocket();}
#ifdef PUSSYSNATCHER_HOST_TEST
 void fixture(const std::string& raw){received+=raw.size();response.feed(raw.data(),raw.size(),true);finish(response.error);}
#endif
private:
 LabUrl target;uint32_t started=0;size_t txLimit=65536,rxLimit=524288;
#ifndef PUSSYSNATCHER_HOST_TEST
 int fd=-1;unsigned dnsToken=0;
#endif
 void closeSocket(){
#ifndef PUSSYSNATCHER_HOST_TEST
  if(fd>=0){lwip_close(fd);fd=-1;}if(dnsToken){LabDns::cancel();dnsToken=0;}
#endif
 }
};
}
