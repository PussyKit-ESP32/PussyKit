#pragma once
#include "ink_text.h"
#include <functional>
#include <algorithm>
#include <cctype>
namespace PussyInk {
// Small, explicit IPP subset. No document is submitted by capability discovery.
constexpr size_t IppMaxReply=16384,IppMaxJob=16*1024*1024;
inline uint32_t be32(const uint8_t*p){return uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|p[3];}
inline void put32(std::vector<uint8_t>&b,size_t at,uint32_t v){for(int i=3;i>=0;--i){b[at+i]=uint8_t(v);v>>=8;}}
inline bool ippPath(const std::string&p){if(p.empty()||p.size()>96||p[0]!='/'||p.find("..")!=p.npos)return false;for(unsigned char c:p)if(c<=32||c>=127||c=='?'||c=='#'||c=='\\')return false;return true;}
inline void attribute(std::vector<uint8_t>&b,uint8_t tag,const std::string&name,const std::string&value){b.push_back(tag);b.push_back(name.size()>>8);b.push_back(name.size());b.insert(b.end(),name.begin(),name.end());b.push_back(value.size()>>8);b.push_back(value.size());b.insert(b.end(),value.begin(),value.end());}
inline std::vector<uint8_t> ippRequest(const std::string&uri,bool print){std::vector<uint8_t>b{1,1,0,uint8_t(print?2:11),0,0,0,1,1};attribute(b,0x47,"attributes-charset","utf-8");attribute(b,0x48,"attributes-natural-language","en");attribute(b,0x45,"printer-uri",uri);
 // RFC 8011 permits name or keyword for media. Canon TS5000 rejects keyword
 // with IPP 0x0500; the identical A4 name value validates and prints correctly.
 if(print){attribute(b,0x22,"ipp-attribute-fidelity",std::string(1,1));attribute(b,0x49,"document-format","image/pwg-raster");b.push_back(2);attribute(b,0x42,"media","iso_a4_210x297mm");attribute(b,0x21,"copies",std::string("\0\0\0\1",4));attribute(b,0x44,"sides","one-sided");}
 else{bool first=true;for(auto n:{"document-format-supported","pwg-raster-document-type-supported","pwg-raster-document-resolution-supported","media-supported","operations-supported","printer-uri-supported","printer-make-and-model","printer-uuid"}){attribute(b,0x44,first?"requested-attributes":"",n);first=false;}}
 b.push_back(3);return b;}
struct IppCaps {bool raster=false,gray=false,a4=false,print=false;unsigned dpi=0;std::string uri,model,uuid,formats;bool ready()const{return raster&&gray&&a4&&print&&dpi&&!uri.empty()&&!uuid.empty();}};
inline bool ippAttributes(const std::vector<uint8_t>&b,IppCaps&c,uint16_t&status){c=IppCaps{};if(b.size()<9||b.size()>IppMaxReply||b[0]!=1&&b[0]!=2||be32(b.data()+4)!=1)return false;status=uint16_t(b[2])<<8|b[3];if(status>0xff)return false;size_t p=8;std::string name;unsigned count=0;
 while(p<b.size()&&++count<=256){uint8_t tag=b[p++];if(tag==3)return p==b.size();if(tag<16){if(tag!=1&&tag!=2&&tag!=4&&tag!=5)return false;name.clear();continue;}if(p+2>b.size())return false;size_t n=uint16_t(b[p])<<8|b[p+1];p+=2;if(n>128||p+n+2>b.size())return false;if(n)name.assign(reinterpret_cast<const char*>(b.data()+p),n);else if(name.empty())return false;p+=n;n=uint16_t(b[p])<<8|b[p+1];p+=2;if(n>2048||p+n>b.size())return false;const uint8_t*v=b.data()+p;std::string text(reinterpret_cast<const char*>(v),n);p+=n;
  if(name=="document-format-supported"&&tag==0x49){if(text=="image/pwg-raster")c.raster=true;bool safe=!text.empty()&&text.size()<=64;for(unsigned char ch:text)if(ch<33||ch>126||ch==','||ch=='"'||ch=='\\')safe=false;if(safe&&c.formats.size()+text.size()+1<=256){if(!c.formats.empty())c.formats+=",";c.formats+=text;}}
  if(name=="pwg-raster-document-type-supported"&&tag==0x44&&text=="sgray_8")c.gray=true;
  if(name=="media-supported"&&tag==0x44&&text=="iso_a4_210x297mm")c.a4=true;
  if(name=="operations-supported"&&tag==0x23&&n==4&&be32(v)==2)c.print=true;
  if(name=="pwg-raster-document-resolution-supported"&&tag==0x32&&n==9&&v[8]==3&&be32(v)==be32(v+4)&&(be32(v)==300||be32(v)==600))c.dpi=c.dpi==300?300:be32(v);
  if(name=="printer-uri-supported"&&tag==0x45&&c.uri.empty()&&text.size()<=160)c.uri=text;
  if(name=="printer-make-and-model"&&tag==0x41&&text.size()<=63)c.model=text;
  if(name=="printer-uuid"&&tag==0x45&&text.size()<=64&&text.compare(0,9,"urn:uuid:")==0)c.uuid=text;
 }return false;}
// One generated row, no page buffer. Glyph callback is an immutable 24x24 mask.
class PwgRows {
 const TextDocument&doc;std::function<bool(uint8_t,unsigned,unsigned)>ink;unsigned dpi,w,h,page=0,row=0;bool sync=true,header=true;
 bool pixel(unsigned x,unsigned y)const{unsigned factor=600/dpi;x*=factor;y*=factor;if(x<200||y<200)return false;x-=200;y-=200;unsigned col=x/57,line=y/110,gy=y%110,gx=x%57;if(line>=TextRows||gy>=96||gx>=56)return false;size_t at=page*TextRows+line;if(at>=doc.lines.size()||col>=doc.lines[at].size())return false;return ink(uint8_t(doc.lines[at][col]),gx*24/56,gy/4);}
 public:
 PwgRows(const TextDocument&d,unsigned resolution,std::function<bool(uint8_t,unsigned,unsigned)>glyph):doc(d),ink(glyph),dpi(resolution),w(resolution==600?4961:2480),h(resolution==600?7016:3508){}
 bool valid()const{return doc.error.empty()&&doc.pages&&doc.pages<=8&&(dpi==300||dpi==600);}
 void reset(){page=row=0;sync=header=true;}
 unsigned progress()const{return page*h+row;}unsigned totalRows()const{return doc.pages*h;}
 bool next(std::vector<uint8_t>&b){b.clear();if(!valid()||page>=doc.pages)return false;if(sync){sync=false;b={'R','a','S','2'};return true;}
  if(header){header=false;b.assign(1796,0);memcpy(b.data(),"PwgRaster",9);put32(b,276,dpi);put32(b,280,dpi);put32(b,340,1);put32(b,352,595);put32(b,356,842);put32(b,372,w);put32(b,376,h);put32(b,384,8);put32(b,388,8);put32(b,392,w);put32(b,400,18);put32(b,420,1);put32(b,452,doc.pages);put32(b,456,1);put32(b,460,1);memcpy(b.data()+1732,"iso_a4_210x297mm",16);return true;}
  b.reserve(2*w+1);b.push_back(0);for(unsigned x=0;x<w;){bool value=pixel(x,row);unsigned n=1;while(n<128&&x+n<w&&pixel(x+n,row)==value)++n;b.push_back(n-1);b.push_back(value?0:255);x+=n;}
  if(++row==h){row=0;++page;header=true;}return true;
 }
};
// Incremental bounded HTTP response parser for the manually submitted job.
class IppHttpReply {
 enum Phase{Status,Headers,Body,ChunkSize,ChunkBody,ChunkEnd,Trailers,Done,Error};Phase phase=Status;std::string line;size_t left=0,headerBytes=0;bool length=false,chunked=false,informational=false;unsigned crlf=0,interimCount=0;
 void fail(){phase=Error;}
 void finishLine(){if(phase==Status){if(line.size()<12||(line.compare(0,9,"HTTP/1.1 ")&&line.compare(0,9,"HTTP/1.0 "))||(line.size()>12&&line[12]!=' ')){fail();return;}unsigned code=0;for(unsigned i=9;i<12;++i){if(line[i]<'0'||line[i]>'9'){fail();return;}code=code*10+unsigned(line[i]-'0');}informational=code>=100&&code<200;if(informational){if(code==101||++interimCount>4){fail();return;}}else if(code!=200){fail();return;}phase=Headers;}
  else if(phase==Headers){if(line.empty()){if(informational){if(length||chunked){fail();return;}left=0;length=chunked=type=false;informational=false;phase=Status;return;}if(length==chunked){fail();return;}phase=chunked?ChunkSize:left?Body:Done;}else{auto at=line.find(':');if(at==line.npos){fail();return;}std::string key=line.substr(0,at),v=line.substr(at+1);for(char&c:key)c=lower(c);while(!v.empty()&&v[0]==' ')v.erase(0,1);if(key=="content-length"){if(informational||length||v.empty()||v.size()>6){fail();return;}left=0;for(char c:v){if(c<'0'||c>'9'){fail();return;}left=left*10+c-'0';}if(left>IppMaxReply){fail();return;}length=true;}else if(key=="transfer-encoding"){for(char&c:v)c=lower(c);if(informational||chunked||v!="chunked"){fail();return;}chunked=true;}else if(key=="content-type"&&!informational){if(v.compare(0,15,"application/ipp")){fail();return;}type=true;}}}
  else if(phase==ChunkSize){if(line.empty()||line.size()>8){fail();return;}left=0;for(char c:line){unsigned digit=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:99;if(digit>15){fail();return;}left=left*16+digit;}if(left>IppMaxReply-body.size()){fail();return;}phase=left?ChunkBody:Trailers;}
  else if(phase==Trailers&&line.empty())phase=Done;
 }
 public:std::vector<uint8_t>body;bool type=false;
 void feed(uint8_t c){if(phase==Error||phase==Done)return;if(phase==Body||phase==ChunkBody){if(body.size()>=IppMaxReply){fail();return;}body.push_back(c);if(!--left){phase=phase==Body?Done:ChunkEnd;crlf=0;}return;}if(phase==ChunkEnd){if(c!=(crlf?10:13)){fail();return;}if(++crlf==2)phase=ChunkSize;return;}if(++headerBytes>8192||line.size()>1024){fail();return;}if(c==10){if(line.empty()||line.back()!=13){fail();return;}line.pop_back();finishLine();line.clear();}else line+=char(c);}
 bool done()const{return phase==Done&&type;}bool error()const{return phase==Error||phase==Done&&!type;}
};
}
