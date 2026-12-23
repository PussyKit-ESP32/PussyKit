#pragma once
#include <string>
#include <map>
namespace PKConfig {
enum class DeviceStatus {Ready,NoSD,Busy,Missing,Invalid,IOError};
DeviceStatus deviceStatus();
enum class Hook {Missing,Valid,Invalid};
class Document {
 std::string raw;std::map<std::string,std::string> entries;
 public:bool load(const std::string&);bool defaults();bool set(const std::string&,const std::string&,const std::string&);
 std::string value(const std::string&,const std::string&)const;const std::string&text()const{return raw;}
};
Hook hookStatus(const std::string&);bool privatePath(const std::string&);
// Device adapter uses existing SD ownership; never substitutes legacy system backup.
bool loadDevice(Document&);bool saveDevice(const Document&);bool ensureDevice(Document&);
}
