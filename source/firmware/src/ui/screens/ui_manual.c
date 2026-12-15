/**
 * @file ui_manual.c
 * @brief Clock Settings screen — choose DATE or TIME entry point.
 *
 * Navigation:
 *   Touch click DATE button   → Set Date (MOVE_LEFT)
 *   Touch click TIME button   → Set Time (MOVE_RIGHT)
 *   Joystick Left / Right     → shift focus between DATE and TIME (launcher)
 *   A button (physical)       → enter focused item (launcher → ui_manual_enter_focused)
 *   B button (physical)       → back to Clock (launcher)
 *   Swipe / gesture           → (none on this screen; A/B handle exit)
 *
 * Focus state resets to DATE (0) each time the screen loads.
 */
#include "../ui.h"
#include "../pussykit/pk_style.h"

lv_obj_t * ui_manual;
lv_obj_t * ui_date_time_bg;
lv_obj_t * ui_date_time_header_bg;
lv_obj_t * ui_date_time_key_prompts_bg;
lv_obj_t * ui_date_time_key_a_bg;
lv_obj_t * ui_date_time_key_b_bg;
lv_obj_t * ui_date_button;
lv_obj_t * ui_time_button;
static lv_obj_t * ui_date_focus_frame = NULL;
static lv_obj_t * ui_time_focus_frame = NULL;
lv_obj_t * ui_date_time_header_label;
lv_obj_t * ui_date_time_key_a_enter;
lv_obj_t * ui_date_time_key_b_back;
lv_obj_t * ui_manual_date;
lv_obj_t * ui_manual_time;

/* ── Focus state (0 = DATE, 1 = TIME) ──────────────── */
static int s_focus = 0;

static void apply_focus(void)
{
    if (!ui_date_focus_frame || !ui_time_focus_frame) return;
    /* 半透明填充 + 独立 frame overlay 显示/隐藏 */
    lv_obj_set_style_bg_opa(ui_date_button, s_focus == 0 ? 60 : 0,
                             LV_PART_MAIN | LV_STATE_DEFAULT);
    if (s_focus == 0) lv_obj_clear_flag(ui_date_focus_frame, LV_OBJ_FLAG_HIDDEN);
    else              lv_obj_add_flag  (ui_date_focus_frame, LV_OBJ_FLAG_HIDDEN);

    lv_obj_set_style_bg_opa(ui_time_button, s_focus == 1 ? 60 : 0,
                             LV_PART_MAIN | LV_STATE_DEFAULT);
    if (s_focus == 1) lv_obj_clear_flag(ui_time_focus_frame, LV_OBJ_FLAG_HIDDEN);
    else              lv_obj_add_flag  (ui_time_focus_frame, LV_OBJ_FLAG_HIDDEN);
}

void ui_manual_set_focus(int idx)
{
    s_focus = (idx > 0) ? 1 : 0;
    apply_focus();
}

void ui_manual_enter_focused(void)
{
    if (s_focus == 0)
        _ui_screen_change(&ui_date_picker, LV_SCR_LOAD_ANIM_FADE_ON, 300, 0, &ui_date_picker_screen_init);
    else
        _ui_screen_change(&ui_time_picker, LV_SCR_LOAD_ANIM_FADE_ON, 300, 0, &ui_time_picker_screen_init);
}

/* ── Button click handlers ─────────────────────────── */
static void on_date_click(lv_event_t * e)
{
    (void)e;
    s_focus = 0;
    apply_focus();
    _ui_screen_change(&ui_date_picker, LV_SCR_LOAD_ANIM_FADE_ON, 300, 0, &ui_date_picker_screen_init);
}

static void on_time_click(lv_event_t * e)
{
    (void)e;
    s_focus = 1;
    apply_focus();
    _ui_screen_change(&ui_time_picker, LV_SCR_LOAD_ANIM_FADE_ON, 300, 0, &ui_time_picker_screen_init);
}

/* Reset focus to DATE and apply highlight on every screen load */
static void on_screen_loaded(lv_event_t * e)
{
    (void)e;
    s_focus = 0;
    apply_focus();
}

/* ── Screen init ────────────────────────────────────── */
void ui_manual_screen_init(void)
{
    ui_manual=lv_obj_create(NULL); pk_surface(ui_manual,0,0,320,240,PK_INK,0);
    pk_mark(ui_manual);
    ui_date_time_header_label=pk_text(ui_manual,"Clock Settings",50,12,260,&lv_font_montserrat_20,PK_CREAM);
    ui_date_button=lv_btn_create(ui_manual); pk_surface(ui_date_button,12,65,142,126,PK_CORAL,10);
    ui_time_button=lv_btn_create(ui_manual); pk_surface(ui_time_button,166,65,142,126,PK_CORAL,10);
    lv_obj_add_flag(ui_date_button,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(ui_time_button,LV_OBJ_FLAG_CLICKABLE);
    ui_manual_date=pk_text(ui_date_button,"Date",16,40,110,&lv_font_montserrat_20,PK_CREAM);
    ui_manual_time=pk_text(ui_time_button,"Time",16,40,110,&lv_font_montserrat_20,PK_CREAM);
    ui_date_focus_frame=lv_obj_create(ui_manual);pk_surface(ui_date_focus_frame,12,65,142,126,PK_CORAL,10);
    ui_time_focus_frame=lv_obj_create(ui_manual);pk_surface(ui_time_focus_frame,166,65,142,126,PK_CORAL,10);
    lv_obj_t* frames[]={ui_date_focus_frame,ui_time_focus_frame};
    for(int i=0;i<2;++i){lv_obj_set_style_bg_opa(frames[i],LV_OPA_TRANSP,0);lv_obj_set_style_border_color(frames[i],lv_color_hex(PK_CORAL),0);lv_obj_set_style_border_width(frames[i],2,0);lv_obj_clear_flag(frames[i],LV_OBJ_FLAG_CLICKABLE);}
    ui_date_time_key_a_enter=pk_text(ui_manual,"A  Select",12,214,145,&lv_font_montserrat_14,PK_CORAL);
    ui_date_time_key_b_back=pk_text(ui_manual,"B  Clock",166,214,142,&lv_font_montserrat_14,PK_CORAL);
    lv_obj_add_event_cb(ui_date_button,on_date_click,LV_EVENT_CLICKED,NULL);
    lv_obj_add_event_cb(ui_time_button,on_time_click,LV_EVENT_CLICKED,NULL);
    lv_obj_add_event_cb(ui_manual,on_screen_loaded,LV_EVENT_SCREEN_LOADED,NULL);
    s_focus=0;apply_focus();
}

void ui_manual_screen_destroy(void)
{
    if (ui_manual) lv_obj_del(ui_manual);
    ui_manual                    = NULL;
    ui_date_time_bg              = NULL;
    ui_date_time_header_bg       = NULL;
    ui_date_time_key_prompts_bg  = NULL;
    ui_date_time_key_a_bg        = NULL;
    ui_date_time_key_b_bg        = NULL;
    ui_date_button               = NULL;
    ui_time_button               = NULL;
    ui_date_focus_frame          = NULL;
    ui_time_focus_frame          = NULL;
    ui_date_time_header_label    = NULL;
    ui_date_time_key_a_enter     = NULL;
    ui_date_time_key_b_back      = NULL;
    ui_manual_date               = NULL;
    ui_manual_time               = NULL;
}
