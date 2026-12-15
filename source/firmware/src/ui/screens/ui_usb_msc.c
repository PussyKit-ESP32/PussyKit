// USB MSC screen — pure display, no enable/disable logic here.
// usb_msc_enable() is called in ui_settings.c before navigating here.
// Physical A = Eject, B = Back — both handled exclusively in launcher.cpp.
// LVGL 8.3.11

#include "../ui.h"
#include "../../system/usb_msc.h"
#include "../pussykit/pk_style.h"

lv_obj_t * ui_usb_msc;
lv_obj_t * ui_usb_msc_bg;
lv_obj_t * ui_mascot_usb_msc;
lv_obj_t * ui_usb_msc_label;
lv_obj_t * ui_usb_msc_key_prompts_bg;
lv_obj_t * ui_usb_msc_key_a_bg;
lv_obj_t * ui_usb_msc_key_b_bg;
lv_obj_t * ui_usb_msc_key_a_eject;
lv_obj_t * ui_usb_msc_key_b_back;

static lv_timer_t * s_status_timer = NULL;

// 1 Hz poll — updates label with live USB MSC state
static void _msc_status_cb(lv_timer_t * t)
{
    (void)t;
    if(!ui_usb_msc_label) return;

    if(!usb_msc_is_active()) {
        lv_label_set_text(ui_usb_msc_label, "ready — eject before removing");
        return;
    }

    unsigned long bytes = usb_msc_bytes_transferred();
    char buf[48];
    if(bytes == 0) {
        lv_snprintf(buf, sizeof(buf), "connected");
    } else if(bytes < 1024UL * 1024UL) {
        lv_snprintf(buf, sizeof(buf), "active  %lu KB", bytes / 1024UL);
    } else {
        lv_snprintf(buf, sizeof(buf), "active  %lu MB", bytes / (1024UL * 1024UL));
    }
    lv_label_set_text(ui_usb_msc_label, buf);
}

void ui_usb_msc_screen_init(void)
{
    ui_usb_msc=lv_obj_create(NULL); pk_surface(ui_usb_msc,0,0,320,240,PK_INK,0);
    pk_mark(ui_usb_msc); pk_text(ui_usb_msc,"USB SD",50,12,230,&lv_font_montserrat_20,PK_CREAM);
    ui_mascot_usb_msc=lv_img_create(ui_usb_msc); lv_img_set_src(ui_mascot_usb_msc,&pk_mascot_home);
    lv_obj_set_pos(ui_mascot_usb_msc,12,63);
    ui_usb_msc_label=pk_text(ui_usb_msc,"Connecting",144,72,164,&lv_font_montserrat_14,PK_CORAL);
    lv_label_set_long_mode(ui_usb_msc_label,LV_LABEL_LONG_WRAP);
    lv_obj_t* hint=pk_text(ui_usb_msc,"Eject before unplugging.\nSD apps are unavailable\nwhile USB owns the card.",144,113,164,&lv_font_montserrat_12,PK_CREAM);
    lv_label_set_long_mode(hint,LV_LABEL_LONG_WRAP);
    ui_usb_msc_key_a_eject=pk_text(ui_usb_msc,"A  Eject",12,214,145,&lv_font_montserrat_14,PK_CORAL);
    ui_usb_msc_key_b_back=pk_text(ui_usb_msc,"B  Back",170,214,138,&lv_font_montserrat_14,PK_CORAL);
    _msc_status_cb(NULL); s_status_timer=lv_timer_create(_msc_status_cb,1000,NULL);
}

void ui_usb_msc_screen_destroy(void)
{
    if(s_status_timer) { lv_timer_del(s_status_timer); s_status_timer = NULL; }
    if(ui_usb_msc) lv_obj_del(ui_usb_msc);

    ui_usb_msc                = NULL;
    ui_usb_msc_bg             = NULL;
    ui_mascot_usb_msc         = NULL;
    ui_usb_msc_label          = NULL;
    ui_usb_msc_key_prompts_bg = NULL;
    ui_usb_msc_key_a_bg       = NULL;
    ui_usb_msc_key_b_bg       = NULL;
    ui_usb_msc_key_a_eject    = NULL;
    ui_usb_msc_key_b_back     = NULL;
}
