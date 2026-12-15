#pragma once
#include "recon_ui.h"
#include <cstddef>
namespace PussyRecon {
struct FoxNetwork {
 uint32_t id=0;char name[33]{},identity[24]{};int rssi=0;uint8_t channel=0;
 bool known=false,fresh=false;
};
struct FoxPage {
 bool tracker=false,running=false,hasObservation=false,known=false,fresh=false,expired=false,ble=false;
 int rssi=0;char name[33]{},identity[32]{},state[28]{},trend[24]{},notice[96]{};
 uint32_t ageSeconds=0;unsigned page=0,pages=1;FoxNetwork networks[3]{};
};
// Production LVGL Fox-only screen. Input uses the same app action contract.
class FoxUI {
public:
 void create();void destroy(lv_obj_t*previous);void render(const FoxPage&);
 void move(int delta);void activate();void back();UiEvent take();void restoreSelection(uint32_t id);
 lv_obj_t*screen()const{return scr;}
private:
 lv_obj_t*scr=nullptr,*title=nullptr,*subtitle=nullptr,*status=nullptr,*identity=nullptr,*mascot=nullptr,*signal=nullptr,*dot=nullptr;
 lv_obj_t*buttons[7]{},*labels[7]{},*bars[3][4]{},*arcs[3]{};
 uint32_t ids[3]{},epoch=0,pressedEpoch[7]{};bool allowed[7]{},tracker=false;unsigned focus=4;UiEvent pending{};
 static void event(lv_event_t*);void select(unsigned);void highlight();
};
}
