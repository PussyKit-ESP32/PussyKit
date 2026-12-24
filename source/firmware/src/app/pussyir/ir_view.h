#pragma once
#include "../../system/pussyir/ir_model.h"
#include <lvgl.h>
namespace PussyIR {
struct Choice{int code=0;std::string title,subtitle;bool enabled=true;};
class View {
 lv_obj_t *previous=nullptr,*screen=nullptr,*body=nullptr,*heading=nullptr,*status=nullptr,*editLabel=nullptr;lv_group_t*group=nullptr;
 struct Item{lv_obj_t*object;int code;bool enabled;};
 std::vector<Item> items;unsigned focus=0;int pending=0,editCode=0;bool keyboard=false,inputAllowed=true;std::string value;
 void clear(const std::string&);void button(const Choice&,Rect,bool primary=false,lv_obj_t*parent=nullptr);void footer(const std::string&,int);void label(const std::string&,Rect);
 static void click(lv_event_t*);void key(unsigned);
public:
 static constexpr int Back=-1,Stop=-2,More=-3;
 View();~View();void list(const std::string&,const std::vector<Choice>&,const std::string&middle="More",bool tiles=false);
 void remote(const std::string&,Category,const std::vector<ButtonRef>&);
 void edit(const std::string&,const std::string&,int);
 void acceptInput(bool allowed){inputAllowed=allowed;if(!allowed)pending=0;}
 void move(int,int);void activate();int take(){int p=pending;pending=0;return p;}
 const std::string&text()const{return value;}void message(const std::string&);bool pressed()const;
 lv_obj_t*root()const{return screen;}unsigned selection()const{return focus;}unsigned count()const{return unsigned(items.size());}
};
}
