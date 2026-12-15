#pragma once
#include <cstdint>
namespace pkble {
enum class HidKind { Keyboard,Mouse };
bool hidBegin(HidKind kind);
void hidEnd(HidKind kind);
bool hidReady(HidKind kind);
void keyPress(uint8_t c);void keyRelease(uint8_t c);void keysClear();
void mouseReport(uint8_t buttons,int8_t x=0,int8_t y=0,int8_t wheel=0,int8_t pan=0);
class Mouse {
 uint8_t buttons_=0;
public:
 bool begin(){buttons_=0;return hidBegin(HidKind::Mouse);}
 void end(){hidEnd(HidKind::Mouse);buttons_=0;}
 bool isConnected()const{return hidReady(HidKind::Mouse);}
 void move(int8_t x,int8_t y,int8_t wheel=0,int8_t pan=0){mouseReport(buttons_,x,y,wheel,pan);}
 void click(uint8_t button){mouseReport(buttons_|button);mouseReport(buttons_);}
};
}
