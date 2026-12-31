/* The spindle speed screen: one very large number, a strip that says what to
 * do about it, and three supporting readouts. */
#include "dc_ui_priv.h"

#include <stdio.h>

#define DIGITS      4
#define SLOT_W      186 /* every digit gets the same width, so the number never shifts sideways */
#define DIGITS_X    150
#define DIGITS_Y    (DC_BODY_Y + 12)
#define CUE_Y       (DC_BODY_Y + 268)
#define CUE_H       84
#define TILE_Y      (CUE_Y + CUE_H + 6)
#define GAUGE_W     186

static lv_obj_t *caption, *digit[DIGITS], *dash[3];
static lv_obj_t *cue, *cue_icon, *cue_title, *cue_sub, *cue_dev, *gauge, *gauge_mark;
static lv_obj_t *tile[3], *tile_value[3], *tile_unit[3], *tile_sub[3];
static lv_obj_t *range_symbol[DC_RANGES_MAX]; /* the marks on the machine's own range selector */
static int gauge_x = -1;

static const lv_style_prop_t CUE_PROPS[] = { LV_STYLE_BG_COLOR, LV_STYLE_BORDER_COLOR, 0 };
static lv_style_transition_dsc_t cue_fade, focus_fade;

typedef enum { TONE_NEUTRAL, TONE_ORANGE, TONE_GREEN, TONE_RED } tone_t;

static void build_tile(lv_obj_t *scr, int i, int x, int w, const char *name)
{
    tile[i] = dc_ui_box(scr, x + 6, TILE_Y, w - 12, 118, DC_COL_BG);
    lv_obj_set_style_radius(tile[i], 6, 0);
    lv_obj_set_style_border_width(tile[i], 2, 0);
    lv_obj_set_style_border_color(tile[i], lv_color_hex(DC_COL_BG), 0);
    lv_obj_set_style_transition(tile[i], &focus_fade, 0);

    lv_obj_t *n = dc_ui_label(tile[i], &dc_font_22, DC_COL_TEXT_2, name);
    lv_obj_set_style_text_letter_space(n, 2, 0);
    lv_obj_set_pos(n, 16, 4);
    tile_value[i] = dc_ui_label(tile[i], &dc_font_54, DC_COL_TEXT, "");
    lv_obj_set_pos(tile_value[i], 16, 26);
    tile_unit[i] = dc_ui_label(tile[i], &dc_font_28, DC_COL_TEXT_2, "");
    tile_sub[i] = dc_ui_label(tile[i], &dc_font_22, DC_COL_TEXT_2, "");
    lv_obj_set_pos(tile_sub[i], 16, 86);
}

/* Where a machine's range selector is marked with symbols instead of words,
 * its profile gives each range's mark as a few rectangles. Showing the same
 * mark beside the name leaves no doubt which to pick. */
static void build_range_symbols(void)
{
    const dc_machine_t *m = dc_ui_app->machine;
    for (int i = 0; i < DC_RANGES_MAX; i++) {
        range_symbol[i] = NULL;
        if (i >= m->range_count || m->range[i].mark_count == 0) continue;
        lv_obj_t *box = dc_ui_box(tile[2], 16, 32, DC_MARK_GRID + 4, DC_MARK_GRID + 4, DC_COL_BG);
        lv_obj_set_style_border_width(box, 2, 0);
        lv_obj_set_style_border_color(box, lv_color_hex(DC_COL_TEXT), 0);
        lv_obj_set_style_radius(box, 3, 0);
        lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
        for (int k = 0; k < m->range[i].mark_count; k++) {
            const dc_mark_rect_t *q = &m->range[i].mark[k];
            if (q->line == 0) {
                dc_ui_box(box, q->x, q->y, q->w, q->h, DC_COL_TEXT);
            } else {
                lv_obj_t *outline = dc_ui_box(box, q->x, q->y, q->w, q->h, DC_COL_BG);
                lv_obj_set_style_bg_opa(outline, LV_OPA_TRANSP, 0);
                lv_obj_set_style_border_width(outline, q->line, 0);
                lv_obj_set_style_border_color(outline, lv_color_hex(DC_COL_TEXT), 0);
            }
        }
        range_symbol[i] = box;
    }
    lv_obj_set_style_text_font(tile_value[2], &dc_font_38, 0);
    lv_obj_set_pos(tile_value[2], 74, 34);
}

