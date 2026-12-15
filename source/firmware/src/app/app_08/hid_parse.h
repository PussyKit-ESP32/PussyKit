#pragma once
// PussyKit input validation. Independent implementation using C++17 integer parsing.
#include <charconv>
#include <cstdint>
#include <cstring>
#include <limits>
namespace pk_hid {
inline const char* whitespace(const char* s) { while (*s==' ' || *s=='\t') ++s; return s; }
inline unsigned commandSize(const char* s) { return unsigned(std::strcspn(s," \t\r\n")); }
inline const char* argument(const char* s) { s+=commandSize(s); return (*s==' ' || *s=='\t') ? s+1 : s; }
inline bool unsignedValue(const char* s,uint32_t& result) {
 s=whitespace(s); if(*s<'0'||*s>'9') return false;
 uint32_t n=0; auto parsed=std::from_chars(s,s+std::strlen(s),n);
 if(parsed.ec!=std::errc{} || *whitespace(parsed.ptr) || n>uint32_t(INT32_MAX)) return false;
 result=n; return true;
}
inline bool signedToken(const char*& s,int32_t& result) {
 const char* start=whitespace(s); int32_t n=0;
 auto parsed=std::from_chars(start,start+std::strlen(start),n);
 if(parsed.ec!=std::errc{} || (parsed.ptr==start) || (*parsed.ptr && *parsed.ptr!=' ' && *parsed.ptr!='\t')) return false;
 s=parsed.ptr; result=n; return true;
}
inline bool signedValue(const char* s,int32_t& result) {
 int32_t n; if(!signedToken(s,n)||*whitespace(s)) return false; result=n; return true;
}
inline bool movement(const char* s,int32_t& x,int32_t& y) {
 int32_t a,b; if(!signedToken(s,a)||!signedValue(s,b)||a< -127||a>127||b< -127||b>127) return false;
 x=a; y=b; return true;
}
inline bool reached(uint32_t now,uint32_t at) { return int32_t(now-at)>=0; }
inline uint32_t delayTotal(uint32_t a,uint32_t b) {
 return a>uint32_t(INT32_MAX) || b>uint32_t(INT32_MAX)-a ? uint32_t(INT32_MAX) : a+b;
}
}
