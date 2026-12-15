#pragma once
#include <lvgl.h>
void pk_dev_usb_init();
bool pk_dev_enable(bool enabled);
bool pk_dev_enabled();
void pk_dev_tick(const char* app);
void pk_dev_flush(const lv_area_t* area,const lv_color_t* pixels);

// App-open gate for scoped debug logging; never grants USB Dev access.
bool pk_dev_pulse_active();
