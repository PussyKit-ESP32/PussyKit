#pragma once
namespace PussyRecon {
bool acquireSD(const void* owner);
void releaseSD(const void* owner);
class SDLease {
 const void* owner;bool held;
public:
 explicit SDLease(const void* value):owner(value),held(acquireSD(value)){}
 ~SDLease(){if(held)releaseSD(owner);}
 explicit operator bool()const{return held;}
 SDLease(const SDLease&)=delete;SDLease&operator=(const SDLease&)=delete;
};
}
