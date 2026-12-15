#include "dev_ui.h"
#include "pk_style.h"
#include <string.h>
static void text_if_changed(lv_obj_t*obj,const char*value){if(strcmp(lv_label_get_text(obj),value))lv_label_set_text(obj,value);}
static lv_obj_t *root,*state,*text,*button,*label,*browserLabel;
static bool pending,pairPending,browserPending;
static void browser_activate(lv_event_t*e){(void)e;browserPending=true;}
static void pair_activate(lv_event_t*e){(void)e;pairPending=true;}
static void activate(lv_event_t*e){(void)e;pending=true;}
lv_obj_t*pk_dev_ui_create(){if(root)return root;root=lv_obj_create(NULL);pk_surface(root,0,0,320,240,PK_INK,0);pk_mark(root);
pk_text(root,"USB Dev",44,11,220,&lv_font_montserrat_18,PK_CREAM);
state=pk_text(root,"",12,46,296,&lv_font_montserrat_18,PK_CORAL);
text=pk_text(root,"",12,70,296,&lv_font_montserrat_14,PK_CREAM);lv_label_set_long_mode(text,LV_LABEL_LONG_WRAP);
button=lv_btn_create(root);pk_surface(button,12,146,296,24,PK_CORAL,10);label=pk_text(button,"",0,3,296,&lv_font_montserrat_14,PK_INK);lv_obj_set_style_text_align(label,LV_TEXT_ALIGN_CENTER,0);lv_obj_add_event_cb(button,activate,LV_EVENT_CLICKED,NULL);
lv_obj_t*pair=lv_btn_create(root);pk_surface(pair,12,174,296,24,PK_CORAL,10);lv_obj_t*pl=pk_text(pair,"Pair trusted computer (60s)",0,3,296,&lv_font_montserrat_14,PK_INK);lv_obj_set_style_text_align(pl,LV_TEXT_ALIGN_CENTER,0);lv_obj_add_event_cb(pair,pair_activate,LV_EVENT_CLICKED,NULL);
lv_obj_t*browser=lv_btn_create(root);pk_surface(browser,12,202,296,24,PK_CORAL,10);browserLabel=pk_text(browser,"Authorize browser once",0,3,296,&lv_font_montserrat_14,PK_INK);lv_obj_set_style_text_align(browserLabel,LV_TEXT_ALIGN_CENTER,0);lv_obj_add_event_cb(browser,browser_activate,LV_EVENT_CLICKED,NULL);
pk_text(root,"A Toggle / Down Pair / Right Browser / B Exit",12,227,296,&lv_font_montserrat_10,PK_MUTED);pending=pairPending=browserPending=false;return root;}
void pk_dev_ui_update(bool enabled,const char*info){if(!root)return;text_if_changed(state,enabled?"Live Device + SD Files":"Dev session disabled");text_if_changed(text,info);text_if_changed(label,enabled?"Disable dev session":"Enable dev session");}
void pk_dev_ui_browser_confirm(bool waiting){if(browserLabel)text_if_changed(browserLabel,waiting?"Confirm restart once (Right)":"Authorize browser once");}
bool pk_dev_ui_browser_action(){bool b=browserPending;browserPending=false;return b;}
bool pk_dev_ui_pair_action(){bool b=pairPending;pairPending=false;return b;}
bool pk_dev_ui_action(){bool b=pending;pending=false;return b;}
void pk_dev_ui_destroy(lv_obj_t*p){if(p)lv_scr_load(p);if(root)lv_obj_del(root);root=state=text=button=label=browserLabel=NULL;pending=pairPending=browserPending=false;}
