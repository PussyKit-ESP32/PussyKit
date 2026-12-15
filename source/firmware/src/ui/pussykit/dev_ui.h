#pragma once
#include <lvgl.h>
#ifdef __cplusplus
extern "C" {
#endif
lv_obj_t*pk_dev_ui_create();
void pk_dev_ui_update(bool enabled,const char*info);
bool pk_dev_ui_action();
bool pk_dev_ui_pair_action();
bool pk_dev_ui_browser_action();
void pk_dev_ui_browser_confirm(bool waiting);
void pk_dev_ui_destroy(lv_obj_t*previous);
#ifdef __cplusplus
}
#endif
