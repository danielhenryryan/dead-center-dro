/* Wi-Fi: the networks in reach, the keyboard, and how joining went. */
#include "dc_ui_priv.h"

#include <stdio.h>
#include <string.h>

#define LEFT 64
#define WIDE (DC_SCREEN_W - 2 * LEFT)

/* The list */
#define ROWS    5
#define ROW_Y   (DC_BODY_Y + 92)
#define ROW_H   76
/* The keyboard */
#define KEY_X   17
#define KEY_Y   (DC_BODY_Y + 152)
#define KEY_DX  99
#define KEY_DY  82
#define KEY_GAP 7
#define KEYS_W  (DC_WIFI_KEY_COLS * KEY_DX - KEY_GAP)

static dc_setup_step_t built;
static lv_obj_t *heading, *body, *place;
static lv_obj_t *row[ROWS], *row_name[ROWS], *row_note[ROWS];
static lv_obj_t *key[DC_WIFI_KEYS], *key_text[DC_WIFI_KEYS], *field, *typed, *caret, *note;
static int shown_set, shown_key;

static lv_obj_t *frame(lv_obj_t *scr, int x, int y, int w, int h)
{
    lv_obj_t *o = dc_ui_box(scr, x, y, w, h, DC_COL_SURFACE);
    lv_obj_set_style_radius(o, 8, 0);
    lv_obj_set_style_border_width(o, 2, 0);
    lv_obj_set_style_border_color(o, lv_color_hex(DC_COL_DIVIDER), 0);
    return o;
}

static void light(lv_obj_t *o, bool on)
{
    lv_obj_set_style_border_color(o, lv_color_hex(on ? DC_COL_ORANGE : DC_COL_DIVIDER), 0);
    lv_obj_set_style_bg_color(o, lv_color_hex(on ? DC_COL_ORANGE_BG : DC_COL_SURFACE), 0);
}

static void show(lv_obj_t *o, bool on)
{
    if (on) lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
}

/* The first network on screen: the picked one is always in view. */
static int first_row(void)
{
    int pick = dc_ui_app->wifi.pick;
    return pick - pick % ROWS;
}

/* Touch: tapping something turns to it and pushes, as the knob would. */
static void row_tapped(lv_event_t *e)
{
    int want = first_row() + (int)(intptr_t)lv_event_get_user_data(e);
    int have = dc_ui_app->wifi.pick;
    if (dc_app_context(dc_ui_app) != DC_CTX_WIFI_LIST || want >= dc_ui_app->wifi.count) return;
    if (want != have) dc_ui_send(DC_IN_TURN, want - have);
    dc_ui_send(DC_IN_PUSH, 0);
}

static void key_tapped(lv_event_t *e)
{
    int want = (int)(intptr_t)lv_event_get_user_data(e);
    int have = dc_ui_app->wifi.key;
    if (dc_ui_app->setup_step != DC_SETUP_WIFI_PASS) return;
    if (want != have) dc_ui_send(DC_IN_TURN, want - have);
    dc_ui_send(DC_IN_PUSH, 0);
}

