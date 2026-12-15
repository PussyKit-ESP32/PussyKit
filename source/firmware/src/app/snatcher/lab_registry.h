#pragma once
#include "endpoint_model.h"
#include <cstring>
#include <cstdio>
#include <cstddef>
#include <vector>
namespace PussySnatcher {
inline const char* deviceHint(std::string ssid){for(char& c:ssid)if(c>='A'&&c<='Z')c+=32;
 if(ssid.find("marauder")!=ssid.npos)return "ESP32 Marauder";
 if(ssid.find("bruce")!=ssid.npos)return "Bruce";
 if(ssid.find("evil")!=ssid.npos||ssid.find("cardputer")!=ssid.npos)return "EvilCardputer / Evil-M5";
 if(ssid.find("nemo")!=ssid.npos)return "NEMO";
 if(ssid.find("pineapple")!=ssid.npos)return "WiFi Pineapple";
 return "Unknown homelab";
}
struct LabEndpoint {uint8_t bssid[6]{},ssidLength=0,channel=0;char ssid[33]{},device[32]{},url[256]{};};
struct LabRegistry {
 uint32_t magic=0x32534b50,revision=0,count=0;LabEndpoint entries[16]{};uint32_t checksum=0;
 uint32_t hash()const{auto p=reinterpret_cast<const uint8_t*>(this);uint32_t h=2166136261u;for(size_t i=0;i<offsetof(LabRegistry,checksum);++i){h^=p[i];h*=16777619u;}return h;}
 void seal(){++revision;checksum=hash();}
 bool valid()const{if(magic!=0x32534b50||!revision||count>16||checksum!=hash())return false;for(unsigned i=0;i<count;++i){auto&e=entries[i];if(e.ssidLength>32||e.channel>14||!memchr(e.url,0,sizeof(e.url))||!memchr(e.device,0,sizeof(e.device)))return false;LabUrl u;if(!u.parse(e.url))return false;}return true;}
 bool add(const LabEndpoint& endpoint){LabUrl url;if(!url.parse(endpoint.url)||endpoint.ssidLength==0||endpoint.ssidLength>32)return false;
  for(unsigned i=0;i<count;++i)if(!memcmp(entries[i].bssid,endpoint.bssid,6)&&!strcmp(entries[i].url,endpoint.url)){entries[i]=endpoint;return true;}
  if(count==16)return false;entries[count++]=endpoint;return true;
 }
 // Versioned compact wire format. Legacy fixed-size A/B blobs remain readable.
 std::vector<uint8_t> pack()const{
  std::vector<uint8_t> out;if(!valid())return out;
  auto put=[&](uint32_t n,unsigned bytes){while(bytes--){out.push_back(uint8_t(n));n>>=8;}};
  put(0x33534b50,4);put(revision,4);put(count,1);
  for(unsigned i=0;i<count;++i){auto&e=entries[i];out.insert(out.end(),e.bssid,e.bssid+6);put(e.channel,1);put(e.ssidLength,1);out.insert(out.end(),e.ssid,e.ssid+e.ssidLength);
   auto d=strlen(e.device),u=strlen(e.url);put(uint32_t(d),1);out.insert(out.end(),e.device,e.device+d);put(uint32_t(u),2);out.insert(out.end(),e.url,e.url+u);}
  uint32_t h=2166136261u;for(auto c:out)h=(h^c)*16777619u;put(h,4);return out;
 }
 bool unpack(const std::vector<uint8_t>& in){
  if(in.size()<13||in.size()>sizeof(LabRegistry))return false;size_t pos=0;auto get=[&](unsigned n){uint32_t v=0;for(unsigned j=0;j<n;++j)v|=uint32_t(in[pos++])<<(8*j);return v;};
  if(get(4)!=0x33534b50)return false;uint32_t rev=get(4);unsigned used=get(1);if(!rev||used>16)return false;
  uint32_t h=2166136261u;for(size_t i=0;i<in.size()-4;++i)h=(h^in[i])*16777619u;
  size_t end=in.size()-4;uint32_t stored=0;for(unsigned j=0;j<4;++j)stored|=uint32_t(in[end+j])<<(8*j);if(h!=stored)return false;
  *this=LabRegistry{};revision=rev;count=used;
  for(unsigned i=0;i<used;++i){auto&e=entries[i];if(end-pos<8)return false;memcpy(e.bssid,in.data()+pos,6);pos+=6;e.channel=uint8_t(get(1));e.ssidLength=uint8_t(get(1));
   if(!e.ssidLength||e.ssidLength>32||end-pos<size_t(e.ssidLength)+1)return false;memcpy(e.ssid,in.data()+pos,e.ssidLength);pos+=e.ssidLength;
   unsigned d=get(1);if(d>=sizeof(e.device)||end-pos<size_t(d)+2)return false;memcpy(e.device,in.data()+pos,d);pos+=d;
   unsigned u=get(2);if(!u||u>=sizeof(e.url)||end-pos<u)return false;memcpy(e.url,in.data()+pos,u);pos+=u;}
  checksum=hash();return pos==end&&valid();
 }
};
}
