/* PussyKit Cherry Bite home; legacy status pointers remain ABI-compatible. */
#include "../ui.h"
#include "../pussykit/pk_style.h"
#include "../../system/mk_events.h"
lv_obj_t *ui_home,*ui_home_bg,*ui_center,*ui_sd_on,*ui_sd_null,*ui_bat,*ui_mascot,*ui_soc;
lv_obj_t *ui_unit1,*ui_unit2,*ui_unit3,*ui_unit4,*ui_unit5,*ui_xp_bar,*ui_xp_lvl;
static lv_obj_t *buttons[2],*labels[2];
static int choice;
static bool requested;
static bool ready(void) {lv_disp_t *d=lv_disp_get_default();return ui_home && lv_scr_act()==ui_home && d && !d->scr_to_load;}
void ui_home_set_choice(int value) {
    choice=value ? 1:0;
    if(!ui_home) return;
    for(int i=0;i<2;++i) {
        lv_obj_set_style_bg_color(buttons[i],lv_color_hex(i==choice ? PK_CORAL:PK_PANEL),0);
        lv_obj_set_style_text_color(labels[i],lv_color_hex(i==choice ? PK_INK:PK_CREAM),0);
        lv_label_set_text(labels[i],i==0 ? (choice==0 ? LV_SYMBOL_PLAY " Apps":"Apps") : (choice==1 ? LV_SYMBOL_PLAY " Settings":"Settings"));
    }
}
int ui_home_get_choice(void) {requested=false;return choice;}
static void choose(lv_event_t *e) {
    if(lv_event_get_code(e)!=LV_EVENT_CLICKED || !ready() || requested) return;
    ui_home_set_choice((int)(uintptr_t)lv_event_get_user_data(e));requested=true;mk_event_push(MK_EVT_BTN_A);
}
void ui_event_home(lv_event_t *e) {
    if(lv_event_get_code(e)!=LV_EVENT_GESTURE || !ready() || requested) return;
    lv_indev_t *input=lv_indev_get_act();if(!input) return;
    lv_dir_t dir=lv_indev_get_gesture_dir(input);lv_indev_wait_release(input);
    if(dir==LV_DIR_LEFT) mk_event_push(MK_EVT_JOY_LEFT);
    if(dir==LV_DIR_RIGHT) mk_event_push(MK_EVT_JOY_RIGHT);
    if(dir==LV_DIR_TOP) mk_event_push(MK_EVT_JOY_DOWN);
    if(dir==LV_DIR_BOTTOM) mk_event_push(MK_EVT_JOY_UP);
}
void ui_home_screen_init(void) {
    if(ui_home) return;
    ui_home=lv_obj_create(NULL);pk_surface(ui_home,0,0,320,240,PK_INK,0);pk_mark(ui_home);
    pk_text(ui_home,"Home",44,11,76,&lv_font_montserrat_18,PK_CREAM);
    ui_sd_on=pk_text(ui_home,"SD ready",128,13,82,&lv_font_montserrat_12,PK_MUTED);
    ui_sd_null=pk_text(ui_home,"No SD",128,13,82,&lv_font_montserrat_12,PK_MUTED);
    lv_obj_add_flag(ui_sd_on,LV_OBJ_FLAG_HIDDEN);
    ui_soc=pk_text(ui_home,"--%",245,13,63,&lv_font_montserrat_12,PK_CREAM);
    lv_obj_set_style_text_align(ui_soc,LV_TEXT_ALIGN_RIGHT,0);
    ui_mascot=lv_img_create(ui_home);lv_img_set_src(ui_mascot,&pk_mascot_home);lv_obj_set_pos(ui_mascot,22,46);
    pk_text(ui_home,"PussyKit",126,67,182,&lv_font_montserrat_24,PK_CREAM);
    pk_text(ui_home,"Stay curious.",127,99,175,&lv_font_montserrat_12,PK_MUTED);
    for(int i=0;i<2;++i) {
        buttons[i]=lv_btn_create(ui_home);pk_surface(buttons[i],12+i*152,141,144,52,PK_PANEL,12);
        labels[i]=pk_text(buttons[i],"",12,16,125,&lv_font_montserrat_18,PK_CREAM);
        lv_obj_add_event_cb(buttons[i],choose,LV_EVENT_CLICKED,(void *)(uintptr_t)i);
    }
    pk_text(ui_home,"A  Open",12,219,80,&lv_font_montserrat_12,PK_MUTED);
    pk_text(ui_home,LV_SYMBOL_UP " Clock  " LV_SYMBOL_DOWN " Files",160,219,155,&lv_font_montserrat_12,PK_MUTED);
    lv_obj_add_event_cb(ui_home,ui_event_home,LV_EVENT_GESTURE,NULL);requested=false;ui_home_set_choice(choice);
}
void ui_home_screen_destroy(void) {
    if(ui_home) lv_obj_del(ui_home);
    ui_home=ui_home_bg=ui_center=ui_sd_on=ui_sd_null=ui_bat=ui_mascot=ui_soc=NULL;
    ui_unit1=ui_unit2=ui_unit3=ui_unit4=ui_unit5=ui_xp_bar=ui_xp_lvl=NULL;
    buttons[0]=buttons[1]=labels[0]=labels[1]=NULL;requested=false;
}
