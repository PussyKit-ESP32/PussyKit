#pragma once
#include <lvgl.h>
#include "../../system/pulse/pulse_model.h"
namespace PussyPulse {
class Screen {
public:
 void create();void destroy();void update(const Engine*,uint32_t now);void move(int delta);void activate();void back();
 lv_obj_t*root=nullptr;
 unsigned category=0,metricIndex=0,focus=0,footerFocus=0;bool detail=false,menu=false,statusView=false;
private:
 struct Binding {Screen*self;int action;};Binding bindings[12]{};unsigned bindingCount=0;
 lv_obj_t*meters[4]{};
 lv_obj_t*previous=nullptr,*statusLabel=nullptr,*valueLabels[7]{},*caption=nullptr,*chart=nullptr,*detailValue=nullptr,*source=nullptr;
 lv_chart_series_t*series=nullptr,*second=nullptr;uint32_t drawnAt=0;bool dirty=true;int pending=0;
 void build();void fill(const Engine*,uint32_t);void button(const char*,int,int,int,int,int);void event(int);static void clicked(lv_event_t*);
};
}
