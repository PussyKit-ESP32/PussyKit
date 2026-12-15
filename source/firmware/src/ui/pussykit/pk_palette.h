#pragma once
/* Cherry Bite colours shared by LVGL and direct-draw app chrome.
 * No graphics/runtime dependency: direct drawing retains RGB565 encoding. */
#define PK_INK 0x1B101A
#define PK_CORAL 0xFF887D
#define PK_CREAM 0xFFF2E8
#define PK_MUTED 0xCDBCC7
#define PK_PANEL 0x30202C
#define PK_RGB565(rgb) ((((rgb) >> 8) & 0xF800) | (((rgb) >> 5) & 0x07E0) | (((rgb) >> 3) & 0x001F))