void dc_ui_spindle_build(lv_obj_t *scr)
{
    lv_style_transition_dsc_init(&cue_fade, CUE_PROPS, lv_anim_path_ease_out, DC_ANIM_STATUS_MS, 0, NULL);
    lv_style_transition_dsc_init(&focus_fade, CUE_PROPS, lv_anim_path_ease_out, DC_ANIM_FOCUS_MS, 0, NULL);
    gauge_x = -1;

    caption = dc_ui_label(scr, &dc_font_28, DC_COL_TEXT_2, "ACTUAL");
    lv_obj_set_style_text_letter_space(caption, 2, 0);
    lv_obj_set_pos(caption, 30, DC_BODY_Y + 14);
    lv_obj_t *rpm = dc_ui_label(scr, &dc_font_28, DC_COL_TEXT_2, "RPM");
    lv_obj_set_style_text_letter_space(rpm, 2, 0);
    lv_obj_align(rpm, LV_ALIGN_TOP_RIGHT, -34, DC_BODY_Y + 14);

    for (int i = 0; i < DIGITS; i++) {
        digit[i] = dc_ui_label(scr, &dc_font_digits, DC_COL_TEXT, "");
        lv_obj_set_width(digit[i], SLOT_W);
        lv_obj_set_style_text_align(digit[i], LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(digit[i], DIGITS_X + i * SLOT_W, DIGITS_Y);
    }
    /* Shown instead of digits when there is no trustworthy reading. Never a zero. */
    for (int i = 0; i < 3; i++) {
        dash[i] = dc_ui_box(scr, DIGITS_X + SLOT_W + i * SLOT_W + 18, DIGITS_Y + 112, SLOT_W - 36, 22, DC_COL_TEXT_2);
        lv_obj_add_flag(dash[i], LV_OBJ_FLAG_HIDDEN);
    }

    cue = dc_ui_box(scr, 26, CUE_Y, DC_SCREEN_W - 52, CUE_H, DC_COL_SURFACE);
    lv_obj_set_style_radius(cue, 6, 0);
    lv_obj_set_style_border_width(cue, 1, 0);
    lv_obj_set_style_border_color(cue, lv_color_hex(DC_COL_DIVIDER), 0);
    lv_obj_set_style_transition(cue, &cue_fade, 0);
    cue_icon = dc_ui_label(cue, &lv_font_montserrat_40, DC_COL_TEXT_2, "");
    lv_obj_set_width(cue_icon, 56);
    lv_obj_set_style_text_align(cue_icon, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(cue_icon, 18, 20);
    cue_title = dc_ui_label(cue, &dc_font_38, DC_COL_TEXT, "");
    lv_obj_set_style_text_letter_space(cue_title, 1, 0);
    lv_obj_set_pos(cue_title, 88, 4);
    cue_sub = dc_ui_label(cue, &dc_font_28, DC_COL_TEXT, "");
    lv_obj_set_pos(cue_sub, 88, 46);
    cue_dev = dc_ui_label(cue, &dc_font_38, DC_COL_ORANGE, "");
    lv_obj_align(cue_dev, LV_ALIGN_RIGHT_MID, -228, 0);

    /* Where the speed sits against the target: the green zone is on target. */
    gauge = dc_ui_box(cue, DC_SCREEN_W - 52 - GAUGE_W - 20, 0, GAUGE_W, CUE_H, DC_COL_SURFACE);
    lv_obj_set_style_bg_opa(gauge, LV_OPA_TRANSP, 0);
    lv_obj_t *track = dc_ui_box(gauge, 0, 30, GAUGE_W, 8, DC_COL_DIVIDER);
    lv_obj_set_style_radius(track, 4, 0);
    lv_obj_t *zone = dc_ui_box(gauge, GAUGE_W * 2 / 5, 30, GAUGE_W / 5, 8, DC_COL_GREEN);
    lv_obj_set_style_radius(zone, 4, 0);
    gauge_mark = dc_ui_box(gauge, 0, 22, 6, 24, DC_COL_TEXT);
    lv_obj_set_style_radius(gauge_mark, 3, 0);
    lv_obj_t *lo = dc_ui_label(gauge, &dc_font_22, DC_COL_TEXT_2, "LOW");
    lv_obj_set_pos(lo, 0, 48);
    lv_obj_t *hi = dc_ui_label(gauge, &dc_font_22, DC_COL_TEXT_2, "HIGH");
    lv_obj_align(hi, LV_ALIGN_TOP_RIGHT, 0, 48);

    build_tile(scr, 0, 14, 320, "TARGET SPEED");
    build_tile(scr, 1, 334, 330, "SURFACE SPEED");
    build_tile(scr, 2, 664, 346, "SPEED RANGE"); /* wide enough for a 12-letter name: INTERMEDIATE */
    build_range_symbols();
    dc_ui_box(scr, 334, TILE_Y + 6, 1, 106, DC_COL_DIVIDER);
    dc_ui_box(scr, 664, TILE_Y + 6, 1, 106, DC_COL_DIVIDER);
    dc_ui_spindle_update();
}

static void show_digits(bool valid, uint32_t rpm)
{
    char text[2] = { 0, 0 };
    uint32_t div = 1000;
    bool started = false;
    for (int i = 0; i < DIGITS; i++, div /= 10) {
        uint32_t d = rpm / div % 10;
        started = started || d != 0 || i == DIGITS - 1;
        text[0] = (valid && started) ? (char)('0' + d) : 0;
        dc_ui_text(digit[i], text); /* set directly: live digits are never animated */
    }
    for (int i = 0; i < 3; i++) {
        if (valid) lv_obj_add_flag(dash[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_remove_flag(dash[i], LV_OBJ_FLAG_HIDDEN);
    }
}

static void set_cue(tone_t tone, const char *icon, const char *title_text, const char *sub_text)
{
    static const uint32_t bg[] = { DC_COL_SURFACE, DC_COL_ORANGE_BG, DC_COL_GREEN_BG, DC_COL_RED_BG };
    static const uint32_t edge[] = { DC_COL_DIVIDER, DC_COL_ORANGE, DC_COL_GREEN, DC_COL_RED };
    static const uint32_t ink[] = { DC_COL_TEXT, DC_COL_ORANGE, DC_COL_GREEN, DC_COL_RED };
    /* A fault shows at once; other changes of state ease in. */
    cue_fade.time = tone == TONE_RED ? 0 : DC_ANIM_STATUS_MS;
    lv_obj_set_style_bg_color(cue, lv_color_hex(bg[tone]), 0);
    lv_obj_set_style_border_color(cue, lv_color_hex(edge[tone]), 0);
    dc_ui_text(cue_icon, icon);
    dc_ui_color(cue_icon, ink[tone]);
    dc_ui_text(cue_title, title_text);
    dc_ui_color(cue_title, ink[tone]);
    dc_ui_text(cue_sub, sub_text);
}

static void move_gauge(bool show, uint32_t rpm_x10, uint32_t target)
{
    if (!show || target == 0) {
        lv_obj_add_flag(gauge, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(cue_dev, LV_OBJ_FLAG_HIDDEN);
        gauge_x = -1;
        return;
    }
    lv_obj_remove_flag(gauge, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(cue_dev, LV_OBJ_FLAG_HIDDEN);
    /* The track spans 75 % to 125 % of the target. */
    int32_t permille = (int32_t)((uint64_t)rpm_x10 * 100 / target);
    int32_t x = (permille - 750) * (GAUGE_W - 6) / 500;
    if (x < 0) x = 0;
    if (x > GAUGE_W - 6) x = GAUGE_W - 6;
    if (x == gauge_x) return;
    if (gauge_x < 0) {
        lv_obj_set_x(gauge_mark, x);
    } else {
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, gauge_mark);
        lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)lv_obj_set_x);
        lv_anim_set_values(&a, lv_obj_get_x(gauge_mark), x);
        lv_anim_set_duration(&a, DC_ANIM_GAUGE_MS);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
        lv_anim_start(&a);
    }
    gauge_x = x;
}

static void focus_tile(int i, bool editing)
{
    lv_obj_set_style_border_color(tile[i], lv_color_hex(editing ? DC_COL_ORANGE : DC_COL_BG), 0);
    lv_obj_set_style_bg_color(tile[i], lv_color_hex(editing ? DC_COL_ORANGE_BG : DC_COL_BG), 0);
}

static void place_unit(int i, const char *text)
{
    dc_ui_text(tile_unit[i], text);
    lv_obj_update_layout(tile_value[i]);
    lv_obj_align_to(tile_unit[i], tile_value[i], LV_ALIGN_OUT_RIGHT_BOTTOM, 10, -10);
}

void dc_ui_spindle_update(void)
{
    const dc_app_t *app = dc_ui_app;
    const dc_tach_reading_t *r = &app->reading;
    dc_context_t ctx = dc_app_context(app);
    uint32_t target = app->settings.target_rpm;
    const dc_machine_t *m = app->machine;
    char a[48], b[96], n1[16], n2[16];

    /* ---- the big number ---- */
    show_digits(r->valid, app->shown_rpm);
    dc_ui_text(caption, r->valid ? "ACTUAL" : "SPEED UNAVAILABLE");

    /* ---- the cue strip ---- */
    bool gauge_on = false;
    if (ctx == DC_CTX_EDIT_TARGET || ctx == DC_CTX_EDIT_DIA) {
        dc_ui_upper(n1, sizeof n1, m->word_work);
        snprintf(a, sizeof a, "SET %s DIAMETER", n1);
        set_cue(TONE_ORANGE, LV_SYMBOL_EDIT, ctx == DC_CTX_EDIT_TARGET ? "SET TARGET SPEED" : a,
                "Turn the knob to change it. Push to save.");
    } else if (ctx == DC_CTX_SPINDLE_FOUND) {
        set_cue(TONE_ORANGE, LV_SYMBOL_PLUS, "SPINDLE PICKUP FOUND", "Push the knob to set it up.");
    } else switch (r->health) {
    case DC_TACH_NOT_SET_UP:
        snprintf(b, sizeof b, "Plug it in and turn the %s by hand to set it up.", m->word_hand_turn);
        set_cue(TONE_NEUTRAL, LV_SYMBOL_WARNING, "NO SPINDLE PICKUP", b);
        break;
    case DC_TACH_UNPLUGGED:
        set_cue(TONE_RED, LV_SYMBOL_WARNING, "PICKUP UNPLUGGED", "Plug the spindle pickup back in.");
        break;
    case DC_TACH_LOST:
        dc_ui_number(n1, sizeof n1, (r->lost_rpm_x10 + 5) / 10);
        snprintf(b, sizeof b, "It cut out at %s RPM. Check the pickup and its cable.", n1);
        set_cue(TONE_RED, LV_SYMBOL_WARNING, "SIGNAL LOST", b);
        break;
    case DC_TACH_STOPPED: {
        /* Stopped is the only time the range may be changed, so say which. */
        int want = dc_app_range(app);
        dc_ui_number(n1, sizeof n1, target);
        if (want >= 0) snprintf(b, sizeof b, "Target is %s RPM. Use the %s range.", n1, m->range[want].name);
        else snprintf(b, sizeof b, "Target is %s RPM.", n1);
        set_cue(TONE_NEUTRAL, LV_SYMBOL_STOP, "STOPPED", b);
        break;
    }
    default: {
        if (dc_app_wrong_range(app)) {
            /* No amount of turning the speed control will reach the target. */
            snprintf(b, sizeof b, "Stop the spindle, then turn the %s to %s.", m->selector,
                     m->range[dc_app_range(app)].name);
            set_cue(TONE_ORANGE, LV_SYMBOL_REFRESH, "CHANGE SPEED RANGE", b);
            break;
        }
        int32_t dev = dc_app_deviation_rpm(app);
        uint32_t off = (uint32_t)(dev < 0 ? -dev : dev);
        uint32_t pct = target ? (off * 100 + target / 2) / target : 0;
        const char *weak = "Pickup is missing pulses. Check its gap to the magnets.";
        gauge_on = true;
        if (app->target_state == DC_TARGET_ON) {
            dc_ui_number(n1, sizeof n1, target);
            snprintf(b, sizeof b, "Within 5%% of %s RPM.", n1);
            set_cue(TONE_GREEN, LV_SYMBOL_OK, "ON TARGET", r->health == DC_TACH_WEAK ? weak : b);
        } else if (app->target_state == DC_TARGET_BELOW) {
            snprintf(b, sizeof b, "%u%% below target.", (unsigned)pct);
            set_cue(TONE_ORANGE, LV_SYMBOL_UP, "INCREASE SPEED", r->health == DC_TACH_WEAK ? weak : b);
        } else {
            snprintf(b, sizeof b, "%u%% above target.", (unsigned)pct);
            set_cue(TONE_ORANGE, LV_SYMBOL_DOWN, "DECREASE SPEED", r->health == DC_TACH_WEAK ? weak : b);
        }
        if (r->health == DC_TACH_WEAK) gauge_on = false; /* the message needs the room */
        dc_ui_number(n1, sizeof n1, off);
        snprintf(a, sizeof a, "%s%s RPM", dev < 0 ? "\xE2\x88\x92" : "+", n1);
        dc_ui_text(cue_dev, a);
        dc_ui_color(cue_dev, app->target_state == DC_TARGET_ON ? DC_COL_GREEN : DC_COL_ORANGE);
        break;
    }
    }
    move_gauge(gauge_on, r->rpm_x10, target);

    /* ---- target ---- */
    uint32_t shown_target = dc_app_target_rpm(app);
    dc_ui_number(a, sizeof a, shown_target);
    dc_ui_text(tile_value[0], a);
    place_unit(0, "RPM");
    dc_ui_number(n1, sizeof n1, shown_target * (1000 - DC_TARGET_BAND_PERMILLE) / 1000);
    dc_ui_number(n2, sizeof n2, shown_target * (1000 + DC_TARGET_BAND_PERMILLE) / 1000);
    snprintf(b, sizeof b, "On target from %s to %s", n1, n2);
    dc_ui_text(tile_sub[0], b);
    focus_tile(0, ctx == DC_CTX_EDIT_TARGET);

    /* ---- surface speed ---- */
    if (r->valid) {
        dc_ui_number(a, sizeof a, (dc_app_sfm_x10(app) + 5) / 10);
        dc_ui_text(tile_value[1], a);
    } else {
        dc_ui_text(tile_value[1], "\xE2\x80\x94");
    }
    place_unit(1, "ft/min");
    uint32_t dia = dc_app_dia_thou(app);
    snprintf(b, sizeof b, "\xC3\x98 %u.%03u in %s", (unsigned)(dia / 1000), (unsigned)(dia % 1000), m->word_work);
    dc_ui_text(tile_sub[1], b);
    focus_tile(1, ctx == DC_CTX_EDIT_DIA);

    /* ---- speed range ---- */
    int range = dc_app_range(app);
    for (int i = 0; i < DC_RANGES_MAX; i++) {
        if (!range_symbol[i]) continue;
        if (i == range) lv_obj_remove_flag(range_symbol[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(range_symbol[i], LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_set_x(tile_value[2], range >= 0 && range_symbol[range] ? 74 : 16);
    if (range >= 0) {
        const dc_range_t *g = &m->range[range];
        dc_ui_text(tile_value[2], g->name);
        dc_ui_number(n1, sizeof n1, g->min_rpm);
        dc_ui_number(n2, sizeof n2, g->max_rpm);
        snprintf(b, sizeof b, "%s\xE2\x80\x93%s RPM", n1, n2);
        dc_ui_text(tile_sub[2], b);
    } else {
        dc_ui_text(tile_value[2], "\xE2\x80\x94");
        dc_ui_text(tile_sub[2], "Outside the machine's range");
    }
    place_unit(2, "");
}