static void build_list(lv_obj_t *scr)
{
    heading = dc_ui_label(scr, &dc_font_54, DC_COL_TEXT, "");
    lv_obj_set_pos(heading, LEFT, DC_BODY_Y + 16);
    place = dc_ui_label(scr, &dc_font_28, DC_COL_TEXT_2, "");
    body = dc_ui_label(scr, &dc_font_38, DC_COL_TEXT, "");
    lv_obj_set_width(body, WIDE);
    lv_label_set_long_mode(body, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_line_space(body, 8, 0);
    lv_obj_set_pos(body, LEFT, DC_BODY_Y + 120);
    for (int i = 0; i < ROWS; i++) {
        row[i] = frame(scr, LEFT, ROW_Y + i * ROW_H, WIDE, ROW_H - 8);
        lv_obj_add_flag(row[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(row[i], row_tapped, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        row_name[i] = dc_ui_label(row[i], &dc_font_38, DC_COL_TEXT, "");
        lv_obj_set_width(row_name[i], 540);
        lv_label_set_long_mode(row_name[i], LV_LABEL_LONG_DOT);
        lv_obj_set_height(row_name[i], lv_font_get_line_height(&dc_font_38));
        lv_obj_align(row_name[i], LV_ALIGN_LEFT_MID, 20, -2);
        row_note[i] = dc_ui_label(row[i], &dc_font_28, DC_COL_TEXT_2, "");
    }
}

static void update_list(void)
{
    static const char *const strength[4] = { "", "Weak", "Fair", "Strong" };
    const dc_wifi_t *w = &dc_ui_app->wifi;
    char buf[80], name[DC_WIFI_NAME_MAX + 1];
    bool list = w->search == DC_WIFI_SEARCH_DONE && w->count;

    if (w->search == DC_WIFI_SEARCHING) {
        dc_ui_text(heading, "Looking for networks");
        dc_ui_text(body, "This takes a few seconds.");
    } else if (list) {
        dc_ui_text(heading, "Choose your network");
    } else if (w->search == DC_WIFI_SEARCH_FAILED) {
        dc_ui_text(heading, "The search didn't work");
        dc_ui_text(body, "Press SET to search again. If it keeps happening, switch Dead Center off and on.");
    } else {
        dc_ui_text(heading, "No networks found");
        dc_ui_text(body, "Check that the Wi-Fi router is switched on and in reach. Then press SET to search again.");
    }
    show(body, !list);
    show(place, list);
    if (list) {
        snprintf(buf, sizeof buf, "%u of %u", (unsigned)w->pick + 1, (unsigned)w->count);
        dc_ui_text(place, buf);
        lv_obj_align(place, LV_ALIGN_TOP_RIGHT, -LEFT, DC_BODY_Y + 36);
    }
    int first = first_row();
    for (int i = 0; i < ROWS; i++) {
        bool on = list && first + i < w->count;
        show(row[i], on);
        if (!on) continue;
        const dc_wifi_net_t *n = &w->net[first + i];
        dc_wifi_show_name(name, sizeof name, n->name);
        dc_ui_text(row_name[i], name);
        const char *needs = n->security == DC_WIFI_OPEN ? "no " : "";
        if (n->security == DC_WIFI_UNSUPPORTED) snprintf(buf, sizeof buf, "Can't be used");
        else snprintf(buf, sizeof buf, "%s \xC2\xB7 %spassword", strength[dc_wifi_strength(n->rssi)], needs);
        dc_ui_text(row_note[i], buf);
        lv_obj_align(row_note[i], LV_ALIGN_RIGHT_MID, -20, 0);
        light(row[i], first + i == w->pick);
    }
}

static void build_keys(lv_obj_t *scr)
{
    char name[DC_WIFI_NAME_MAX + 1], buf[64];
    dc_wifi_show_name(name, sizeof name, dc_ui_app->wifi.target.name);
    snprintf(buf, sizeof buf, "Password for %s", name);
    heading = dc_ui_label(scr, &dc_font_28, DC_COL_TEXT_2, buf);
    lv_obj_set_size(heading, 600, lv_font_get_line_height(&dc_font_28));
    lv_label_set_long_mode(heading, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(heading, KEY_X + 4, DC_BODY_Y + 12);
    note = dc_ui_label(scr, &dc_font_28, DC_COL_TEXT_2, "");

    field = frame(scr, KEY_X, DC_BODY_Y + 54, KEYS_W, 76);
    typed = dc_ui_label(field, &dc_font_54, DC_COL_TEXT, "");
    caret = dc_ui_box(field, 0, 0, 3, 50, DC_COL_ORANGE);

    for (int i = 0; i < DC_WIFI_KEYS; i++) {
        key[i] = frame(scr, KEY_X + i % DC_WIFI_KEY_COLS * KEY_DX, KEY_Y + i / DC_WIFI_KEY_COLS * KEY_DY,
                       KEY_DX - KEY_GAP, KEY_DY - KEY_GAP);
        lv_obj_add_flag(key[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(key[i], key_tapped, LV_EVENT_PRESSED, (void *)(intptr_t)i);
        key_text[i] = dc_ui_label(key[i], &dc_font_38, DC_COL_TEXT, "");
        lv_obj_center(key_text[i]);
    }
    shown_set = shown_key = -1;
}

static void update_keys(void)
{
    const dc_wifi_t *w = &dc_ui_app->wifi;
    char buf[64];
    if (strcmp(lv_label_get_text(typed), w->pass) != 0 || shown_set < 0) {
        lv_label_set_text(typed, w->pass);
        lv_obj_update_layout(typed);
        /* Once it is too long for the field, its end stays in view. */
        int width = lv_obj_get_width(typed), room = KEYS_W - 40;
        int x = width > room ? room - width : 0;
        lv_obj_align(typed, LV_ALIGN_LEFT_MID, 16 + x, -2);
        lv_obj_align(caret, LV_ALIGN_LEFT_MID, 16 + x + width + 3, 0);
    }
    if (w->pass_len < DC_WIFI_PASS_MIN) {
        snprintf(buf, sizeof buf, "%u typed, at least %u needed", (unsigned)w->pass_len, (unsigned)DC_WIFI_PASS_MIN);
    } else if (w->pass_len >= DC_WIFI_PASS_MAX) {
        snprintf(buf, sizeof buf, "%u typed, no room for more", (unsigned)w->pass_len);
    } else {
        snprintf(buf, sizeof buf, "%u typed. Press SET to connect", (unsigned)w->pass_len);
    }
    dc_ui_text(note, buf);
    dc_ui_color(note, w->pass_len < DC_WIFI_PASS_MIN ? DC_COL_TEXT_2 : DC_COL_ORANGE);
    lv_obj_align(note, LV_ALIGN_TOP_RIGHT, -(DC_SCREEN_W - KEY_X - KEYS_W) - 4, DC_BODY_Y + 12);

    if (shown_set != w->key_set) {
        for (int i = 0; i < DC_WIFI_KEYS; i++) {
            char c[2] = { dc_wifi_key_char(w->key_set, i), 0 };
            bool space = c[0] == ' ';
            lv_obj_set_style_text_font(key_text[i], space ? &dc_font_28 : &dc_font_38, 0);
            dc_ui_text(key_text[i], space ? "space" : c);
        }
        shown_set = w->key_set;
    }
    if (shown_key != w->key) {
        if (shown_key >= 0) light(key[shown_key], false);
        light(key[w->key], true);
        shown_key = w->key;
    }
}

static void build_join(lv_obj_t *scr)
{
    heading = dc_ui_label(scr, &dc_font_54, DC_COL_TEXT, "");
    lv_obj_set_pos(heading, LEFT, DC_BODY_Y + 34);
    body = dc_ui_label(scr, &dc_font_38, DC_COL_TEXT, "");
    lv_obj_set_width(body, WIDE);
    lv_label_set_long_mode(body, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_line_space(body, 8, 0);
    lv_obj_set_pos(body, LEFT, DC_BODY_Y + 124);
    note = dc_ui_label(scr, &dc_font_38, DC_COL_ORANGE, "");
    lv_obj_set_pos(note, LEFT, DC_BODY_Y + 364);
}

static void update_join(void)
{
    const dc_wifi_t *w = &dc_ui_app->wifi;
    const char *head = "Not connected", *next = "Push the knob to try again.";
    char name[DC_WIFI_NAME_MAX + 1], buf[240];
    uint32_t color = DC_COL_ORANGE;
    dc_wifi_show_name(name, sizeof name, w->target.name);

    switch (w->join) {
    case DC_WIFI_JOINING:
        head = "Connecting";
        color = DC_COL_TEXT;
        snprintf(buf, sizeof buf, "Joining %s. This can take a few moments.", name);
        next = "";
        break;
    case DC_WIFI_JOINED:
        head = "Connected";
        color = DC_COL_GREEN;
        snprintf(buf, sizeof buf, "Dead Center is on %s.", name);
        next = "Push the knob to continue.";
        break;
    case DC_WIFI_BAD_PASSWORD:
        if (w->target.security == DC_WIFI_OPEN) {
            snprintf(buf, sizeof buf, "%s turned the connection down. Check the router's settings.", name);
        } else {
            snprintf(buf, sizeof buf, "The password you entered is incorrect.");
        }
        break;
    case DC_WIFI_NOT_FOUND:
        snprintf(buf, sizeof buf, "%s can't be found any more. Check that the router is switched on and in reach.", name);
        break;
    case DC_WIFI_NO_ADDRESS:
        snprintf(buf, sizeof buf, "%s let Dead Center in but gave it no address. Switch the router off and on.", name);
        break;
    case DC_WIFI_CANNOT_JOIN:
        head = "This one can't be used";
        snprintf(buf, sizeof buf, "%s uses a kind of sign-in Dead Center doesn't have. Press MODE and choose another.", name);
        next = "";
        break;
    default:
        if (dc_wifi_check_password(w)) {
            snprintf(buf, sizeof buf, "Dead Center couldn't join %s. Check the password first. Then check that the router is in reach.", name);
        } else {
            snprintf(buf, sizeof buf, "Dead Center couldn't join %s. Check that the router is switched on and in reach.", name);
        }
        break;
    }
    dc_ui_text(heading, head);
    dc_ui_color(heading, color);
    dc_ui_text(body, buf);
    dc_ui_text(note, next);
}

void dc_ui_wifi_build(lv_obj_t *scr, dc_setup_step_t step)
{
    built = step;
    if (step == DC_SETUP_WIFI_LIST) build_list(scr);
    else if (step == DC_SETUP_WIFI_PASS) build_keys(scr);
    else build_join(scr);
    dc_ui_wifi_update();
}

void dc_ui_wifi_update(void)
{
    if (dc_ui_app->phase != DC_PHASE_SETUP || dc_ui_app->setup_step != built) return;
    if (built == DC_SETUP_WIFI_LIST) update_list();
    else if (built == DC_SETUP_WIFI_PASS) update_keys();
    else update_join();
}
