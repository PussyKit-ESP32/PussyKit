#pragma once
#include <string>
#include "quotes.h"
#include <vector>
#include <algorithm>
#include <cctype>
namespace PussySnatcher {
inline std::string lower(std::string s){for(char&c:s)c=char(std::tolower((unsigned char)c));return s;}
inline const char* modeName(unsigned m){static const char*n[]={"SASSY PUSSY","ANGRY PUSSY","SNEAKY PUSSY","PUSSY CHAOS"};return n[m%4];}
inline const char* expression(unsigned m){static const char*n[]={"=^.^=","=^>.<^=","=^-.-^=","=^@.@^="};return n[m%4];}
inline const char* quote(unsigned m,unsigned q){return text((m%4)*5+q%5);}
inline std::string encode(const std::string&s){const char*h="0123456789ABCDEF";std::string out;for(unsigned char c:s){if(std::isalnum(c)||c=='-'||c=='_'||c=='.'||c=='~')out+=c;else {out+='%';out+=h[c>>4];out+=h[c&15];}}return out;}
// Attribute boundaries and quoted values matter: never match data-name as name.
inline std::string attr(const std::string&t,const std::string&key){size_t i=t.find_first_of(" \t\r\n");while(i!=std::string::npos&&i<t.size()){while(i<t.size()&&std::isspace((unsigned char)t[i]))++i;size_t b=i;while(i<t.size()&&!std::isspace((unsigned char)t[i])&&t[i]!='='&&t[i]!='>')++i;std::string k=lower(t.substr(b,i-b));while(i<t.size()&&std::isspace((unsigned char)t[i]))++i;std::string v;if(i<t.size()&&t[i]=='='){++i;while(i<t.size()&&std::isspace((unsigned char)t[i]))++i;if(i<t.size()&&(t[i]=='\''||t[i]=='"')){char q=t[i++];b=i;while(i<t.size()&&t[i]!=q)++i;v=t.substr(b,i-b);if(i<t.size())++i;}else{b=i;while(i<t.size()&&!std::isspace((unsigned char)t[i])&&t[i]!='>')++i;v=t.substr(b,i-b);}}if(k==key)return v;if(i==b)++i;}return {};}
inline size_t tagEnd(const std::string&s,size_t p){char quote=0;for(;p<s.size();++p){char c=s[p];if(quote){if(c==quote)quote=0;}else if(c=='\''||c=='"')quote=c;else if(c=='>')return p;}return std::string::npos;}
inline const char* passivePortalReason(){return "Portal content UNKNOWN: passive Wi-Fi cannot inspect forms. Open Wi-Fi alone is not evil.";}
struct Field {std::string name,value;int kind=-1;};
struct Form {
 std::string action,method="get",reason="Unknown: no supported form",classification="Unknown";std::vector<Field>fields;bool supported=false;
 void parse(const std::string&html){*this=Form{};auto s=lower(html);size_t p=s.find("<form");if(p==std::string::npos)return;size_t end=tagEnd(html,p),close=s.find("</form",end);if(end==std::string::npos||close==std::string::npos){reason="Unknown: incomplete form";return;}auto tag=html.substr(p,end-p+1);action=attr(tag,"action");auto m=lower(attr(tag,"method"));if(!m.empty())method=m;auto enctype=lower(attr(tag,"enctype"));supported=(method=="get"||method=="post")&&(enctype.empty()||enctype=="application/x-www-form-urlencoded");
 for(p=end+1;(p=s.find('<',p))<close;++p){bool input=s.compare(p,6,"<input")==0,area=s.compare(p,9,"<textarea")==0;if(!input&&!area)continue;end=tagEnd(html,p);if(end==std::string::npos||end>close){supported=false;break;}tag=html.substr(p,end-p+1);auto name=attr(tag,"name"),type=lower(attr(tag,"type"));if(name.empty()||type=="submit"||type=="button"||type=="reset")continue;if(fields.size()==16||name.size()>80||name.find('&')!=std::string::npos){supported=false;break;}if(lower(tag).find(" disabled")!=std::string::npos)supported=false;if(type=="checkbox"||type=="radio"||type=="file"||type=="number"||type=="date")supported=false;auto n=lower(name);Field f{name,attr(tag,"value"),-1};if(type=="hidden"){}else if(area||n.find("message")!=std::string::npos||n.find("comment")!=std::string::npos)f.kind=3;else if(type=="password"||n.find("pass")!=std::string::npos)f.kind=1;else if(type=="email"||n.find("email")!=std::string::npos||n=="mail")f.kind=2;else if(n.find("user")!=std::string::npos||n.find("login")!=std::string::npos)f.kind=0;else if(type!="hidden")supported=false;if(f.value.size()>128||f.value.find('&')!=std::string::npos)supported=false;fields.push_back(f);p=end;}
 if(s.find("<!--")!=std::string::npos||fields.empty()||s.find("<select")!=std::string::npos||s.find("<script")!=std::string::npos)supported=false;
 classification="Normal";reason="Basic HTML form; not a safety guarantee";for(auto&f:fields)if(f.kind==1){classification="Suspicious";reason="Password requested over unencrypted HTTP";}
 if(!supported){classification="Unknown";reason="Unsupported fields, encoding or form method";}
 }
 std::string body(const std::string values[4])const{std::string s;for(auto&f:fields){if(!s.empty())s+='&';s+=encode(f.name)+"="+encode(f.kind<0?f.value:values[f.kind]);}return s;}
};
// This transport supports only the connected gateway origin. Never downgrade TLS.
inline bool resolve(const std::string&base,const std::string&action,const std::string&host,std::string&path){if(std::any_of(action.begin(),action.end(),[](unsigned char c){return c<=32||c==127;})||action.find_first_of("\r\n# ")!=std::string::npos||action.find('&')!=std::string::npos)return false;if(action.empty()){path=base;return path.size()<=128;}if(action.compare(0,7,"http://")==0){auto p=action.find('/',7);if(action.substr(7,p==std::string::npos?p:p-7)!=host)return false;path=p==std::string::npos?"/":action.substr(p);return path.size()<=128;}if(action.find(":")!=std::string::npos||action.compare(0,2,"//")==0)return false;auto clean=base.substr(0,base.find('?'));path=action[0]=='/'?action:action[0]=='?'?clean+action:clean.substr(0,clean.rfind('/')+1)+action;return path.size()<=128;}
}
