#include "../../system/input/screenlock_runtime.h"
#include "recon_ui.h"
#include "pk_palette.h"
#include <cstring>
namespace PussyRecon {
void ReconUI::create(){destroy(nullptr);scr=lv_obj_create(nullptr);lv_obj_clear_flag(scr,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_style_bg_color(scr,lv_color_hex(PK_INK),0);
 title=lv_label_create(scr);lv_obj_set_pos(title,8,6);lv_obj_set_width(title,304);lv_obj_set_style_text_color(title,lv_color_hex(PK_CORAL),0);lv_obj_set_style_text_font(title,&lv_font_montserrat_14,0);
 status=lv_label_create(scr);lv_obj_set_pos(status,8,166);lv_obj_set_height(status,26);lv_label_set_long_mode(status,LV_LABEL_LONG_WRAP);lv_obj_set_width(status,304);lv_obj_set_style_text_color(status,lv_color_hex(PK_MUTED),0);lv_obj_set_style_text_font(status,&lv_font_montserrat_12,0);
 for(unsigned i=0;i<7;++i){buttons[i]=lv_btn_create(scr);lv_obj_set_pos(buttons[i],i<3?6:int(i-3)*80+3,i<3?32+i*44:194);lv_obj_set_size(buttons[i],i<3?308:74,i<3?44:42);lv_obj_set_style_radius(buttons[i],5,0);lv_obj_set_style_pad_all(buttons[i],3,0);lv_obj_set_style_border_width(buttons[i],1,0);lv_obj_set_style_border_color(buttons[i],lv_color_hex(PK_MUTED),0);lv_obj_set_style_bg_color(buttons[i],lv_color_hex(PK_PANEL),0);
 labels[i]=lv_label_create(buttons[i]);lv_obj_set_width(labels[i],i<3?296:68);lv_label_set_long_mode(labels[i],LV_LABEL_LONG_WRAP);lv_obj_set_style_text_color(labels[i],lv_color_hex(PK_CREAM),0);lv_obj_set_style_text_font(labels[i],&lv_font_montserrat_12,0);lv_obj_center(labels[i]);lv_obj_add_event_cb(buttons[i],event,LV_EVENT_ALL,this);}
 graph=lv_line_create(buttons[0]);lv_obj_set_style_line_color(graph,lv_color_hex(PK_CORAL),0);lv_obj_set_style_line_width(graph,2,0);lv_obj_set_pos(graph,198,4);lv_obj_add_flag(graph,LV_OBJ_FLAG_HIDDEN);
 lv_label_set_text(labels[3],"Back");lv_label_set_text(labels[5],"Prev");lv_label_set_text(labels[6],"Next");focus=4;pending={};++epoch;highlight();lv_scr_load(scr);}
void ReconUI::destroy(lv_obj_t*previous){if(!scr)return;if(previous&&previous!=scr)lv_scr_load(previous);lv_obj_del(scr);scr=title=status=graph=nullptr;memset(buttons,0,sizeof(buttons));memset(labels,0,sizeof(labels));memset(ids,0,sizeof(ids));pending={};++epoch;}
void ReconUI::render(const UiPage&p){if(!scr)return;bool changed=false;for(unsigned i=0;i<3;++i)changed|=ids[i]!=p.rows[i].id;if(changed)++epoch;lv_label_set_text(title,p.title);lv_label_set_text(status,p.status);lv_label_set_text(labels[4],p.primary);
 allowed[3]=allowed[4]=true;for(unsigned i=5;i<7;++i){allowed[i]=p.paging;lv_label_set_text(labels[i],p.paging?(i==5?"Prev":"Next"):"-");if(p.paging)lv_obj_add_flag(buttons[i],LV_OBJ_FLAG_CLICKABLE);else lv_obj_clear_flag(buttons[i],LV_OBJ_FLAG_CLICKABLE);}
 for(unsigned i=0;i<3;++i){allowed[i]=p.rows[i].id!=0;ids[i]=p.rows[i].id;lv_label_set_text(labels[i],p.rows[i].text);if(ids[i])lv_obj_add_flag(buttons[i],LV_OBJ_FLAG_CLICKABLE);else lv_obj_clear_flag(buttons[i],LV_OBJ_FLAG_CLICKABLE);}
 unsigned count=p.historyCount>8?8:p.historyCount;if(count>1){for(unsigned i=0;i<count;++i){int value=p.history[i]<-100?-100:p.history[i]>-20?-20:p.history[i];points[i]={lv_coord_t(i*100/(count-1)),lv_coord_t(30-(value+100)*30/80)};}lv_line_set_points(graph,points,count);lv_obj_clear_flag(graph,LV_OBJ_FLAG_HIDDEN);lv_obj_set_width(labels[0],185);lv_obj_align(labels[0],LV_ALIGN_LEFT_MID,0,0);}else{lv_obj_add_flag(graph,LV_OBJ_FLAG_HIDDEN);lv_obj_set_width(labels[0],296);lv_obj_center(labels[0]);}if(!allowed[focus])focus=4;highlight();}
void ReconUI::event(lv_event_t*e){auto*self=static_cast<ReconUI*>(lv_event_get_user_data(e));if(!self||!self->scr||PussyKit::screenlock().blocked())return;auto*target=lv_event_get_target(e);for(unsigned i=0;i<7;++i)if(target==self->buttons[i]){auto code=lv_event_get_code(e);if(code==LV_EVENT_PRESSED)self->pressedEpoch[i]=self->epoch;if(code==LV_EVENT_CLICKED&&self->pressedEpoch[i]==self->epoch)self->select(i);return;}}
void ReconUI::select(unsigned i){if(pending.action!=UiAction::None||i>=7||!allowed[i])return;if(i<3){if(!ids[i])return;pending={UiAction::Select,ids[i]};}else pending={i==3?UiAction::Back:i==4?UiAction::Primary:i==5?UiAction::Previous:UiAction::Next,0};focus=i;highlight();}
void ReconUI::highlight(){for(unsigned i=0;i<7;++i)if(buttons[i])lv_obj_set_style_border_color(buttons[i],lv_color_hex(i==focus?PK_CORAL:PK_PANEL),0);}
void ReconUI::move(int delta){int next=int(focus);for(unsigned n=0;n<7;++n){next=(next+delta+7)%7;if(allowed[next]){focus=unsigned(next);break;}}highlight();}
void ReconUI::activate(){select(focus);}void ReconUI::back(){select(3);}UiEvent ReconUI::take(){auto value=pending;pending={};return !PussyKit::screenlock().actionsAllowed()?UiEvent{}:value;}
}

namespace PussyRecon {void ReconUI::restoreSelection(uint32_t id){for(unsigned i=0;i<3;++i)if(ids[i]==id&&allowed[i]){focus=i;highlight();return;}}}
