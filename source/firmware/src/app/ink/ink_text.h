#pragma once
#include "ink_core.h"
#include <string>
#include <vector>
namespace PussyInk {
constexpr size_t TextMaxBytes=8192,TextMaxJob=65536;
constexpr unsigned TextMaxFiles=32,TextColumns=80,TextRows=58,TextMaxPages=8;
constexpr const char* TextDirectory="/PussyInk";
inline bool textName(const std::string& n){
 if(n.size()<5||n.size()>48||n.find("..")!=n.npos)return false;
 for(unsigned char c:n)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c=='.'||c==' '))return false;
 return lower(n[n.size()-4])=='.'&&lower(n[n.size()-3])=='t'&&lower(n[n.size()-2])=='x'&&lower(n.back())=='t';
}
struct TextDocument {
 std::string preview,error;std::vector<std::string> lines;unsigned pages=0;
 bool load(const std::string& input){
  preview.clear();error.clear();lines.clear();pages=0;
  if(input.empty()||input.size()>TextMaxBytes){error="TXT must contain 1 to 8192 bytes.";return false;}
  size_t i=input.compare(0,3,"\xEF\xBB\xBF")==0?3:0;if(i==input.size()){error="TXT is empty after the UTF-8 BOM.";return false;}std::string line;unsigned column=0;bool lastCR=false;
  auto endLine=[&](){lines.push_back(line);line.clear();column=0;};
  auto glyph=[&](unsigned char c){if(column==TextColumns)endLine();line+=char(c);++column;};
  while(i<input.size()){
   size_t begin=i;unsigned char c=input[i++];uint32_t cp=c;unsigned more=0;
   if(c>=0xC2&&c<=0xDF){cp=c&31;more=1;}else if(c>=0xE0&&c<=0xEF){cp=c&15;more=2;}else if(c>=0xF0&&c<=0xF4){cp=c&7;more=3;}else if(c>=128){error="Invalid UTF-8 text.";break;}
   if(i+more>input.size()){error="Incomplete UTF-8 text.";break;}
   for(unsigned j=0;j<more;++j){unsigned char b=input[i++];if((b&0xC0)!=0x80){error="Invalid UTF-8 text.";break;}cp=(cp<<6)|(b&63);}if(!error.empty())break;
   if((more==1&&cp<128)||(more==2&&cp<2048)||(more==3&&cp<65536)||cp>0x10FFFF||(cp>=0xD800&&cp<=0xDFFF)){error="Invalid UTF-8 scalar.";break;}
   if(cp=='\r'||cp=='\n'){if(cp=='\n'&&lastCR){lastCR=false;continue;}lastCR=cp=='\r';endLine();preview+='\n';}
   else{lastCR=false;if(cp=='\t'){unsigned spaces=4-column%4;for(unsigned j=0;j<spaces;++j)glyph(' ');preview.append(spaces,' ');}
    else if(cp<32||(cp>=127&&cp<160)){error="Control characters are not printable.";break;}
    else if(cp>255){error="Printer charset: use ASCII or Latin-1 UTF-8 text.";break;}
    else{glyph(static_cast<unsigned char>(cp));preview.append(input,begin,i-begin);}}
   if(lines.size()>TextRows*TextMaxPages){error="TXT exceeds eight printed pages.";break;}
  }
  if(error.empty()&&(!line.empty()||lines.empty()))endLine();pages=unsigned((lines.size()+TextRows-1)/TextRows);
  if(error.empty()&&(pages==0||pages>TextMaxPages))error="TXT exceeds eight printed pages.";
  if(!error.empty()){preview.clear();lines.clear();pages=0;return false;}return true;
 }
 bool job(Pdl p,std::string& out)const{
  out.clear();if(!error.empty()||!pages||(p!=Pdl::PostScript&&p!=Pdl::Pcl5))return false;
  if(p==Pdl::PostScript){out="%!PS-Adobe-3.0\n%%Pages: "+std::to_string(pages)+"\n/#copies 1 def\n<< /NumCopies 1 >> setpagedevice\n/CourierLatin /Courier findfont dup length dict begin {1 index /FID ne {def} {pop pop} ifelse} forall /Encoding ISOLatin1Encoding def currentdict end definefont pop\n/CourierLatin findfont 10 scalefont setfont\n";}
  else out="\033E\033&l1X\033&l0O\033&l6D\033&l3E\033(0N\033(s0p10h12v0s0b3T";
  for(unsigned page=0;page<pages;++page){
   if(p==Pdl::PostScript)out+="%%Page: "+std::to_string(page+1)+" "+std::to_string(page+1)+"\n";
   for(unsigned row=0;row<TextRows&&page*TextRows+row<lines.size();++row){const auto& line=lines[page*TextRows+row];
    if(p==Pdl::PostScript){out+="36 "+std::to_string(756-int(row)*12)+" moveto\n(";for(unsigned char c:line){if(c>=128){char oct[5];snprintf(oct,sizeof(oct),"\\%03o",unsigned(c));out+=oct;}else{if(c=='('||c==')'||c=='\\')out+='\\';out+=char(c);}}out+=") show\n";}
    else{out+=line;out+="\r\n";}
    if(out.size()>TextMaxJob){out.clear();return false;}
   }out+=p==Pdl::PostScript?"showpage\n":"\f";
  }
  out+=p==Pdl::PostScript?"%%EOF\n":"\033E";if(out.size()>TextMaxJob){out.clear();return false;}return true;
 }
};
}
