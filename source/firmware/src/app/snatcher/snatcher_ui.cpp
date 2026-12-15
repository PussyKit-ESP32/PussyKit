#include "snatcher_ui.h"
#include "../../ui/pussykit/pk_style.h"
#include "../../system/input/screenlock_runtime.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
namespace PussySnatcher {
namespace {void setText(lv_obj_t* o,const char* s){if(strcmp(lv_label_get_text(o),s))lv_label_set_text(o,s);}
const char* keys="abcdefghijklmnopqrstuvwxyz0123456789.:/?=&_-ABCDEFGHIJKLMNOPQRSTUVWXYZ+%";}
void SnatcherUI::create(){
 root=lv_obj_create(nullptr);pk_surface(root,0,0,320,240,PK_INK,0);
 pk_text(root,"PUSSYSNATCHER",8,6,192,&lv_font_montserrat_12,PK_CORAL);
 state=pk_text(root,"SCANNING",200,6,112,&lv_font_montserrat_12,PK_CREAM);
 auto button=[&](const char* title,int x,int y,int w,lv_obj_t** label){auto*b=lv_btn_create(root);pk_surface(b,x,y,w,28,PK_PANEL,5);auto*l=pk_text(b,title,0,7,w,&lv_font_montserrat_12,PK_CREAM);lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);if(label)*label=l;lv_obj_add_event_cb(b,event,LV_EVENT_CLICKED,this);return b;};
 repeat=button("START SPAM",8,24,148,nullptr);saved=button("10 REQ",162,24,70,&countLabel);setup=button("1s",238,24,74,&rateLabel);
 listPanel=lv_obj_create(root);lv_obj_add_event_cb(listPanel,event,LV_EVENT_GESTURE,this);pk_surface(listPanel,8,56,304,122,PK_PANEL,5);
 for(unsigned i=0;i<PageRows;++i){rows[i]=lv_btn_create(listPanel);pk_surface(rows[i],3,3+int(i)*36,296,33,PK_INK,4);labels[i]=pk_text(rows[i],"",4,8,288,&lv_font_montserrat_12,PK_CREAM);lv_obj_add_event_cb(rows[i],event,LV_EVENT_ALL,this);}
 page=pk_text(root,"",8,182,304,&lv_font_montserrat_12,PK_MUTED);lv_obj_add_flag(page,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_event_cb(page,event,LV_EVENT_CLICKED,this);
 summary=pk_text(root,"",8,182,304,&lv_font_montserrat_12,PK_MUTED);
 detailPanel=lv_obj_create(root);pk_surface(detailPanel,8,56,304,122,PK_PANEL,5);lv_obj_add_flag(detailPanel,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_scroll_dir(detailPanel,LV_DIR_VER);
 detail=pk_text(detailPanel,"",5,4,292,&lv_font_montserrat_12,PK_CREAM);lv_label_set_long_mode(detail,LV_LABEL_LONG_WRAP);
 inspect=button("INSPECT",8,204,96,&inspectLabel);single=button("TARGETS",112,204,96,&singleLabel);stop=button("STOP SPAM",216,204,96,nullptr);lv_obj_set_style_bg_color(stop,lv_color_hex(PK_CORAL),0);lv_obj_add_event_cb(inspect,event,LV_EVENT_LONG_PRESSED,this);lv_obj_add_event_cb(saved,event,LV_EVENT_LONG_PRESSED,this);
 lv_scr_load(root);
}
void SnatcherUI::showError(const char* message){
 if(!root)return;
 details=true;
 // pk_text defaults to DOT, which may write into its text while layout settles.
 // This allocation-free error path uses immutable literals, so clipping is required.
 lv_label_set_long_mode(state,LV_LABEL_LONG_CLIP);
 lv_label_set_text_static(state,"ERROR");
 lv_label_set_text_static(detail,message);
 lv_obj_add_flag(listPanel,LV_OBJ_FLAG_HIDDEN);
 lv_obj_clear_flag(detailPanel,LV_OBJ_FLAG_HIDDEN);
}
void SnatcherUI::render(const Screen& s,const Target* list,unsigned count,uint32_t now){
 if(!root)return;setText(state,s.error?"ERROR":s.live?s.actionState:s.inspecting?"INSPECTING":s.confirmAction?"READY":s.scanning?"SCANNING":s.actionState);
 unsigned ids[256],n=0;for(unsigned i=0;i<count&&n<256;++i)if(list[i].open)ids[n++]=i;
 if(n){unsigned pos=0;while(pos+1<n&&ids[pos]!=selected)++pos;
 if(selected>=count||!list[selected].open)pos=0;
 if(pageDelta)pos=(pos+PageRows)%n;
 if(selectionDelta)pos=unsigned((int(pos)+selectionDelta+int(n))%int(n));selected=ids[pos];offset=pos/PageRows*PageRows;
 }else{selected=offset=0;}
 pageDelta=selectionDelta=0;
 for(unsigned i=0;i<PageRows;++i){if(offset+i>=n){lv_obj_add_flag(rows[i],LV_OBJ_FLAG_HIDDEN);rowIds[i]=0;continue;}auto id=ids[offset+i];rowIds[i]=id+1;lv_obj_clear_flag(rows[i],LV_OBJ_FLAG_HIDDEN);char line[100];snprintf(line,sizeof(line),"%s | %d dBm",list[id].name[0]?list[id].name:"<hidden open AP>",list[id].rssi);setText(labels[i],line);lv_obj_set_style_border_width(rows[i],id==selected?1:0,0);lv_obj_set_style_border_color(rows[i],lv_color_hex(PK_CORAL),0);}
 if(s.live||s.repeatPreview||s.confirmInspect||s.confirmAction)details=true;
 char counters[120];snprintf(counters,sizeof(counters),"TARGETS %llu | SPAMMED %llu",(unsigned long long)s.targets,(unsigned long long)s.attempts);setText(summary,counters);lv_obj_add_flag(page,LV_OBJ_FLAG_HIDDEN);
 setText(inspectLabel,s.confirmInspect?"CONFIRM":"INSPECT");setText(singleLabel,"TARGETS");char setting[24];snprintf(setting,sizeof(setting),"%u REQ",s.count);setText(countLabel,setting);snprintf(setting,sizeof(setting),"%us",s.interval/1000);setText(rateLabel,setting);
 if(details){setText(detail,s.inspection);lv_obj_add_flag(listPanel,LV_OBJ_FLAG_HIDDEN);lv_obj_clear_flag(detailPanel,LV_OBJ_FLAG_HIDDEN);}else{lv_obj_clear_flag(listPanel,LV_OBJ_FLAG_HIDDEN);lv_obj_add_flag(detailPanel,LV_OBJ_FLAG_HIDDEN);}
 lv_obj_t* buttons[]={inspect,single,repeat,setup,saved};for(int i=0;i<5;++i){lv_obj_set_style_border_width(buttons[i],details&&focus==i?2:0,0);lv_obj_set_style_border_color(buttons[i],lv_color_hex(PK_CORAL),0);}
 (void)now;
}
void SnatcherUI::focusMove(int delta){focus=(focus+delta+6)%6;if(focus==5){details=false;focus=0;}}
void SnatcherUI::focusActivate(){switch(focus){case 0:action=LabUIAction::Inspect;break;case 1:action=LabUIAction::Targets;break;case 2:action=LabUIAction::Repeat;break;case 3:action=LabUIAction::Rate;break;case 4:action=LabUIAction::Count;break;}}
void SnatcherUI::event(lv_event_t* e){auto& u=*static_cast<SnatcherUI*>(lv_event_get_user_data(e));if(!PussyKit::screenlock().actionsAllowed())return;auto*t=lv_event_get_current_target(e);auto code=lv_event_get_code(e);
 if(code==LV_EVENT_LONG_PRESSED){u.action=t==u.inspect?LabUIAction::Configure:LabUIAction::Saved;return;}
 if(code==LV_EVENT_GESTURE){u.pageDelta=1;return;}
 if(t==u.keyboard){if(code==LV_EVENT_READY){u.editValue=lv_textarea_get_text(u.input);u.action=LabUIAction::SaveEndpoint;u.editCancel();}else if(code==LV_EVENT_CANCEL)u.editCancel();return;}
 for(unsigned i=0;i<PageRows;++i)if(t==u.rows[i]){if(code==LV_EVENT_PRESSED)u.pressed=u.rowIds[i];if(code==LV_EVENT_CLICKED&&u.pressed&&u.pressed==u.rowIds[i]){u.selected=u.pressed-1;u.details=true;u.action=LabUIAction::Back;u.pressed=0;}return;}
 if(code!=LV_EVENT_CLICKED)return;
 auto* indev=lv_indev_get_act();if(indev&&indev->proc.long_pr_sent&&(t==u.inspect||t==u.saved))return;
 if(t==u.stop)u.requested=true;else if(t==u.inspect)u.action=LabUIAction::Inspect;else if(t==u.single)u.action=LabUIAction::Targets;else if(t==u.repeat)u.action=LabUIAction::Repeat;else if(t==u.setup)u.action=LabUIAction::Rate;else if(t==u.saved)u.action=LabUIAction::Count;else if(t==u.page)u.pageDelta=1;
}
void SnatcherUI::edit(const char* value){editCancel();editor=lv_obj_create(root);pk_surface(editor,0,0,320,240,PK_INK,0);pk_text(editor,"SAVE = confirm own lab endpoint",4,2,312,&lv_font_montserrat_12,PK_CORAL);input=lv_textarea_create(editor);lv_obj_set_pos(input,4,20);lv_obj_set_size(input,312,38);lv_textarea_set_one_line(input,true);lv_textarea_set_max_length(input,255);lv_textarea_set_text(input,value);keyboard=lv_keyboard_create(editor);lv_obj_set_pos(keyboard,0,85);lv_obj_set_size(keyboard,320,155);lv_keyboard_set_textarea(keyboard,input);lv_obj_add_event_cb(keyboard,event,LV_EVENT_ALL,this);editHint=pk_text(editor,"Up/Down char | A append | B cancel",4,61,312,&lv_font_montserrat_12,PK_CREAM);editIndex=0;}
void SnatcherUI::editMove(int delta){editIndex=(editIndex+delta+int(strlen(keys))+2)%(int(strlen(keys))+2);char hint[100];if(editIndex==int(strlen(keys)))snprintf(hint,sizeof(hint),"A: SAVE and confirm lab link");else if(editIndex==int(strlen(keys))+1)snprintf(hint,sizeof(hint),"A: DELETE last character");else snprintf(hint,sizeof(hint),"A: append '%c' | Up/Down select",keys[editIndex]);setText(editHint,hint);}
void SnatcherUI::editActivate(){if(!editor)return;if(editIndex==int(strlen(keys))){editValue=lv_textarea_get_text(input);action=LabUIAction::SaveEndpoint;editCancel();}else if(editIndex==int(strlen(keys))+1)lv_textarea_del_char(input);else{char c[2]={keys[editIndex],0};lv_textarea_add_text(input,c);}}
void SnatcherUI::editCancel(){if(editor)lv_obj_del(editor);editor=input=keyboard=editHint=nullptr;}
bool SnatcherUI::takeStop(){bool v=requested;requested=false;return v&&PussyKit::screenlock().actionsAllowed();}
bool SnatcherUI::takeRepeat(){return false;}bool SnatcherUI::takeInspect(){return false;}
void SnatcherUI::destroy(lv_obj_t* previous){editCancel();if(!root)return;if(previous)lv_scr_load(previous);lv_obj_del(root);root=nullptr;details=false;action=LabUIAction::None;requested=false;selected=offset=0;}
}
