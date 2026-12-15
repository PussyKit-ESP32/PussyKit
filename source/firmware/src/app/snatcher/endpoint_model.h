#pragma once
#include <string>
#include <cstdint>
namespace PussySnatcher {
// Bounded explicit endpoint. Implementation assigned to existing AI-Team Builder.
struct LabUrl {
 std::string scheme,host,path;
 uint16_t port=0;
 bool parse(const std::string& value){
  const auto fail=[this](){scheme.clear();host.clear();path.clear();port=0;return false;};
  if(value.empty()||value.size()>1024)return fail();
  for(unsigned char c:value)if(c<=32||c==127||c=='\\')return fail();
  const auto separator=value.find("://");
  if(separator==std::string::npos)return fail();
  std::string nextScheme=value.substr(0,separator);
  for(char& c:nextScheme)if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');
  if(nextScheme!="http"&&nextScheme!="https")return fail();
  const auto start=separator+3;
  const auto end=value.find_first_of("/?#",start);
  const std::string authority=value.substr(start,end==std::string::npos?std::string::npos:end-start);
  if(authority.empty()||authority.find_first_of("@%[]")!=std::string::npos)return fail();
  const auto colon=authority.find(':');
  std::string nextHost=authority.substr(0,colon);
  if(nextHost.empty()||nextHost.size()>253)return fail();
  for(char& c:nextHost)if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');
  std::size_t labelStart=0;
  for(std::size_t i=0;i<=nextHost.size();++i){
   if(i==nextHost.size()||nextHost[i]=='.'){
    const auto length=i-labelStart;
    if(length==0||length>63||nextHost[labelStart]=='-'||nextHost[i-1]=='-')return fail();
    labelStart=i+1;
    if(i+1==nextHost.size()&&nextHost[i]=='.')break;
   }else{
    const char c=nextHost[i];
    if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'))return fail();
   }
  }
  unsigned nextPort=nextScheme=="https"?443:80;
  if(colon!=std::string::npos){
   if(colon+1==authority.size())return fail();
   nextPort=0;
   for(std::size_t i=colon+1;i<authority.size();++i){
    const char c=authority[i];
    if(c<'0'||c>'9')return fail();
    nextPort=nextPort*10+static_cast<unsigned>(c-'0');
    if(nextPort>65535)return fail();
   }
   if(nextPort==0)return fail();
  }
  std::string nextPath="/";
  if(end!=std::string::npos&&value[end]!='#'){
   const auto fragment=value.find('#',end);
   nextPath=value.substr(end,fragment==std::string::npos?std::string::npos:fragment-end);
   if(nextPath[0]=='?')nextPath.insert(0,"/");
  }
  scheme=nextScheme;host=nextHost;path=nextPath;port=static_cast<uint16_t>(nextPort);
  return true;
 }
 std::string origin()const{
  if((scheme!="http"&&scheme!="https")||host.empty()||port==0)return {};
  return scheme+"://"+host+":"+std::to_string(port);
 }
 std::string str()const{
  const std::string base=origin();
  return base.empty()?std::string{}:base+path;
 }
 bool sameOrigin(const LabUrl& other)const{
  return !origin().empty()&&!other.origin().empty()&&scheme==other.scheme&&host==other.host&&port==other.port;
 }
 bool resolve(const std::string& reference,LabUrl& result)const{
  const auto fail=[&result](){result=LabUrl{};return false;};
  if(reference.size()>1024)return fail();
  for(unsigned char c:reference)if(c<=32||c==127||c=='\\')return fail();
  const std::string ref=reference.substr(0,reference.find('#'));
  const auto colon=ref.find(':');
  const auto delimiter=ref.find_first_of("/?");
  std::string target;
  if(colon!=std::string::npos&&(delimiter==std::string::npos||colon<delimiter)){
   target=ref;
  }else{
   LabUrl base;
   if(!base.parse(str()))return fail();
   if(ref.compare(0,2,"//")==0){
    target=base.scheme+":"+ref;
   }else if(ref.empty()){
    target=base.str();
   }else if(ref[0]=='/'){
    target=base.origin()+ref;
   }else{
    const std::string basePath=base.path.substr(0,base.path.find('?'));
    if(ref[0]=='?')target=base.origin()+basePath+ref;
    else target=base.origin()+basePath.substr(0,basePath.rfind('/')+1)+ref;
   }
  }
  LabUrl resolved;
  if(!resolved.parse(target))return fail();
  const auto queryStart=resolved.path.find('?');
  const std::string query=queryStart==std::string::npos?std::string{}:resolved.path.substr(queryStart);
  std::string input=resolved.path.substr(0,queryStart),output;
  const auto popSegment=[&output](){
   const auto slash=output.rfind('/');
   if(slash==std::string::npos)output.clear();
   else output.erase(slash);
  };
  while(!input.empty()){
   if(input.compare(0,3,"../")==0)input.erase(0,3);
   else if(input.compare(0,2,"./")==0)input.erase(0,2);
   else if(input.compare(0,3,"/./")==0)input.erase(0,2);
   else if(input=="/.")input="/";
   else if(input.compare(0,4,"/../")==0){input.erase(0,3);popSegment();}
   else if(input=="/.."){input="/";popSegment();}
   else if(input=="."||input=="..")input.clear();
   else{
    const auto slash=input.find('/',input[0]=='/'?1:0);
    if(slash==std::string::npos){output+=input;input.clear();}
    else{output+=input.substr(0,slash);input.erase(0,slash);}
   }
  }
  resolved.path=(output.empty()?std::string{"/"}:output)+query;
  if(resolved.str().size()>1024)return fail();
  result=resolved;
  return true;
 }
};
}
