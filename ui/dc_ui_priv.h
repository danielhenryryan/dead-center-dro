/* Shared by the screen files; not part of the public interface. */
#ifndef DC_UI_PRIV_H
#define DC_UI_PRIV_H

#include "dc_ui.h"
#include "lvgl.h"

/* ---- Colors (docs/ui-design: visual system) ---- */
#define DC_COL_BG        0x0D1418 /* screen background              */
#define DC_COL_SURFACE   0x1A252C /* header, footer, grouped fields */
#define DC_COL_TEXT      0xF2F7F9 /* numerals and essential text    */
#define DC_COL_TEXT_2    0xA7BAC3 /* units, labels, context         */
#define DC_COL_DIVIDER   0x34444E
#define DC_COL_ORANGE    0xFFAD60 /* knob, selection, off target    */
#define DC_COL_GREEN     0x86E0AA /* on target, healthy             */
#define DC_COL_RED       0xFF7975 /* faults                         */
#define DC_COL_ORANGE_BG 0x3A2A1F
#define DC_COL_GREEN_BG  0x1B3529
#define DC_COL_RED_BG    0x472021

/* ---- Timing (docs/ui-design: animation). Live digits are never animated. ---- */
#define DC_ANIM_SCREEN_MS 150
#define DC_ANIM_FOCUS_MS  110
#define DC_ANIM_STATUS_MS 190
#define DC_ANIM_GAUGE_MS  180
#define DC_BOOT_MS        2000

/* ---- Layout ---- */
#define DC_HEADER_H 56
#define DC_FOOTER_H 60
#define DC_BODY_Y   DC_HEADER_H
#define DC_BODY_H   (DC_SCREEN_H - DC_HEADER_H - DC_FOOTER_H)

LV_FONT_DECLARE(dc_font_22);
LV_FONT_DECLARE(dc_font_28);
LV_FONT_DECLARE(dc_font_38);
LV_FONT_DECLARE(dc_font_54);
LV_FONT_DECLARE(dc_font_110); /* digits, a period, a hyphen and A to E only */
LV_FONT_DECLARE(dc_font_digits);
LV_IMAGE_DECLARE(dc_img_logo);

extern dc_app_t *dc_ui_app;

/* Small helpers (dc_ui.c). */
lv_obj_t *dc_ui_box(lv_obj_t *parent, int x, int y, int w, int h, uint32_t color);
lv_obj_t *dc_ui_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color, const char *text);
void dc_ui_text(lv_obj_t *label, const char *text);        /* sets only if changed */
void dc_ui_color(lv_obj_t *label, uint32_t color);
void dc_ui_number(char *buf, size_t cap, uint32_t value);  /* 1,234 */
void dc_ui_upper(char *buf, size_t cap, const char *text); /* a machine's word in capitals */
void dc_ui_send(dc_input_t in, int detents);               /* a touch acting as a control */
lv_obj_t *dc_ui_new_screen(void);

/* Each screen builds itself on a fresh LVGL screen and then keeps it current. */
void dc_ui_spindle_build(lv_obj_t *scr);
void dc_ui_spindle_update(void);
void dc_ui_setup_build(lv_obj_t *scr, dc_setup_step_t step);
void dc_ui_setup_update(void);
void dc_ui_wifi_build(lv_obj_t *scr, dc_setup_step_t step);
void dc_ui_wifi_update(void);

#endif
