/* Screen manager, the header and footer that stay put on every screen, the
 * start-up logo, and the two simple screens. */
#include "dc_ui_priv.h"

#include <stdio.h>
#include <string.h>

dc_app_t *dc_ui_app;
static uint64_t (*now_cb)(void);

static int view = -1; /* which screen is built; see view_key() */
static uint32_t boot_started_ms;

/* Header */
static lv_obj_t *header, *title, *status_dot, *status_text, *step_text, *icon_wifi, *icon_sound, *units, *rule[2];
/* Footer */
static lv_obj_t *footer, *key_label[4], *turn_tag, *turn_label, *turn_minus, *turn_plus, *push_tag, *push_label;
/* System screen */
static lv_obj_t *sys_pickup, *sys_wifi, *sys_signal;

/* ---- helpers ---------------------------------------------------------- */

lv_obj_t *dc_ui_box(lv_obj_t *parent, int x, int y, int w, int h, uint32_t color)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    return o;
}

lv_obj_t *dc_ui_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color, const char *text)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_label_set_text(l, text);
    return l;
}

void dc_ui_text(lv_obj_t *label, const char *text)
{
    if (strcmp(lv_label_get_text(label), text) != 0) lv_label_set_text(label, text);
}

void dc_ui_color(lv_obj_t *label, uint32_t color)
{
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
}

void dc_ui_number(char *buf, size_t cap, uint32_t value)
{
    if (value >= 1000000) snprintf(buf, cap, "%u,%03u,%03u", (unsigned)(value / 1000000), (unsigned)(value / 1000 % 1000), (unsigned)(value % 1000));
    else if (value >= 1000) snprintf(buf, cap, "%u,%03u", (unsigned)(value / 1000), (unsigned)(value % 1000));
    else snprintf(buf, cap, "%u", (unsigned)value);
}

void dc_ui_upper(char *buf, size_t cap, const char *text)
{
    size_t i = 0;
    for (; cap && i + 1 < cap && text[i]; i++) buf[i] = (char)(text[i] >= 'a' && text[i] <= 'z' ? text[i] - 32 : text[i]);
    if (cap) buf[i] = 0;
}

void dc_ui_send(dc_input_t in, int detents)
{
    dc_app_input(dc_ui_app, in, detents, now_cb ? now_cb() : 0);
}

