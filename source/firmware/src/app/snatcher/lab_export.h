#pragma once
#include <string>
#include <cstdint>
#include <algorithm>
namespace PussySnatcher {
// Same transactional path for the SD filesystem and fault-injected host fixture.
// Never overwrite a completed export or hide an incomplete .partial file.
template<class FileSystem>
bool verifiedExport(FileSystem& fs,const std::string& final,const std::string& data){
 const std::string temp=final+".partial";
 if(fs.exists(final.c_str())||fs.exists(temp.c_str()))return false;
 auto file=fs.open(temp.c_str(),"w");if(!file)return false;
 bool okay=true;
 for(size_t p=0;p<data.size();p+=512){size_t n=std::min(size_t(512),data.size()-p);if(file.write(reinterpret_cast<const uint8_t*>(data.data()+p),n)!=n){okay=false;break;}}
 file.flush();file.close();if(!okay)return false;
 file=fs.open(temp.c_str(),"r");if(!file)return false;
 if(file.size()!=data.size()){file.close();return false;}
 for(unsigned char c:data)if(file.read()!=c){file.close();return false;}
 file.close();return fs.rename(temp.c_str(),final.c_str());
}
}
