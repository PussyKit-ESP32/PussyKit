#pragma once
#include <cstdint>
#include <string>
namespace PussyPot {
inline bool withinReservation(uint64_t used,uint64_t added,uint64_t limit){return used<=limit&&added<=limit-used;}
template<class File>bool checkedAppend(File&file,const std::string&row,uint64_t expected){if(file.size()!=expected)return false;size_t n=file.write(reinterpret_cast<const uint8_t*>(row.data()),row.size());file.flush();return n==row.size()&&!file.getWriteError()&&uint64_t(file.size())==expected+row.size();}
}
