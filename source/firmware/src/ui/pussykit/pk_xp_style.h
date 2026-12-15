#pragma once
#include "pk_style.h"

static inline void pk_xp_toast_style(lv_obj_t *toast, lv_obj_t *label)
{
    pk_surface(toast, 17, 6, 286, 36, PK_PANEL, 8);
    lv_obj_set_style_border_width(toast, 1, 0);
    lv_obj_set_style_border_color(toast, lv_color_hex(PK_CORAL), 0);
    lv_obj_set_style_pad_all(toast, 0, 0);
    lv_obj_t *mascot = lv_img_create(toast);
    lv_img_set_src(mascot, &pk_mascot_small);
    lv_obj_align(mascot, LV_ALIGN_LEFT_MID, 7, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(PK_CREAM), 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_obj_set_width(label, 238);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, 38, 0);
}
