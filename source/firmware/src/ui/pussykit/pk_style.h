#pragma once
#include "lvgl.h"
#include "pk_palette.h"

#ifdef __cplusplus
extern "C" {
#endif
LV_IMG_DECLARE(pk_mascot_small);
LV_IMG_DECLARE(pk_mascot_home);
#ifdef __cplusplus
}
#endif
static inline void pk_surface(lv_obj_t *o,int x,int y,int w,int h,uint32_t color,int radius) {
    lv_obj_remove_style_all(o);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,h);
    lv_obj_set_style_bg_color(o,lv_color_hex(color),0);lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
    lv_obj_set_style_radius(o,radius,0);lv_obj_clear_flag(o,LV_OBJ_FLAG_SCROLLABLE);
}
static inline lv_obj_t *pk_text(lv_obj_t *parent,const char *text,int x,int y,int w,const lv_font_t *font,uint32_t color) {
    lv_obj_t *o=lv_label_create(parent);lv_obj_set_pos(o,x,y);lv_obj_set_width(o,w);
    lv_obj_set_style_text_font(o,font,0);lv_obj_set_style_text_color(o,lv_color_hex(color),0);
    lv_label_set_long_mode(o,LV_LABEL_LONG_DOT);lv_label_set_text(o,text);return o;
}
static inline void pk_mark(lv_obj_t *parent) {
    lv_obj_t *o=lv_img_create(parent);lv_img_set_src(o,&pk_mascot_small);lv_obj_set_pos(o,12,8);
}
