#pragma once
#include <lvgl.h>
#include <cstdint>
namespace PussyRecon {
enum class UiAction:uint8_t {None,Select,Back,Primary,Previous,Next};
struct UiEvent{UiAction action=UiAction::None;uint32_t id=0;};
struct UiRow{char text[160]{};uint32_t id=0;};
struct UiPage{char title[32]{},status[96]{},primary[16]{};bool paging=true;unsigned historyCount=0;int history[8]{};UiRow rows[3]{};};
class ReconUI {
public:
 void create();void destroy(lv_obj_t* previous);void render(const UiPage& page);
 UiEvent take();void move(int delta);void activate();void back();void restoreSelection(uint32_t id);
 lv_obj_t* screen()const{return scr;}
private:
 lv_obj_t*scr=nullptr,*title=nullptr,*status=nullptr,*buttons[7]{},*labels[7]{},*graph=nullptr;lv_point_t points[8]{};
 bool allowed[7]{true,true,true,true,true,true,true};uint32_t ids[3]{};unsigned focus=3;UiEvent pending{};uint32_t epoch=0,pressedEpoch[7]{};
 static void event(lv_event_t* event);void select(unsigned index);void highlight();
};
}