lv_obj_t *dc_ui_new_screen(void)
{
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_remove_style_all(scr);
    lv_obj_set_style_bg_color(scr, lv_color_hex(DC_COL_BG), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    return scr;
}

/* ---- header ----------------------------------------------------------- */

static void build_header(void)
{
    header = dc_ui_box(lv_layer_top(), 0, 0, DC_SCREEN_W, DC_HEADER_H, DC_COL_SURFACE);
    dc_ui_box(header, 0, DC_HEADER_H - 1, DC_SCREEN_W, 1, DC_COL_DIVIDER);
    dc_ui_box(header, 28, 14, 4, 28, DC_COL_TEXT_2);

    title = dc_ui_label(header, &dc_font_28, DC_COL_TEXT, "");
    lv_obj_set_style_text_letter_space(title, 2, 0);
    lv_obj_set_pos(title, 48, 11);

    units = dc_ui_label(header, &dc_font_28, DC_COL_TEXT, "IN");
    lv_obj_align(units, LV_ALIGN_RIGHT_MID, -28, 0);
    rule[0] = dc_ui_box(header, 952, 16, 1, 24, DC_COL_DIVIDER);
    icon_sound = dc_ui_label(header, &lv_font_montserrat_28, DC_COL_TEXT, LV_SYMBOL_VOLUME_MAX);
    lv_obj_set_pos(icon_sound, 906, 12);
    icon_wifi = dc_ui_label(header, &lv_font_montserrat_28, DC_COL_DIVIDER, LV_SYMBOL_WIFI);
    lv_obj_set_pos(icon_wifi, 860, 12);
    rule[1] = dc_ui_box(header, 846, 16, 1, 24, DC_COL_DIVIDER);

    status_text = dc_ui_label(header, &dc_font_22, DC_COL_TEXT_2, "");
    lv_obj_set_style_text_letter_space(status_text, 1, 0);
    lv_obj_align(status_text, LV_ALIGN_RIGHT_MID, -(DC_SCREEN_W - 830), 0);
    status_dot = dc_ui_box(header, 0, 0, 10, 10, DC_COL_TEXT_2);
    lv_obj_set_style_radius(status_dot, 5, 0);

    step_text = dc_ui_label(header, &dc_font_28, DC_COL_TEXT_2, "");
    lv_obj_align(step_text, LV_ALIGN_RIGHT_MID, -28, 0);
}

/* The steps drawn by dc_ui_wifi.c, and the choice that leads to them. */
static bool wifi_step(dc_setup_step_t s)
{
    return s >= DC_SETUP_WIFI && s <= DC_SETUP_WIFI_JOIN;
}

static void update_header(void)
{
    const dc_app_t *app = dc_ui_app;
    bool setup = app->phase == DC_PHASE_SETUP;

    const char *name = "SPINDLE SPEED";
    if (setup) name = app->setup_single && wifi_step(app->setup_step) ? "WI-FI" : "SETUP";
    else if (app->screen == DC_SCREEN_FEEDS) name = "FEEDS & THREADS";
    else if (app->screen == DC_SCREEN_SYSTEM) name = "SYSTEM";
    dc_ui_text(title, name);

    lv_obj_t *run_only[] = { status_dot, status_text, icon_wifi, icon_sound, units, rule[0], rule[1] };
    for (unsigned i = 0; i < sizeof run_only / sizeof run_only[0]; i++) {
        if (setup) lv_obj_add_flag(run_only[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_remove_flag(run_only[i], LV_OBJ_FLAG_HIDDEN);
    }
    if (setup) {
        static const uint8_t number[DC_SETUP_STEP_COUNT] = { 0, 1, 2, 2, 2, 2, 3, 4 };
        char buf[24];
        if (app->setup_single) buf[0] = 0;
        else if (number[app->setup_step] == 0) snprintf(buf, sizeof buf, "4 short steps");
        else snprintf(buf, sizeof buf, "Step %u of 4", (unsigned)number[app->setup_step]);
        dc_ui_text(step_text, buf);
        lv_obj_remove_flag(step_text, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_add_flag(step_text, LV_OBJ_FLAG_HIDDEN);

    /* Pickup health only; whether the speed is on target is the cue strip's job. */
    const char *text = "NO PICKUP";
    uint32_t color = DC_COL_TEXT_2;
    switch (app->reading.health) {
    case DC_TACH_LIVE:      text = "LIVE"; color = DC_COL_GREEN; break;
    case DC_TACH_WEAK:      text = "WEAK SIGNAL"; color = DC_COL_ORANGE; break;
    case DC_TACH_STOPPED:   text = "STOPPED"; color = DC_COL_TEXT_2; break;
    case DC_TACH_LOST:
    case DC_TACH_UNPLUGGED: text = "NO SIGNAL"; color = DC_COL_RED; break;
    default: break;
    }
    dc_ui_text(status_text, text);
    dc_ui_color(status_text, color);
    lv_obj_set_style_bg_color(status_dot, lv_color_hex(color), 0);
    lv_obj_update_layout(status_text);
    lv_obj_align_to(status_dot, status_text, LV_ALIGN_OUT_LEFT_MID, -8, 1);

    dc_ui_text(icon_sound, app->settings.muted ? LV_SYMBOL_MUTE : LV_SYMBOL_VOLUME_MAX);
    dc_ui_color(icon_sound, app->settings.muted ? DC_COL_ORANGE : DC_COL_TEXT);
    dc_ui_color(icon_wifi, app->wifi.connected ? DC_COL_TEXT : DC_COL_DIVIDER); /* dimmed, not a fault */
    dc_ui_text(units, app->settings.units == DC_UNITS_MM ? "MM" : "IN");
}

/* ---- footer: what each control does right now -------------------------- */

static void key_tapped(lv_event_t *e)
{
    dc_ui_send((dc_input_t)(intptr_t)lv_event_get_user_data(e), 0);
}

static void turn_tapped(lv_event_t *e)
{
    dc_ui_send(DC_IN_TURN, (int)(intptr_t)lv_event_get_user_data(e));
}

static lv_obj_t *tap_zone(lv_obj_t *parent, int x, int y, int w, int h, lv_event_cb_t cb, intptr_t data)
{
    lv_obj_t *z = lv_obj_create(parent);
    lv_obj_remove_style_all(z);
    lv_obj_set_pos(z, x, y);
    lv_obj_set_size(z, w, h);
    lv_obj_add_flag(z, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(z, cb, LV_EVENT_CLICKED, (void *)data);
    return z;
}

static void build_footer(void)
{
    static const dc_input_t key_input[4] = { DC_IN_MODE, DC_IN_MATL, DC_IN_SET, DC_IN_MUTE };
    int y = DC_SCREEN_H - DC_FOOTER_H;
    footer = dc_ui_box(lv_layer_top(), 0, y, DC_SCREEN_W, DC_FOOTER_H, DC_COL_SURFACE);

    for (int i = 0; i < 4; i++) {
        dc_cell_t c = dc_control_cell((dc_control_t)i);
        int x = c.center_px - c.width_px / 2;
        dc_ui_box(footer, x, 0, c.width_px, 3, DC_COL_TEXT_2);
        key_label[i] = dc_ui_label(footer, &dc_font_22, DC_COL_TEXT, "");
        lv_obj_set_width(key_label[i], c.width_px);
        lv_obj_set_style_text_align(key_label[i], LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(key_label[i], x, 18);
        tap_zone(footer, x, 0, c.width_px, DC_FOOTER_H, key_tapped, key_input[i]);
    }

    /* The knob gets two lines: what turning does and what pushing does. */
    dc_cell_t k = dc_control_cell(DC_CTL_KNOB);
    int x = k.center_px - k.width_px / 2;
    dc_ui_box(footer, x, 0, k.width_px, 3, DC_COL_ORANGE);
    turn_tag = dc_ui_label(footer, &dc_font_22, DC_COL_ORANGE, "TURN");
    lv_obj_set_pos(turn_tag, x + 44, 6);
    turn_label = dc_ui_label(footer, &dc_font_22, DC_COL_TEXT, "");
    lv_obj_set_pos(turn_label, x + 104, 6);
    push_tag = dc_ui_label(footer, &dc_font_22, DC_COL_ORANGE, "PUSH");
    lv_obj_set_pos(push_tag, x + 44, 31);
    push_label = dc_ui_label(footer, &dc_font_22, DC_COL_TEXT, "");
    lv_obj_set_pos(push_label, x + 104, 31);

    /* For touch: tapping the cell pushes; the - and + ends turn one detent. */
    tap_zone(footer, x + 40, 0, k.width_px - 80, DC_FOOTER_H, key_tapped, DC_IN_PUSH);
    turn_minus = dc_ui_label(footer, &dc_font_38, DC_COL_ORANGE, "\xE2\x88\x92");
    lv_obj_set_pos(turn_minus, x + 10, 8);
    turn_plus = dc_ui_label(footer, &dc_font_38, DC_COL_ORANGE, "+");
    lv_obj_set_pos(turn_plus, x + k.width_px - 28, 8);
    tap_zone(footer, x, 0, 40, DC_FOOTER_H, turn_tapped, -1);
    tap_zone(footer, x + k.width_px - 40, 0, 40, DC_FOOTER_H, turn_tapped, 1);
}

static void set_prompt(lv_obj_t *label, const char *text)
{
    const char *shown = text ? text : "\xE2\x80\x93"; /* a dash: this control does nothing here */
    if (strcmp(lv_label_get_text(label), shown) == 0) return;
    lv_label_set_text(label, shown);
    dc_ui_color(label, text ? DC_COL_TEXT : DC_COL_DIVIDER);
    lv_obj_fade_in(label, DC_ANIM_FOCUS_MS, 0);
}

static void update_footer(void)
{
    dc_softkeys_t k = dc_softkeys(dc_app_context(dc_ui_app), dc_ui_app->settings.muted);
    for (int i = 0; i < 4; i++) set_prompt(key_label[i], k.key[i]);
    set_prompt(turn_label, k.turn);
    set_prompt(push_label, k.push);
    dc_ui_color(turn_tag, k.turn ? DC_COL_ORANGE : DC_COL_DIVIDER);
    dc_ui_color(push_tag, k.push ? DC_COL_ORANGE : DC_COL_DIVIDER);
    if (k.turn) {
        lv_obj_remove_flag(turn_minus, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(turn_plus, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(turn_minus, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(turn_plus, LV_OBJ_FLAG_HIDDEN);
    }
}

/* ---- start-up logo ----------------------------------------------------- */

static void build_boot(lv_obj_t *scr)
{
    lv_obj_t *logo = lv_image_create(scr);
    lv_image_set_src(logo, &dc_img_logo);
    lv_obj_align(logo, LV_ALIGN_CENTER, 0, -10);
    lv_obj_fade_in(logo, 500, 150);
    lv_obj_t *line = dc_ui_box(scr, 232, 372, 560, 2, DC_COL_DIVIDER);
    lv_obj_fade_in(line, 400, 500);
    char text[64];
    snprintf(text, sizeof text, "%s  \xC2\xB7  VERSION " DC_VERSION, dc_ui_app->machine->title);
    lv_obj_t *sub = dc_ui_label(scr, &dc_font_22, DC_COL_TEXT_2, text);
    lv_obj_set_style_text_letter_space(sub, 3, 0);
    lv_obj_align(sub, LV_ALIGN_CENTER, 0, 100);
    lv_obj_fade_in(sub, 400, 700);
}

/* ---- the two simple screens ------------------------------------------- */

static lv_obj_t *row(lv_obj_t *scr, int y, const char *name)
{
    lv_obj_t *n = dc_ui_label(scr, &dc_font_28, DC_COL_TEXT_2, name);
    lv_obj_set_pos(n, 48, y + 6);
    lv_obj_t *v = dc_ui_label(scr, &dc_font_38, DC_COL_TEXT, "");
    lv_obj_set_pos(v, 380, y);
    dc_ui_box(scr, 48, y + 58, DC_SCREEN_W - 96, 1, DC_COL_DIVIDER);
    return v;
}

/* The rows the knob can pick sit in frames; the picked one is orange. */
static lv_obj_t *sys_frame[DC_SYSTEM_CHOICES], *sys_setup, *sys_hint;
static const lv_style_prop_t SYS_PROPS[] = { LV_STYLE_BG_COLOR, LV_STYLE_BORDER_COLOR, 0 };
static lv_style_transition_dsc_t sys_fade;

/* Touching a row does what turning the knob to it and pushing does. */
static void choice_tapped(lv_event_t *e)
{
    int want = (int)(intptr_t)lv_event_get_user_data(e);
    if (dc_app_context(dc_ui_app) != DC_CTX_SYSTEM) return;
    /* One row a turn, however far the knob went. */
    for (int i = 0; i < DC_SYSTEM_CHOICES && dc_ui_app->system_choice != want; i++) {
        dc_ui_send(DC_IN_TURN, want > dc_ui_app->system_choice ? 1 : -1);
    }
    if (dc_ui_app->system_choice == want) dc_ui_send(DC_IN_PUSH, 0);
}

static lv_obj_t *choice_row(lv_obj_t *scr, int i, int y, const char *name)
{
    sys_frame[i] = dc_ui_box(scr, 36, y - 8, DC_SCREEN_W - 72, 64, DC_COL_SURFACE);
    lv_obj_set_style_radius(sys_frame[i], 8, 0);
    lv_obj_set_style_border_width(sys_frame[i], 2, 0);
    lv_obj_set_style_transition(sys_frame[i], &sys_fade, 0);
    lv_obj_add_flag(sys_frame[i], LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(sys_frame[i], choice_tapped, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    lv_obj_t *n = dc_ui_label(scr, &dc_font_28, DC_COL_TEXT_2, name);
    lv_obj_set_pos(n, 56, y + 6);
    lv_obj_t *v = dc_ui_label(scr, &dc_font_38, DC_COL_TEXT, "");
    lv_obj_set_pos(v, 380, y);
    return v;
}

static void build_system(lv_obj_t *scr)
{
    lv_style_transition_dsc_init(&sys_fade, SYS_PROPS, lv_anim_path_ease_out, DC_ANIM_FOCUS_MS, 0, NULL);
    lv_obj_t *v = row(scr, DC_BODY_Y + 8, "Version");
    lv_label_set_text(v, DC_VERSION);
    v = row(scr, DC_BODY_Y + 72, "Machine");
    lv_label_set_text(v, dc_ui_app->machine->name);
    sys_signal = row(scr, DC_BODY_Y + 136, "Missed pulses");
    sys_pickup = choice_row(scr, 0, DC_BODY_Y + 218, "Spindle pickup");
    sys_wifi = choice_row(scr, 1, DC_BODY_Y + 290, "Wi-Fi");
    lv_obj_set_width(sys_wifi, DC_SCREEN_W - 380 - 56);
    lv_obj_set_height(sys_wifi, lv_font_get_line_height(&dc_font_38));
    lv_label_set_long_mode(sys_wifi, LV_LABEL_LONG_DOT);
    sys_setup = choice_row(scr, 2, DC_BODY_Y + 362, "First-time setup");
    sys_hint = dc_ui_label(scr, &dc_font_28, DC_COL_ORANGE, "");
    lv_obj_set_pos(sys_hint, 56, DC_BODY_Y + 432);
}

static void update_system(void)
{
    const dc_app_t *app = dc_ui_app;
    char buf[64], name[DC_WIFI_NAME_MAX + 1];
    snprintf(buf, sizeof buf, "%u since power-up", (unsigned)app->reading.missed_total);
    dc_ui_text(sys_signal, buf);

    if (app->settings.pickup_ppr == 1) snprintf(buf, sizeof buf, "1 magnet per turn");
    else if (app->settings.pickup_ppr) snprintf(buf, sizeof buf, "%u magnets per turn", (unsigned)app->settings.pickup_ppr);
    else snprintf(buf, sizeof buf, "Not set up");
    dc_ui_text(sys_pickup, buf);
    dc_ui_text(sys_setup, "Done");
    dc_wifi_show_name(name, sizeof name, app->wifi.name);
    if (!app->wifi.saved) snprintf(buf, sizeof buf, "Not set up");
    else snprintf(buf, sizeof buf, app->wifi.connected ? "On %s" : "%s, not connected", name);
    dc_ui_text(sys_wifi, buf);

    if (app->system_choice == 1) dc_ui_text(sys_hint, app->wifi.saved ? "Push the knob to change the network, or to forget it."
                                                                      : "Push the knob to choose a network.");
    else if (app->system_choice == 2) dc_ui_text(sys_hint, "Push the knob to run first-time setup again.");
    else if (app->settings.pickup_ppr) dc_ui_text(sys_hint, "Push the knob to check the pickup again, or to forget it.");
    else dc_ui_text(sys_hint, "Push the knob to set the pickup up.");
    for (int i = 0; i < DC_SYSTEM_CHOICES; i++) {
        bool on = app->system_choice == i;
        lv_obj_set_style_border_color(sys_frame[i], lv_color_hex(on ? DC_COL_ORANGE : DC_COL_DIVIDER), 0);
        lv_obj_set_style_bg_color(sys_frame[i], lv_color_hex(on ? DC_COL_ORANGE_BG : DC_COL_BG), 0);
    }
}

/* ---- full reset, asked for by holding MODE and MUTE at power-on ----------- */

static lv_obj_t *reset_title, *reset_body;

static void build_reset(lv_obj_t *scr)
{
    reset_title = dc_ui_label(scr, &dc_font_54, DC_COL_ORANGE, "");
    lv_obj_set_pos(reset_title, 64, 120);
    reset_body = dc_ui_label(scr, &dc_font_38, DC_COL_TEXT, "");
    lv_obj_set_width(reset_body, DC_SCREEN_W - 128);
    lv_label_set_long_mode(reset_body, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_line_space(reset_body, 8, 0);
    lv_obj_set_pos(reset_body, 64, 220);
}

static void update_reset(void)
{
    const dc_app_t *app = dc_ui_app;
    char buf[200];
    if (app->reset_done) {
        dc_ui_text(reset_title, "Everything is erased");
        dc_ui_text(reset_body, "Let go of the buttons. Dead Center will start with first-time setup.");
        return;
    }
    dc_ui_text(reset_title, "Erase everything?");
    snprintf(buf, sizeof buf,
             "Keep holding MODE and MUTE for %u more second%s to erase every setting and start over.\n\n"
             "Let go now to keep everything as it is.",
             (unsigned)app->reset_left_s, app->reset_left_s == 1 ? "" : "s");
    dc_ui_text(reset_body, buf);
}

/* ---- the gearbox chart ---------------------------------------------------- */

#define CHART_LEFT 48
#define CHART_GAP  14

static lv_obj_t *chart_caption, *chart_value, *chart_unit, *chart_sub, *chart_lever[DC_CHART_CONTROLS_MAX], *chart_place;

static void build_feeds(lv_obj_t *scr)
{
    /* The levers, their names and the notes are the machine's own. */
    const dc_chart_t *chart = &dc_ui_app->machine->chart;
    int controls = chart->control_count;
    if (controls < 1) return;
    chart_caption = dc_ui_label(scr, &dc_font_28, DC_COL_TEXT_2, "");
    lv_obj_set_style_text_letter_space(chart_caption, 2, 0);
    lv_obj_set_pos(chart_caption, 48, DC_BODY_Y + 18);
    chart_value = dc_ui_label(scr, &dc_font_110, DC_COL_TEXT, "");
    lv_obj_set_pos(chart_value, 44, DC_BODY_Y + 52);
    chart_unit = dc_ui_label(scr, &dc_font_38, DC_COL_TEXT_2, "");
    chart_sub = dc_ui_label(scr, &dc_font_28, DC_COL_TEXT_2, "");
    lv_obj_align(chart_sub, LV_ALIGN_TOP_RIGHT, -48, DC_BODY_Y + 110);
    chart_place = dc_ui_label(scr, &dc_font_22, DC_COL_TEXT_2, "");
    lv_obj_align(chart_place, LV_ALIGN_TOP_RIGHT, -48, DC_BODY_Y + 22);

    /* The controls, left to right as the manual lists them, sharing the row. */
    int width = (DC_SCREEN_W - 2 * CHART_LEFT - (controls - 1) * CHART_GAP) / controls;
    for (int i = 0; i < controls; i++) {
        lv_obj_t *box = dc_ui_box(scr, CHART_LEFT + i * (width + CHART_GAP), DC_BODY_Y + 190, width, 196, DC_COL_SURFACE);
        lv_obj_set_style_radius(box, 8, 0);
        lv_obj_set_style_border_width(box, 1, 0);
        lv_obj_set_style_border_color(box, lv_color_hex(DC_COL_DIVIDER), 0);
        lv_obj_t *n = dc_ui_label(box, &dc_font_22, DC_COL_TEXT_2, chart->control[i]);
        lv_obj_set_style_text_letter_space(n, 2, 0);
        lv_obj_align(n, LV_ALIGN_TOP_MID, 0, 14);
        chart_lever[i] = dc_ui_label(box, &dc_font_110, DC_COL_ORANGE, "");
        lv_obj_align(chart_lever[i], LV_ALIGN_CENTER, 0, 16);
    }
    if (chart->note) {
        lv_obj_t *note = dc_ui_label(scr, &dc_font_28, DC_COL_TEXT, chart->note);
        lv_obj_set_pos(note, 48, DC_BODY_Y + 408);
    }
    lv_obj_t *hint = dc_ui_label(scr, &dc_font_22, DC_COL_TEXT_2, "Turn the knob to go through the chart.");
    lv_obj_set_pos(hint, 48, DC_BODY_Y + 446);
}

static void update_feeds(void)
{
    const dc_app_t *app = dc_ui_app;
    const dc_chart_t *chart = &app->machine->chart;
    const dc_gear_t *g = dc_gear(app->machine, app->chart_index);
    char buf[64];
    if (!g) return;

    dc_ui_text(chart_caption, app->chart_threads ? "THREADS PER INCH" : "FEED PER REVOLUTION");
    dc_ui_text(chart_value, app->chart_threads ? g->tpi : g->feed);
    dc_ui_text(chart_unit, app->chart_threads ? "TPI" : "in/rev");
    lv_obj_update_layout(chart_value);
    lv_obj_align_to(chart_unit, chart_value, LV_ALIGN_OUT_RIGHT_BOTTOM, 14, -14);
    if (app->chart_threads) {
        dc_ui_text(chart_sub, chart->thread_note ? chart->thread_note : "");
    } else if (chart->cross_den) {
        /* Where the chart plate states the cross feed as a share of the feed. */
        uint32_t cross = dc_gear_cross_feed_millionths(app->machine, app->chart_index);
        if (cross % 100 == 0) snprintf(buf, sizeof buf, "%s: .%04u in/rev", chart->cross_label, (unsigned)(cross / 100));
        else snprintf(buf, sizeof buf, "%s: .%05u in/rev", chart->cross_label, (unsigned)((cross + 5) / 10));
        dc_ui_text(chart_sub, buf);
    } else {
        dc_ui_text(chart_sub, "");
    }
    lv_obj_align(chart_sub, LV_ALIGN_TOP_RIGHT, -48, DC_BODY_Y + 110);
    snprintf(buf, sizeof buf, "Setting %u of %u", (unsigned)app->chart_index + 1, (unsigned)dc_gear_count(app->machine));
    dc_ui_text(chart_place, buf);
    lv_obj_align(chart_place, LV_ALIGN_TOP_RIGHT, -48, DC_BODY_Y + 22);

    for (int i = 0; i < chart->control_count; i++) {
        dc_ui_text(chart_lever[i], g->at[i]);
        lv_obj_align(chart_lever[i], LV_ALIGN_CENTER, 0, 16);
    }
}

/* ---- screen manager ---------------------------------------------------- */

static int view_key(void)
{
    const dc_app_t *app = dc_ui_app;
    if (app->phase == DC_PHASE_BOOT) return app->reset_prompt ? 1 : 0;
    if (app->phase == DC_PHASE_SETUP) return 10 + (int)app->setup_step;
    return 20 + (int)app->screen;
}

static void show_view(int key)
{
    lv_obj_t *scr = dc_ui_new_screen();
    if (key == 0) build_boot(scr);
    else if (key == 1) { build_reset(scr); update_reset(); }
    else if (key >= 10 + DC_SETUP_WIFI_LIST && key <= 10 + DC_SETUP_WIFI_JOIN) {
        dc_ui_wifi_build(scr, (dc_setup_step_t)(key - 10));
    } else if (key < 20) dc_ui_setup_build(scr, (dc_setup_step_t)(key - 10));
    else if (key == 20 + DC_SCREEN_FEEDS) { build_feeds(scr); update_feeds(); }
    else if (key == 20 + DC_SCREEN_SYSTEM) build_system(scr);
    else dc_ui_spindle_build(scr);

    bool chrome = key > 1; /* the header and footer wait until start-up is over */
    if (chrome && lv_obj_has_flag(header, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_remove_flag(header, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(footer, LV_OBJ_FLAG_HIDDEN);
        lv_obj_fade_in(header, DC_ANIM_SCREEN_MS, 0);
        lv_obj_fade_in(footer, DC_ANIM_SCREEN_MS, 0);
    } else if (!chrome) {
        lv_obj_add_flag(header, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(footer, LV_OBJ_FLAG_HIDDEN);
    }
    if (view < 0) lv_screen_load(scr);
    else lv_screen_load_anim(scr, LV_SCR_LOAD_ANIM_FADE_IN, view == 0 ? 220 : DC_ANIM_SCREEN_MS, 0, true);
    view = key;
}

void dc_ui_init(dc_app_t *app, uint64_t (*now_us)(void))
{
    dc_ui_app = app;
    now_cb = now_us;
    view = -1;
    lv_obj_clean(lv_layer_top());
    build_header();
    build_footer();
    boot_started_ms = lv_tick_get();
    show_view(view_key());
}

void dc_ui_update(void)
{
    if (dc_ui_app->phase == DC_PHASE_BOOT && lv_tick_elaps(boot_started_ms) >= DC_BOOT_MS) {
        dc_app_boot_done(dc_ui_app);
    }
    int key = view_key();
    if (key != view) show_view(key);
    if (key == 1) update_reset();
    if (key <= 1) return;

    update_header();
    update_footer();
    if (key >= 10 + DC_SETUP_WIFI_LIST && key <= 10 + DC_SETUP_WIFI_JOIN) dc_ui_wifi_update();
    else if (key < 20) dc_ui_setup_update();
    else if (key == 20 + DC_SCREEN_SPINDLE) dc_ui_spindle_update();
    else if (key == 20 + DC_SCREEN_SYSTEM) update_system();
    else if (key == 20 + DC_SCREEN_FEEDS) update_feeds();
}
