/* The screens. Drawn with LVGL; the same code runs in the desktop simulator
 * and on the display board. All behavior lives in core/ (dc_app); this layer
 * only draws what the app says and passes touches back as control inputs. */
#ifndef DC_UI_H
#define DC_UI_H

#include "dc/dc_app.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Build the interface on LVGL's default display. LVGL must be initialized and
 * a 1024 x 600 display registered first. `now_us` supplies the same clock the
 * app is ticked with, so touches are time-stamped like button presses. */
void dc_ui_init(dc_app_t *app, uint64_t (*now_us)(void));

/* Bring the screen up to date with the app. Call once per frame, before
 * lv_timer_handler(). */
void dc_ui_update(void);

/* Tell the interface whether Wi-Fi is connected (for the header icon). */
void dc_ui_set_wifi(bool connected);

#ifdef __cplusplus
}
#endif
#endif
