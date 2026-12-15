#pragma once
// Report serialization from USB HID usage tables, independent of legacy BLE libraries.
#include <array>
#include <cstdint>
#include <cstring>
namespace pk_hid {
struct Key { uint8_t usage=0,modifier=0; bool shift=false; };
inline Key key(uint8_t c){
 if(c>=0x88)return {uint8_t(c-0x88),0,false};
 if(c>=0x80)return {0,uint8_t(1u<<(c-0x80)),false};
 if(c>='a'&&c<='z')return {uint8_t(c-'a'+4),0,false};
 if(c>='A'&&c<='Z')return {uint8_t(c-'A'+4),0,true};
 if(c>='1'&&c<='9')return {uint8_t(c-'1'+30),0,false};
 if(c=='0')return {39,0,false};
 const char* shifted="!@#$%^&*()";
 if(c){const char* p=std::strchr(shifted,c);if(p)return {uint8_t(p-shifted+30),0,true};}
 switch(c){
 case '\r':case '\n':return {40,0,false};case 27:return {41,0,false};case 8:return {42,0,false};case '\t':return {43,0,false};case ' ':return {44,0,false};
 case '-':return {45,0,false};case '_':return {45,0,true};case '=':return {46,0,false};case '+':return {46,0,true};
 case '[':return {47,0,false};case '{':return {47,0,true};case ']':return {48,0,false};case '}':return {48,0,true};
 case '\\':return {49,0,false};case '|':return {49,0,true};case ';':return {51,0,false};case ':':return {51,0,true};
 case '\'':return {52,0,false};case '"':return {52,0,true};case '`':return {53,0,false};case '~':return {53,0,true};
 case ',':return {54,0,false};case '<':return {54,0,true};case '.':return {55,0,false};case '>':return {55,0,true};case '/':return {56,0,false};case '?':return {56,0,true};
 default:return {};}
}
struct KeyboardReport {
 std::array<uint8_t,8> bytes{};std::array<bool,6> shifted{};uint8_t modifiers=0;
 void refresh(){bytes[0]=modifiers;for(bool s:shifted)if(s)bytes[0]|=2;}
 void clear(){bytes={};shifted={};modifiers=0;}
 bool press(uint8_t c){auto k=key(c);if(k.modifier){modifiers|=k.modifier;refresh();return true;}if(!k.usage)return false;
  for(unsigned i=0;i<6;++i)if(bytes[i+2]==k.usage)return true;
  for(unsigned i=0;i<6;++i)if(!bytes[i+2]){bytes[i+2]=k.usage;shifted[i]=k.shift;refresh();return true;}return false;
 }
 void release(uint8_t c){auto k=key(c);modifiers&=uint8_t(~k.modifier);for(unsigned i=0;i<6;++i)if(bytes[i+2]==k.usage){bytes[i+2]=0;shifted[i]=false;}refresh();}
};
struct LinkState {
 bool live=false,linked=false,subscribed=false,secure=false,suspended=false,congested=false;
 void open(){*this={};live=true;}void close(){*this={};}
 void connect(){linked=true;subscribed=secure=suspended=congested=false;}
 void disconnect(){linked=subscribed=secure=suspended=congested=false;}
 bool ready()const{return live&&linked&&subscribed&&secure&&!suspended&&!congested;}
};
}
