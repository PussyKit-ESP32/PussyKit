#include "pulse_service.h"
#include <new>
#include <atomic>
#include <esp_system.h>
namespace PussyPulse {
namespace {Engine* current=nullptr;uint64_t boot=0;bool connected=false;std::atomic<bool> opened{false};}
Engine*engine(){return current;}
bool appOpen(){return opened.load(std::memory_order_relaxed);}
bool open(uint32_t now){if(!current)current=new(std::nothrow) Engine;if(!current)return false;current->open(now);current->link(connected,now);opened.store(true,std::memory_order_relaxed);return true;}
void close(){opened.store(false,std::memory_order_relaxed);if(current){current->close();delete current;current=nullptr;}}
void link(bool on,uint32_t now){connected=on;if(current)current->link(on,now);}
void tick(uint32_t now){if(current)current->tick(now);}
bool receive(const char*line,size_t size,uint32_t now,char*out,size_t cap){Frame f;if(!parseLine(line,size,f)){if(current)++current->errors;return false;}if(!boot)boot=(uint64_t(esp_random())<<32)|esp_random();if(!current){if(f.session||f.seq||f.size!=11||f.payload[0]!=1||get16(f.payload+9)!=1)return false;uint8_t p[20]{2};std::memcpy(p+1,f.payload+1,8);put64(p+9,boot);put16(p+17,1);return makeLine(0,0,p,sizeof(p),out,cap)!=0;}return current->handle(f,now,(uint64_t(esp_random())<<32)|esp_random(),boot,out,cap);}
}
