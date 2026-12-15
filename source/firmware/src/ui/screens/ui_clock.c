/* PussyKit Cherry Bite clock. RTC bridge and existing navigation are retained. */
#include "../ui.h"
#include "../ui_rtc_bridge.h"
#include "../pussykit/pk_style.h"
#include <stdio.h>

lv_obj_t *ui_clock, *ui_clock_bg, *ui_up_, *ui_week_bg, *ui_week, *ui_date, *ui_time;
static lv_timer_t *s_tick;
static uint32_t s_last_tap_ms;
static lv_obj_t *s_status;

static void clock_tick_cb(lv_timer_t *t) {
    (void)t;
    static const char *const days[]={"Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"};
    static const char *const months[]={"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
    uint16_t year; uint8_t month,day,weekday,hour,minute,second;
    if(!ui_clock)return;
    if(!ui_rtc_bridge_get(&year,&month,&day,&weekday,&hour,&minute,&second) ||
       month<1 || month>12 || day<1 || day>31 || hour>23 || minute>59 || second>59) {
        lv_label_set_text(ui_week,"Clock unavailable");lv_label_set_text(ui_date,"-- --- ----");
        lv_label_set_text(ui_time,"--:--:--");lv_label_set_text(s_status,"RTC unavailable");return;
    }
    lv_label_set_text(ui_week,weekday<7?days[weekday]:"Date");
    char buf[24];snprintf(buf,sizeof(buf),"%02u %s %04u",day,months[month-1],year);lv_label_set_text(ui_date,buf);
    snprintf(buf,sizeof(buf),"%02u:%02u:%02u",hour,minute,second);lv_label_set_text(ui_time,buf);
    lv_label_set_text(s_status,"24-hour clock");
}
static void navigate(bool home) {
    lv_disp_t *d=lv_disp_get_default();
    if(lv_scr_act()!=ui_clock || !d || d->scr_to_load)return;
    s_last_tap_ms=0;
    if(home)_ui_screen_change(&ui_home,LV_SCR_LOAD_ANIM_MOVE_TOP,300,0,&ui_home_screen_init);
    else _ui_screen_change(&ui_manual,LV_SCR_LOAD_ANIM_FADE_ON,300,0,&ui_manual_screen_init);
}
static void button_cb(lv_event_t *e){navigate(lv_event_get_user_data(e)!=NULL);}
void ui_event_clock(lv_event_t *e) {
    lv_event_code_t code=lv_event_get_code(e);
    if(code==LV_EVENT_SCREEN_LOADED){s_last_tap_ms=0;clock_tick_cb(NULL);}
    if(code==LV_EVENT_GESTURE){
        lv_indev_t *input=lv_indev_get_act();
        if(input && lv_indev_get_gesture_dir(input)==LV_DIR_TOP){lv_indev_wait_release(input);navigate(true);}
    }
    if(code==LV_EVENT_SHORT_CLICKED){
        uint32_t now=lv_tick_get();
        if(s_last_tap_ms && lv_tick_elaps(s_last_tap_ms)<500)navigate(false);
        else s_last_tap_ms=now?now:1;
    }
}
void ui_clock_screen_init(void) {
    if(ui_clock)return;
    ui_clock=lv_obj_create(NULL);pk_surface(ui_clock,0,0,320,240,PK_INK,0);pk_mark(ui_clock);
    pk_text(ui_clock,"Clock",44,11,100,&lv_font_montserrat_18,PK_CREAM);
    pk_text(ui_clock,"PussyKit",238,13,74,&lv_font_montserrat_12,PK_CORAL);
    ui_clock_bg=lv_obj_create(ui_clock);pk_surface(ui_clock_bg,12,47,296,137,PK_PANEL,16);
    lv_obj_clear_flag(ui_clock_bg,LV_OBJ_FLAG_CLICKABLE);
    ui_week=pk_text(ui_clock,"",24,60,272,&lv_font_montserrat_14,PK_CORAL);
    ui_time=pk_text(ui_clock,"--:--:--",16,82,288,&lv_font_montserrat_48,PK_CREAM);
    ui_date=pk_text(ui_clock,"",24,143,272,&lv_font_montserrat_18,PK_CREAM);
    lv_obj_set_style_text_align(ui_week,LV_TEXT_ALIGN_CENTER,0);
    lv_obj_set_style_text_align(ui_time,LV_TEXT_ALIGN_CENTER,0);
    lv_obj_set_style_text_align(ui_date,LV_TEXT_ALIGN_CENTER,0);
    for(int i=0;i<2;++i){
        lv_obj_t *b=lv_btn_create(ui_clock);pk_surface(b,12+i*152,194,144,32,i?PK_CORAL:PK_PANEL,10);
        lv_obj_t *label=pk_text(b,i?"Set time":"Home",0,8,144,&lv_font_montserrat_14,i?PK_INK:PK_CREAM);
        lv_obj_set_style_text_align(label,LV_TEXT_ALIGN_CENTER,0);
        lv_obj_add_event_cb(b,button_cb,LV_EVENT_CLICKED,i?NULL:(void*)1);
    }
    s_status=pk_text(ui_clock,"",90,229,140,&lv_font_montserrat_10,PK_MUTED);
    lv_obj_set_style_text_align(s_status,LV_TEXT_ALIGN_CENTER,0);
    s_last_tap_ms=0;s_tick=lv_timer_create(clock_tick_cb,1000,NULL);clock_tick_cb(NULL);
    lv_obj_add_event_cb(ui_clock,ui_event_clock,LV_EVENT_ALL,NULL);
}
void ui_clock_screen_destroy(void) {
    if(s_tick){lv_timer_del(s_tick);s_tick=NULL;}
    if(ui_clock)lv_obj_del(ui_clock);
    ui_clock=ui_clock_bg=ui_up_=ui_week_bg=ui_week=ui_date=ui_time=s_status=NULL;s_last_tap_ms=0;
}
