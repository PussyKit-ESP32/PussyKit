#include "fox_ui.h"
#include "pk_style.h"
#include "../../system/input/screenlock_runtime.h"
#include <cstdio>
#include <cstring>
namespace PussyRecon {
namespace {
unsigned levels(int rssi){return rssi>=-55?4:rssi>=-70?3:rssi>=-85?2:1;}
void hidden(lv_obj_t*o,bool hide){if(hide)lv_obj_add_flag(o,LV_OBJ_FLAG_HIDDEN);else lv_obj_clear_flag(o,LV_OBJ_FLAG_HIDDEN);}
}
void FoxUI::create(){destroy(nullptr);scr=lv_obj_create(nullptr);pk_surface(scr,0,0,320,240,PK_INK,0);
 title=pk_text(scr,"PussyFox",8,6,304,&lv_font_montserrat_18,PK_CORAL);
 subtitle=pk_text(scr,"Choose a Wi-Fi network",8,29,304,&lv_font_montserrat_14,PK_CREAM);
 identity=pk_text(scr,"",8,48,304,&lv_font_montserrat_12,PK_MUTED);
 status=pk_text(scr,"Waiting",8,170,304,&lv_font_montserrat_12,PK_MUTED);
 for(unsigned i=0;i<7;++i){buttons[i]=lv_btn_create(scr);pk_surface(buttons[i],i<3?6:3+int(i-3)*80,i<3?31+int(i)*46:188,i<3?308:74,44,PK_PANEL,6);lv_obj_set_style_border_width(buttons[i],1,0);lv_obj_set_style_border_color(buttons[i],lv_color_hex(PK_MUTED),0);lv_obj_set_style_pad_all(buttons[i],3,0);
  labels[i]=pk_text(buttons[i],"",i<3?4:0,i<3?0:10,i<3?246:68,i<3?&lv_font_montserrat_12:&lv_font_montserrat_14,PK_CREAM);lv_label_set_long_mode(labels[i],LV_LABEL_LONG_DOT);if(i<3)lv_obj_set_height(labels[i],38);
  lv_obj_add_event_cb(buttons[i],event,LV_EVENT_ALL,this);
  if(i<3)for(unsigned b=0;b<4;++b){bars[i][b]=lv_obj_create(buttons[i]);pk_surface(bars[i][b],264+int(b)*8,28-int(b)*5,5,7+int(b)*5,PK_MUTED,1);lv_obj_clear_flag(bars[i][b],LV_OBJ_FLAG_CLICKABLE);}
 }
 mascot=lv_img_create(scr);lv_img_set_src(mascot,&pk_mascot_home);lv_img_set_zoom(mascot,320);lv_obj_set_pos(mascot,12,68);
 for(unsigned i=0;i<3;++i){unsigned radius=28+i*20;arcs[i]=lv_arc_create(scr);lv_obj_remove_style_all(arcs[i]);lv_obj_set_size(arcs[i],radius*2,radius*2);lv_obj_set_pos(arcs[i],234-int(radius),138-int(radius));lv_arc_set_bg_angles(arcs[i],225,315);lv_arc_set_angles(arcs[i],225,315);lv_obj_set_style_arc_width(arcs[i],9,LV_PART_MAIN);lv_obj_set_style_arc_width(arcs[i],9,LV_PART_INDICATOR);lv_obj_set_style_arc_rounded(arcs[i],true,LV_PART_MAIN);lv_obj_set_style_arc_rounded(arcs[i],true,LV_PART_INDICATOR);lv_obj_clear_flag(arcs[i],LV_OBJ_FLAG_CLICKABLE);}
 dot=lv_obj_create(scr);pk_surface(dot,228,132,12,12,PK_MUTED,LV_RADIUS_CIRCLE);
 signal=pk_text(scr,"Unknown",150,146,164,&lv_font_montserrat_20,PK_CREAM);
 focus=4;tracker=false;pending={};++epoch;lv_scr_load(scr);
}
void FoxUI::destroy(lv_obj_t*previous){if(!scr)return;if(previous&&previous!=scr&&lv_obj_is_valid(previous))lv_scr_load(previous);lv_obj_del(scr);scr=title=subtitle=status=identity=mascot=signal=dot=nullptr;std::memset(buttons,0,sizeof(buttons));std::memset(labels,0,sizeof(labels));std::memset(ids,0,sizeof(ids));pending={};++epoch;}
void FoxUI::render(const FoxPage&p){if(!scr)return;uint32_t focusedId=focus<3?ids[focus]:0;bool changed=tracker!=p.tracker;for(unsigned i=0;i<3;++i)changed|=ids[i]!=p.networks[i].id;if(changed){++epoch;if(focusedId&&!p.tracker){focus=4;for(unsigned i=0;i<3;++i)if(p.networks[i].id==focusedId)focus=i;}}tracker=p.tracker;
 lv_label_set_text(title,p.tracker?"PussyFox Tracker":"PussyFox / Wi-Fi");hidden(subtitle,!p.tracker);hidden(identity,!p.tracker);hidden(mascot,!p.tracker);hidden(signal,!p.tracker);hidden(dot,!p.tracker);for(auto*a:arcs)hidden(a,!p.tracker);
 for(unsigned i=0;i<3;++i){ids[i]=p.networks[i].id;allowed[i]=!p.tracker&&ids[i]!=0;hidden(buttons[i],p.tracker);char text[144];if(ids[i]){const auto&n=p.networks[i];char measurement[24];if(n.known)std::snprintf(measurement,sizeof(measurement),"%s%d dBm",n.fresh?"":"Last ",n.rssi);else std::snprintf(measurement,sizeof(measurement),"RSSI Unknown");std::snprintf(text,sizeof(text),"%s\n%s CH%u %s",n.name[0]?n.name:"Hidden / unnamed",n.identity,n.channel,measurement);}else std::snprintf(text,sizeof(text),i?"":"No Wi-Fi networks yet. Tap Scan.");lv_label_set_text(labels[i],text);if(allowed[i])lv_obj_add_flag(buttons[i],LV_OBJ_FLAG_CLICKABLE);else lv_obj_clear_flag(buttons[i],LV_OBJ_FLAG_CLICKABLE);for(unsigned b=0;b<4;++b){bool filled=p.networks[i].known&&p.networks[i].fresh&&b<levels(p.networks[i].rssi);lv_obj_set_style_bg_color(bars[i][b],lv_color_hex(filled?PK_CORAL:PK_MUTED),0);lv_obj_set_style_bg_opa(bars[i][b],filled?LV_OPA_COVER:LV_OPA_30,0);}}
 allowed[3]=allowed[4]=true;allowed[5]=!p.tracker&&p.page>0;allowed[6]=!p.tracker&&p.page+1<p.pages;
 for(unsigned i=3;i<7;++i){hidden(buttons[i],p.tracker&&i>=5);if(p.tracker){lv_obj_set_pos(buttons[i],i==3?8:164,188);lv_obj_set_size(buttons[i],148,44);lv_obj_set_width(labels[i],140);}else{lv_obj_set_pos(buttons[i],3+int(i-3)*80,188);lv_obj_set_size(buttons[i],74,44);lv_obj_set_width(labels[i],68);}if(allowed[i])lv_obj_add_flag(buttons[i],LV_OBJ_FLAG_CLICKABLE);else lv_obj_clear_flag(buttons[i],LV_OBJ_FLAG_CLICKABLE);}
 lv_label_set_text(labels[3],p.tracker?"Networks":"Back");lv_label_set_text(labels[4],p.running?"Pause":p.hasObservation?"Resume":"Scan");lv_label_set_text(labels[5],"Prev");lv_label_set_text(labels[6],"Next");
 char text[160];if(p.tracker){lv_label_set_text(subtitle,p.name[0]?p.name:"Hidden / unnamed");std::snprintf(text,sizeof(text),"%s | %s",p.ble?"BLE":"Wi-Fi",p.identity);lv_label_set_text(identity,text);if(p.expired)std::snprintf(text,sizeof(text),"Target expired");else if(p.known)std::snprintf(text,sizeof(text),"%s%d dBm",p.fresh?"":"Last ",p.rssi);else std::snprintf(text,sizeof(text),"Unknown");lv_label_set_text(signal,text);
  unsigned count=p.fresh&&p.known&&!p.expired?levels(p.rssi):0;for(unsigned i=0;i<3;++i){uint32_t color=i+1<count?PK_CORAL:PK_MUTED;lv_obj_set_style_arc_color(arcs[i],lv_color_hex(color),LV_PART_MAIN);lv_obj_set_style_arc_color(arcs[i],lv_color_hex(color),LV_PART_INDICATOR);lv_obj_set_style_opa(arcs[i],i+1<count?LV_OPA_COVER:LV_OPA_30,0);}lv_obj_set_style_bg_color(dot,lv_color_hex(count?PK_CORAL:PK_MUTED),0);lv_obj_set_style_bg_opa(dot,count?LV_OPA_COVER:LV_OPA_30,0);
  if(p.notice[0])std::snprintf(text,sizeof(text),"%s",p.notice);else if(!p.hasObservation)std::snprintf(text,sizeof(text),"%s | No signal heard yet",p.state);else std::snprintf(text,sizeof(text),"%s | %s | %lus ago",p.state,p.trend[0]?p.trend:"Trend unknown",(unsigned long)p.ageSeconds);lv_label_set_text(status,text);
 }else{std::snprintf(text,sizeof(text),"%s | %u/%u | RSSI is not distance",p.running?"Scanning":"Paused",p.page+1,p.pages?p.pages:1);if(p.notice[0])std::snprintf(text,sizeof(text),"%s",p.notice);lv_label_set_text(status,text);}
 if(!allowed[focus])focus=4;highlight();
}
void FoxUI::event(lv_event_t*e){auto*self=static_cast<FoxUI*>(lv_event_get_user_data(e));if(!self||!self->scr||PussyKit::screenlock().blocked())return;auto*target=lv_event_get_target(e);for(unsigned i=0;i<7;++i)if(target==self->buttons[i]){auto code=lv_event_get_code(e);if(code==LV_EVENT_PRESSED)self->pressedEpoch[i]=self->epoch;if(code==LV_EVENT_CLICKED&&self->pressedEpoch[i]==self->epoch)self->select(i);return;}}
void FoxUI::select(unsigned i){if(pending.action!=UiAction::None||i>=7||!allowed[i])return;pending=i<3?UiEvent{UiAction::Select,ids[i]}:UiEvent{i==3?UiAction::Back:i==4?UiAction::Primary:i==5?UiAction::Previous:UiAction::Next,0};focus=i;highlight();}
void FoxUI::highlight(){for(unsigned i=0;i<7;++i)if(buttons[i]){lv_obj_set_style_border_color(buttons[i],lv_color_hex(i==focus?PK_CORAL:PK_MUTED),0);lv_obj_set_style_border_width(buttons[i],i==focus?2:1,0);}}
void FoxUI::move(int delta){int next=int(focus);for(unsigned n=0;n<7;++n){next=(next+delta+7)%7;if(allowed[next]){focus=unsigned(next);break;}}highlight();}
void FoxUI::activate(){select(focus);}void FoxUI::back(){select(3);}UiEvent FoxUI::take(){auto value=pending;pending={};return PussyKit::screenlock().actionsAllowed()?value:UiEvent{};}
void FoxUI::restoreSelection(uint32_t id){for(unsigned i=0;i<3;++i)if(ids[i]==id&&allowed[i]){focus=i;highlight();return;}}
}
