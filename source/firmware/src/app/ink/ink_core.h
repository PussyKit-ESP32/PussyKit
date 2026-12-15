#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include "../snatcher/quotes.h"

namespace PussyInk {
// IPv4 numbers use network display order: 192.168.1.2 == 0xC0A80102.
struct Binding { uint32_t ip=0,mask=0; char ssid[33]{}; uint8_t bssid[6]{}; bool connected=false; };
struct Range { uint32_t first=0,last=0; };
inline bool privateIp(uint32_t ip){return (ip>>24)==10 || (ip>>20)==0xAC1 || (ip>>16)==0xC0A8;}
inline bool same(const Binding&a,const Binding&b){return a.connected&&b.connected&&a.ip==b.ip&&a.mask==b.mask&&!memcmp(a.ssid,b.ssid,33)&&!memcmp(a.bssid,b.bssid,6);}
inline bool range(const Binding&b,Range&out){
 out={};if(!b.connected||!privateIp(b.ip)||!b.mask)return false;
 uint32_t inverse=~b.mask;if((inverse&(inverse+1))||inverse<3)return false;
 const uint32_t network=b.ip&b.mask,broadcast=network|inverse;
 if(b.ip==network||b.ip==broadcast)return false;
 // Scan the connected /24 neighbourhood intersected with the real subnet.
 const uint32_t local=b.ip&0xFFFFFF00u;
 out.first=network+1>local+1?network+1:local+1;
 out.last=broadcast-1<local+254?broadcast-1:local+254;
 return out.first<=out.last&&out.last-out.first<254&&privateIp(out.first)&&privateIp(out.last);
}
inline bool target(const Binding&b,uint32_t ip){Range r;if(!range(b,r)||!privateIp(ip)||ip==b.ip)return false;const uint32_t network=b.ip&b.mask,broadcast=network|~b.mask;return (ip&b.mask)==network&&ip!=network&&ip!=broadcast;}
enum class Pdl:uint8_t {Unknown,PostScript,Pcl5,Unsupported,Pwg};
inline char lower(char c){return c>='A'&&c<='Z'?char(c+32):c;}
inline bool mime(const char*p,size_t n,const char*expected){size_t m=strlen(expected);if(n!=m)return false;for(size_t i=0;i<n;++i)if(lower(p[i])!=expected[i])return false;return true;}
inline Pdl parsePdl(const char*p,size_t n){
 if(!p||!n||n>255)return Pdl::Unknown;bool any=false,pcl=false;
 for(size_t start=0;start<n;){size_t end=start;while(end<n&&p[end]!=',')++end;size_t a=start,b=end;while(a<b&&(p[a]==' '||p[a]=='\t'))++a;while(b>a&&(p[b-1]==' '||p[b-1]=='\t'))--b;
  if(b>a){any=true;if(mime(p+a,b-a,"application/postscript"))return Pdl::PostScript;if(mime(p+a,b-a,"application/vnd.hp-pcl"))pcl=true;}start=end+1;
 }return pcl?Pdl::Pcl5:any?Pdl::Unsupported:Pdl::Unknown;
}
inline bool supported(Pdl p){return p==Pdl::PostScript||p==Pdl::Pcl5||p==Pdl::Pwg;}
inline const char* pdlName(Pdl p){return p==Pdl::PostScript?"PostScript (advertised)":p==Pdl::Pcl5?"PCL5 (advertised)":p==Pdl::Pwg?"IPP / PWG gray A4":p==Pdl::Unsupported?"Unsupported PDL":"Unknown PDL";}
inline size_t makeJob(Pdl p,unsigned quote,char*out,size_t capacity){
 if(!out||!capacity)return 0;out[0]=0;if((p!=Pdl::PostScript&&p!=Pdl::Pcl5)||quote>=20)return 0;
 if(p==Pdl::Pcl5){int n=snprintf(out,capacity,"\033E\033&l1X\033(s0p10h12v0s0b3T%s\r\n\f\033E",PussySnatcher::text(quote));if(n<0||size_t(n)>=capacity){out[0]=0;return 0;}return size_t(n);}
 char escaped[256]{};size_t used=0;const char*text=PussySnatcher::text(quote);
 for(size_t i=0;text[i];++i){unsigned char c=text[i];if(c<32||c>126)return 0;if(c=='('||c==')'||c=='\\'){if(used+1>=sizeof(escaped))return 0;escaped[used++]='\\';}if(used+1>=sizeof(escaped))return 0;escaped[used++]=char(c);}
 int n=snprintf(out,capacity,"%%!PS-Adobe-3.0\n%%%%Pages: 1\n/#copies 1 def\n<< /NumCopies 1 >> setpagedevice\n/Courier findfont 11 scalefont setfont\n36 720 moveto\n(%s) show\nshowpage\n%%%%EOF\n",escaped);
 if(n<0||size_t(n)>=capacity){out[0]=0;return 0;}return size_t(n);
}
struct Gate {
 Binding binding{};uint32_t ip=0;unsigned quote=0;Pdl pdl=Pdl::Unknown;bool armed=false;
 void clear(){armed=false;}
 bool arm(const Binding&b,uint32_t address,unsigned q,Pdl format){clear();if(!target(b,address)||q>=20||!supported(format))return false;binding=b;ip=address;quote=q;pdl=format;armed=true;return true;}
 bool consume(const Binding&b,uint32_t address,unsigned q,Pdl format){bool ok=armed&&same(binding,b)&&ip==address&&quote==q&&pdl==format&&target(b,address);clear();return ok;}
};
enum class Result:uint8_t {Failed,Sent,Unknown};
inline Result receipt(size_t written,size_t total){return !written?Result::Failed:written==total&&total?Result::Sent:Result::Unknown;}
}
