/* LVGL settings for the desktop simulator. Anything not set here takes LVGL's
 * default. The display board sets the same things through ESP-IDF's menuconfig. */
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_DEPTH 16 /* RGB565, same as the panel */

/* Use the C library's memory and string functions on the desktop. */
#define LV_USE_STDLIB_MALLOC  LV_STDLIB_CLIB
#define LV_USE_STDLIB_STRING  LV_STDLIB_CLIB
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB

#define LV_DEF_REFR_PERIOD 16

/* Built-in fonts are used only for their symbols (arrows, check mark, Wi-Fi). */
#define LV_FONT_MONTSERRAT_28 1
#define LV_FONT_MONTSERRAT_40 1

#define LV_BUILD_EXAMPLES 0
#define LV_BUILD_DEMOS 0

#endif
