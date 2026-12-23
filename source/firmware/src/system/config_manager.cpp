#include "config_manager.h"
#include <cctype>
namespace PKConfig {
static std::string trim(std::string s){auto a=s.find_first_not_of(" \t\r");if(a==s.npos)return {};return s.substr(a,s.find_last_not_of(" \t\r")-a+1);}
static bool name(const std::string&s){if(s.empty()||s.size()>64)return false;for(unsigned char c:s)if(!std::isalnum(c)&&c!='-'&&c!='_')return false;return true;}
bool Document::load(const std::string&s){if(s.size()>8192||s.find('\0')!=s.npos)return false;std::map<std::string,std::string> next;std::string sec;size_t at=0;
 while(at<s.size()){auto end=s.find('\n',at);if(end==s.npos)end=s.size();auto line=trim(s.substr(at,end-at));at=end+1;if(line.size()>640)return false;if(line.empty()||line[0]=='#'||line[0]==';')continue;
 if(line[0]=='['){if(line.back()!=']')return false;sec=line.substr(1,line.size()-2);if(!name(sec))return false;continue;}
 auto eq=line.find('=');if(eq==line.npos||sec.empty())return false;auto k=trim(line.substr(0,eq)),v=trim(line.substr(eq+1));if(!name(k)||v.size()>512)return false;for(unsigned char c:v)if(c<32||c==127)return false;
 if(!next.emplace(sec+"/"+k,v).second)return false;
 }raw=s;entries.swap(next);return true;
}
std::string Document::value(const std::string&s,const std::string&k)const{auto p=entries.find(s+"/"+k);return p==entries.end()?std::string():p->second;}
bool Document::set(const std::string&s,const std::string&k,const std::string&v){if(!name(s)||!name(k)||v.size()>512||v.find_first_of("\r\n")!=v.npos)return false;
 std::string result,section;bool found=false;size_t at=0;while(at<raw.size()){auto end=raw.find('\n',at);if(end==raw.npos)end=raw.size();auto original=raw.substr(at,end-at),line=trim(original);at=end+1;
 if(!line.empty()&&line[0]=='['&&line.back()==']')section=line.substr(1,line.size()-2);auto eq=line.find('=');
 if(section==s&&eq!=line.npos&&trim(line.substr(0,eq))==k){result+=k+"="+v+"\n";found=true;}else result+=original+"\n";}
 if(!found)result+="\n["+s+"]\n"+k+"="+v+"\n";return load(result);
}
bool Document::defaults(){Document copy=*this;const char* rows[][3]={{"General","webhook-discord",""},{"PussyPot","discord-enabled","false"},{"PussyPot","discord-summary","true"},{"PussyPot","discord-interval","15"},{"PussyPot","minimum-severity","WARNING"},{"PussyPot","event-triggers","92"}};
 for(auto&row:rows)if(!copy.entries.count(std::string(row[0])+"/"+row[1])&&!copy.set(row[0],row[1],row[2]))return false;*this=copy;return true;}
Hook hookStatus(const std::string&s){if(s.empty())return Hook::Missing;const std::string prefix="https://discord.com/api/webhooks/";if(s.rfind(prefix,0)||s.size()>256)return Hook::Invalid;auto tail=s.substr(prefix.size());auto slash=tail.find('/');if(slash==tail.npos||!slash||slash+1>=tail.size())return Hook::Invalid;for(size_t i=0;i<slash;++i)if(!std::isdigit((unsigned char)tail[i]))return Hook::Invalid;for(size_t i=slash+1;i<tail.size();++i)if(!std::isalnum((unsigned char)tail[i])&&tail[i]!='-'&&tail[i]!='_')return Hook::Invalid;return Hook::Valid;}
bool privatePath(const std::string&s){std::string path;size_t at=0;while(at<s.size()){auto end=s.find('/',at);if(end==s.npos)end=s.size();auto part=s.substr(at,end-at);at=end+1;if(part=="."||part.empty())continue;while(!part.empty()&&(part.back()=='.'||part.back()==' '))part.pop_back();if(part.empty())continue;path+='/';for(unsigned char c:part)path+=char(std::tolower(c));}return path=="/config.txt"||path.rfind("/config.",0)==0||path.rfind("/config~",0)==0;}
}
