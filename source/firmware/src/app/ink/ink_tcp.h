#pragma once
#include <cstdint>
namespace PussyInk {
struct TcpWait {long seconds,microseconds;};
constexpr TcpWait tcpWait(unsigned ms){return {long(ms/1000),long(ms%1000)*1000};}
// Socket operations are injected for a focused lifecycle regression test.
template<class Client,class Driver>
bool connectTcpUsing(Client&client,uint32_t ip,uint16_t port,unsigned ms,Driver&driver){
 client.stop();if(!port||!ms||ms>500)return false;
 int fd=driver.open();if(fd<0)return false;
 if(!driver.start(fd,ip,port)||!driver.wait(fd,tcpWait(ms))||!driver.finish(fd,tcpWait(ms))){driver.releaseSocket(fd);return false;}
 driver.adopt(client,fd);return true;
}
}
#ifndef PUSSYINK_TCP_MODEL_ONLY
#include <WiFi.h>
#if defined(PUSSYINK_HOST_TEST) || defined(PUSSYINK_TCP_FAKE_TRANSPORT)
namespace PussyInk {
inline bool connectTcp(WiFiClient&client,uint32_t ip,uint16_t port,unsigned ms){return client.connect(IPAddress(ip>>24,ip>>16,ip>>8,ip),port,ms);}
}
#else
#include <lwip/sockets.h>
#include <fcntl.h>
#include <errno.h>
#undef connect
#undef read
#undef write
namespace PussyInk {
// Arduino 2.0.6 WiFiClient truncates subsecond connect timeouts to zero.
// Own only this app's connection setup; retain WiFiClient for established I/O.
struct InkTcpDriver {
 int open(){int fd=::socket(AF_INET,SOCK_STREAM,0);if(fd>=0&&fcntl(fd,F_SETFL,O_NONBLOCK)<0){::lwip_close(fd);return -1;}return fd;}
 bool start(int fd,uint32_t ip,uint16_t port){sockaddr_in address{};address.sin_family=AF_INET;address.sin_port=htons(port);address.sin_addr.s_addr=htonl(ip);int result=::lwip_connect(fd,reinterpret_cast<sockaddr*>(&address),sizeof(address));return result==0||(result<0&&errno==EINPROGRESS);}
 bool wait(int fd,TcpWait budget){fd_set writable;FD_ZERO(&writable);FD_SET(fd,&writable);timeval time{budget.seconds,budget.microseconds};int result=::select(fd+1,nullptr,&writable,nullptr,&time);if(result<=0)return false;int error=0;socklen_t length=sizeof(error);return ::getsockopt(fd,SOL_SOCKET,SO_ERROR,&error,&length)==0&&error==0;}
 bool finish(int fd,TcpWait budget){timeval time{budget.seconds,budget.microseconds};int flags=fcntl(fd,F_GETFL,0);return flags>=0&&fcntl(fd,F_SETFL,flags&~O_NONBLOCK)==0&&::setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&time,sizeof(time))==0&&::setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&time,sizeof(time))==0;}
 void releaseSocket(int fd){::lwip_close(fd);}
 void adopt(WiFiClient&client,int fd){client=WiFiClient(fd);}
};
inline bool connectTcp(WiFiClient&client,uint32_t ip,uint16_t port,unsigned ms){InkTcpDriver driver;return connectTcpUsing(client,ip,port,ms,driver);}
}
#endif
#endif
