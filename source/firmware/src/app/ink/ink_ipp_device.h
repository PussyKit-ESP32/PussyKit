#pragma once
#include "ink_ipp.h"
#include "ink_tcp.h"
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <lvgl.h>
#include <lwip/sockets.h>
#include <errno.h>
// Match WiFiClient's own boundary: lwIP's C macros must not rename C++ members.
#undef connect
#undef read
#undef write
namespace PussyInk {
inline int ippWriteSome(WiFiClient&client,const uint8_t*data,size_t size){int n=::send(client.fd(),data,size,MSG_DONTWAIT);return n<0&&(errno==EAGAIN||errno==EWOULDBLOCK)?0:n;}
inline bool ippWriteBounded(WiFiClient&client,const uint8_t*data,size_t size){size_t at=0;uint32_t start=millis();while(at<size&&millis()-start<500){int n=ippWriteSome(client,data+at,size-at);if(n<0)return false;at+=n;if(!n)delay(1);}return at==size;}
struct IppEndpoint {
 uint16_t port=0;std::string path;
 std::string authority(uint32_t ip,bool omit=false)const{char s[40];snprintf(s,sizeof(s),"%u.%u.%u.%u",unsigned(ip>>24),unsigned((ip>>16)&255),unsigned((ip>>8)&255),unsigned(ip&255));return std::string(s)+(omit&&port==631?"":":"+std::to_string(port));}
 std::string uri(uint32_t ip,bool omit=false)const{return "ipp://"+authority(ip,omit)+path;}
 bool valid()const{return port&&ippPath(path);}
};
inline bool fetchIpp(uint32_t ip,const IppEndpoint&e,IppCaps&caps){if(!e.valid()||heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)<24576)return false;WiFiClient client;if(!connectTcp(client,ip,e.port,500))return false;client.setTimeout(1);auto body=ippRequest(e.uri(ip),false);std::string header="POST "+e.path+" HTTP/1.1\r\nHost: "+e.authority(ip)+"\r\nContent-Type: application/ipp\r\nContent-Length: "+std::to_string(body.size())+"\r\nConnection: close\r\n\r\n";
 bool sent=ippWriteBounded(client,reinterpret_cast<const uint8_t*>(header.data()),header.size())&&ippWriteBounded(client,body.data(),body.size());IppHttpReply reply;uint32_t start=millis();while(sent&&!reply.done()&&!reply.error()&&millis()-start<1800){unsigned n=0;while(client.available()&&n++<512)reply.feed(uint8_t(client.read()));if(!client.connected()&&!client.available())break;delay(1);}client.stop();uint16_t status=0xffff;
 return sent&&reply.done()&&ippAttributes(reply.body,caps,status)&&caps.ready()&&(caps.uri==e.uri(ip)||caps.uri==e.uri(ip,true));
}
// Foreground discovery performs one bounded action per tick. No Print-Job path here.
class IppDiscoveryProbe {
 enum Stage{Idle,Connect,Write,Read,Done};Stage stage=Idle;WiFiClient socket;IppEndpoint endpoint;uint32_t ip=0,started=0,activity=0;std::string request;size_t offset=0;IppHttpReply response;
 void finish(const char*why,bool success=false){socket.stop();error=why;ok=success;stage=Done;std::string().swap(request);response=IppHttpReply{};}
 public:IppCaps caps;bool ok=false;const char*error="NONE";uint16_t ippStatus=0xffff;
 ~IppDiscoveryProbe(){socket.stop();}
 bool active()const{return stage!=Idle&&stage!=Done;}bool done()const{return stage==Done;}
 void clear(){socket.stop();stage=Idle;offset=0;request.clear();response=IppHttpReply{};caps=IppCaps{};ok=false;error="NONE";}
 void cancel(){finish("CANCELLED");}
 void begin(uint32_t host,const IppEndpoint&e){clear();ip=host;endpoint=e;started=activity=millis();ippStatus=0xffff;if(!e.valid()){finish("INVALID_ENDPOINT");return;}if(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)<24576){finish("HEAP_LIMIT");return;}stage=Connect;}
 void tick(){if(!active())return;if(millis()-started>1800){finish("IPP_TIMEOUT");return;}
  if(stage==Connect){if(!connectTcp(socket,ip,endpoint.port,80)){finish("TCP_CONNECT_FAILED");return;}socket.setTimeout(1);auto body=ippRequest(endpoint.uri(ip),false);request="POST "+endpoint.path+" HTTP/1.1\r\nHost: "+endpoint.authority(ip)+"\r\nContent-Type: application/ipp\r\nContent-Length: "+std::to_string(body.size())+"\r\nConnection: close\r\n\r\n";request.append(reinterpret_cast<const char*>(body.data()),body.size());stage=Write;activity=millis();return;}
  if(stage==Write){size_t n=std::min(size_t(128),request.size()-offset);int sent=ippWriteSome(socket,reinterpret_cast<const uint8_t*>(request.data()+offset),n);if(sent<0||size_t(sent)>n){finish("TCP_WRITE_FAILED");return;}if(sent){offset+=size_t(sent);activity=millis();}if(offset==request.size()){std::string().swap(request);stage=Read;activity=millis();}else if(millis()-activity>500)finish("WRITE_TIMEOUT");return;}
  unsigned n=0;while(socket.available()&&n++<512)response.feed(uint8_t(socket.read()));
  if(response.done()){bool parsed=ippAttributes(response.body,caps,ippStatus);bool sameUri=caps.uri==endpoint.uri(ip)||caps.uri==endpoint.uri(ip,true);if(!parsed)finish("IPP_ATTRIBUTES_INVALID");else if(!sameUri)finish("IPP_URI_MISMATCH");else if(caps.model.empty()||caps.formats.empty())finish("IPP_IDENTITY_MISSING");else finish("NONE",true);return;}
  if(response.error()){finish("HTTP_OR_FRAMING_ERROR");return;}if(!socket.connected()&&!socket.available()){finish("HTTP_EOF_INCOMPLETE");return;}
 }
};
// Small glyph cache resides explicitly in PSRAM, never on loopTask's stack.
class InkGlyphAtlas {
 uint8_t*bits=nullptr;
 public:~InkGlyphAtlas(){if(bits)heap_caps_free(bits);}
 bool load(const TextDocument&doc,const lv_font_t&font){if(!bits)bits=static_cast<uint8_t*>(heap_caps_malloc(32768,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));if(!bits)return false;memset(bits,0,32768);bool used[256]{};for(const auto&line:doc.lines)for(uint8_t c:line)used[c]=true;
  for(unsigned c=32;c<256;++c)if(used[c]){lv_font_glyph_dsc_t d{};if(!lv_font_get_glyph_dsc(&font,&d,c,0)||d.is_placeholder||d.box_w>24||d.box_h>24||!(d.bpp==1||d.bpp==2||d.bpp==4||d.bpp==8))return false;if(!d.box_w||!d.box_h)continue;const uint8_t*bitmap=lv_font_get_glyph_bitmap(d.resolved_font,c);if(!bitmap)return false;int top=18-d.box_h-d.ofs_y,left=(24-int(d.adv_w))/2+d.ofs_x;if(top<0||left<0||top+d.box_h>24||left+d.box_w>24)return false;
   for(unsigned y=0;y<d.box_h;++y)for(unsigned x=0;x<d.box_w;++x){unsigned bit=(y*d.box_w+x)*d.bpp,value=bitmap[bit/8]>>(8-d.bpp-bit%8);if((value&((1u<<d.bpp)-1))>=(1u<<(d.bpp-1))){unsigned at=c*1024+(top+y)*32+left+x;bits[at/8]|=0x80>>(at%8);}}
  }return true;
 }
 bool pixel(uint8_t c,unsigned x,unsigned y)const{if(!bits||x>=24||y>=24)return false;unsigned at=c*1024+y*32+x;return bits[at/8]&(0x80>>(at%8));}
};
}
