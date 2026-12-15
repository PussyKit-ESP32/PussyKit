/* PussyKit: persistent four-row cluster/app launcher. Dispatch IDs are unchanged. */
#include "../ui.h"
#include "../pussykit/pk_style.h"
#include "../../system/mk_events.h"
#include <string.h>
#include <stdio.h>
lv_obj_t *ui_apps_menu, *ui_apps_menu_bg, *ui_left;
static pk_menu_t menu;
static lv_obj_t *rows[4], *labels[4], *arrows[4], *title, *position, *empty, *hint;
static unsigned generation=1, pressed_generation[4];
static int first;
static bool ready(void) {
    lv_disp_t *d=lv_disp_get_default();
    return ui_apps_menu && lv_scr_act()==ui_apps_menu && d && !d->scr_to_load && !menu.pending[0];
}
static void render(void) {
    if(!ui_apps_menu) return;
    ++generation;
    int n=pk_menu_count(&menu), focus=pk_menu_focus(&menu);
    first=(focus/4)*4;
    lv_label_set_text(title,menu.inside ? pk_category_name(menu.category) : "Apps");
    char buf[24];snprintf(buf,sizeof(buf),"%d / %d",n ? focus+1 : 0,n);lv_label_set_text(position,buf);
    lv_label_set_text(hint,menu.inside ? "B  Clusters" : "B  Home");
    if(n) lv_obj_add_flag(empty,LV_OBJ_FLAG_HIDDEN); else lv_obj_clear_flag(empty,LV_OBJ_FLAG_HIDDEN);
    for(int row=0;row<4;++row) {
        int ordinal=first+row;
        if(ordinal>=n) {lv_obj_add_flag(rows[row],LV_OBJ_FLAG_HIDDEN);continue;}
        lv_obj_clear_flag(rows[row],LV_OBJ_FLAG_HIDDEN);
        const char *name;
        if(!menu.inside) name=pk_category_name(ordinal);
        else {
            int i=pk_menu_entry_index(&menu,ordinal);name=menu.entries[i].name;
            if(!strcmp(menu.entries[i].id,"PCMonitor")) name="PussyPulse";
            if(!strcmp(menu.entries[i].id,"ScriptRunner")) name="Script Runner";
        }
        lv_label_set_text(labels[row],name);
        bool selected=ordinal==focus;
        lv_obj_set_style_bg_color(rows[row],lv_color_hex(selected ? PK_CORAL:PK_PANEL),0);
        lv_obj_set_style_text_color(labels[row],lv_color_hex(selected ? PK_INK:PK_CREAM),0);
        lv_obj_set_style_text_color(arrows[row],lv_color_hex(selected ? PK_INK:PK_CREAM),0);
        lv_label_set_text(arrows[row],selected ? LV_SYMBOL_PLAY : LV_SYMBOL_RIGHT);
    }
}
const char *ui_apps_menu_get_selected_id(void) {return menu.pending[0] ? menu.pending:NULL;}
void ui_apps_menu_clear_selected(void) {menu.pending[0]=0;}
void ui_apps_menu_load_apps(const AppMenuEntry_t *entries,int count) {pk_menu_load(&menu,entries,count);render();}
void ui_apps_menu_move(int delta) {if(ready()) {pk_menu_move(&menu,delta);render();}}
void ui_apps_menu_open(void) {if(ready()) {pk_menu_activate(&menu,pk_menu_focus(&menu));render();}}
int ui_apps_menu_back(void) {if(!ready()) return 0;bool home=pk_menu_back(&menu);render();return home;}
void ui_apps_menu_show_clusters(void) {menu.pending[0]=0;menu.inside=false;render();}
static void row_event(lv_event_t *e) {
    int row=(int)(uintptr_t)lv_event_get_user_data(e);
    if(lv_event_get_code(e)==LV_EVENT_PRESSED) pressed_generation[row]=ready() ? generation:0;
    if(lv_event_get_code(e)==LV_EVENT_CLICKED && ready() && pressed_generation[row]==generation) {
        pk_menu_activate(&menu,first+row);render();
    }
}
static void back_event(lv_event_t *e) {if(lv_event_get_code(e)==LV_EVENT_CLICKED && ready()) mk_event_push(MK_EVT_BTN_B);}
void ui_event_apps_menu(lv_event_t *e) {
    if(lv_event_get_code(e)!=LV_EVENT_GESTURE || !ready()) return;
    lv_indev_t *input=lv_indev_get_act();if(!input) return;
    lv_dir_t dir=lv_indev_get_gesture_dir(input);lv_indev_wait_release(input);
    if(dir==LV_DIR_TOP) ui_apps_menu_move(4);
    else if(dir==LV_DIR_BOTTOM) ui_apps_menu_move(-4);
    else if(dir==LV_DIR_RIGHT) mk_event_push(MK_EVT_BTN_B);
}
void ui_apps_menu_screen_init(void) {
    if(ui_apps_menu) return;
    ui_apps_menu=lv_obj_create(NULL);pk_surface(ui_apps_menu,0,0,320,240,PK_INK,0);
    pk_mark(ui_apps_menu);
    title=pk_text(ui_apps_menu,"Apps",44,11,176,&lv_font_montserrat_18,PK_CREAM);
    position=pk_text(ui_apps_menu,"1 / 7",244,13,64,&lv_font_montserrat_12,PK_MUTED);
    lv_obj_set_style_text_align(position,LV_TEXT_ALIGN_RIGHT,0);
    for(int i=0;i<4;++i) {
        rows[i]=lv_btn_create(ui_apps_menu);pk_surface(rows[i],12,42+42*i,296,38,PK_PANEL,10);
        lv_obj_set_style_bg_opa(rows[i],LV_OPA_80,LV_STATE_PRESSED);
        labels[i]=pk_text(rows[i],"",12,8,244,&lv_font_montserrat_18,PK_CREAM);
        arrows[i]=pk_text(rows[i],"",266,10,18,&lv_font_montserrat_14,PK_CREAM);
        lv_obj_add_event_cb(rows[i],row_event,LV_EVENT_ALL,(void *)(uintptr_t)i);
    }
    empty=pk_text(ui_apps_menu,"No apps available\n\nInsert an SD card or add apps\nto this cluster.",20,62,280,&lv_font_montserrat_14,PK_MUTED);
    lv_label_set_long_mode(empty,LV_LABEL_LONG_WRAP);
    ui_left=lv_btn_create(ui_apps_menu);pk_surface(ui_left,0,210,156,30,PK_INK,0);
    hint=pk_text(ui_left,"B  Home",12,9,140,&lv_font_montserrat_12,PK_MUTED);
    lv_obj_add_event_cb(ui_left,back_event,LV_EVENT_CLICKED,NULL);
    pk_text(ui_apps_menu,"A  Open",248,219,68,&lv_font_montserrat_12,PK_MUTED);
    lv_obj_add_event_cb(ui_apps_menu,ui_event_apps_menu,LV_EVENT_GESTURE,NULL);render();
}
void ui_apps_menu_screen_destroy(void) {
    if(ui_apps_menu) lv_obj_del(ui_apps_menu);
    ui_apps_menu=ui_apps_menu_bg=ui_left=NULL;menu.pending[0]=0;
    memset(rows,0,sizeof(rows));memset(labels,0,sizeof(labels));memset(arrows,0,sizeof(arrows));
}
