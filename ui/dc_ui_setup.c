/* First-time setup: one plain instruction per screen, in the order a person
 * would do things at the lathe. */
#include "dc_ui_priv.h"

#include <stdio.h>

#define LEFT 64
#define WIDE (DC_SCREEN_W - 2 * LEFT)

static dc_setup_step_t built;
static lv_obj_t *heading, *body;
static lv_obj_t *chip[6], *chip_text[6];   /* controls step */
static lv_obj_t *option[DC_WIFI_CHOICES], *option_text[DC_WIFI_CHOICES], *option_note[DC_WIFI_CHOICES]; /* Wi-Fi step */
static lv_obj_t *dot[DC_PICKUP_MAGNETS_MAX], *count; /* pickup step */

static const lv_style_prop_t FADE_PROPS[] = { LV_STYLE_BG_COLOR, LV_STYLE_BORDER_COLOR, 0 };
static lv_style_transition_dsc_t fade;

static lv_obj_t *paragraph(lv_obj_t *scr, int y, const lv_font_t *font, uint32_t color, const char *text)
{
    lv_obj_t *l = dc_ui_label(scr, font, color, text);
    lv_obj_set_width(l, WIDE);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_line_space(l, 6, 0);
    lv_obj_set_pos(l, LEFT, y);
    return l;
}

/* A numbered instruction: a round badge and one sentence. */
static void numbered(lv_obj_t *scr, int y, int number, const char *text)
{
    char n[4];
    lv_obj_t *badge = dc_ui_box(scr, LEFT, y, 44, 44, DC_COL_SURFACE);
    lv_obj_set_style_radius(badge, 22, 0);
    lv_obj_set_style_border_width(badge, 2, 0);
    lv_obj_set_style_border_color(badge, lv_color_hex(DC_COL_ORANGE), 0);
    snprintf(n, sizeof n, "%d", number);
    lv_obj_t *nl = dc_ui_label(badge, &dc_font_28, DC_COL_TEXT, n);
    lv_obj_center(nl);
    lv_obj_t *l = dc_ui_label(scr, &dc_font_28, DC_COL_TEXT, text);
    lv_obj_set_width(l, WIDE - 64);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(l, LEFT + 64, y + 4);
}

static void option_tapped(lv_event_t *e)
{
    /* Touch: tapping a choice selects it and confirms it, like turn then push. */
    int want = (int)(intptr_t)lv_event_get_user_data(e);
    int have = (int)dc_ui_app->wifi_choice;
    if (want != have) dc_ui_send(DC_IN_TURN, want - have);
    dc_ui_send(DC_IN_PUSH, 0);
}

void dc_ui_setup_build(lv_obj_t *scr, dc_setup_step_t step)
{
    static const char *const names[6] = { "MODE", "MATL", "SET", "MUTE", "TURN", "PUSH" };
    const dc_machine_t *m = dc_ui_app->machine;
    char buf[128];
    int top = DC_BODY_Y + 34;
    built = step;
    lv_style_transition_dsc_init(&fade, FADE_PROPS, lv_anim_path_ease_out, DC_ANIM_STATUS_MS, 0, NULL);
    heading = dc_ui_label(scr, &dc_font_54, DC_COL_TEXT, "");
    lv_obj_set_pos(heading, LEFT, top);
    body = NULL;

    switch (step) {
    case DC_SETUP_WELCOME:
        lv_label_set_text(heading, "Welcome to Dead Center");
        snprintf(buf, sizeof buf, "Let's get it ready for the %s. It takes about two minutes.", m->word_machine);
        paragraph(scr, top + 90, &dc_font_38, DC_COL_TEXT, buf);
        paragraph(scr, top + 210, &dc_font_28, DC_COL_TEXT_2,
                  "The bottom row of the screen always says what each button and the knob do right now. "
                  "You can change anything later.");
        paragraph(scr, top + 330, &dc_font_38, DC_COL_ORANGE, "Push the orange knob to start.");
        break;

    case DC_SETUP_CONTROLS:
        body = paragraph(scr, top + 80, &dc_font_28, DC_COL_TEXT_2, "");
        for (int i = 0; i < 6; i++) {
            chip[i] = dc_ui_box(scr, LEFT + i * 150, top + 190, 134, 110, DC_COL_SURFACE);
            lv_obj_set_style_radius(chip[i], 8, 0);
            lv_obj_set_style_border_width(chip[i], 2, 0);
            lv_obj_set_style_border_color(chip[i], lv_color_hex(DC_COL_DIVIDER), 0);
            lv_obj_set_style_transition(chip[i], &fade, 0);
            lv_obj_t *n = dc_ui_label(chip[i], &dc_font_38, DC_COL_TEXT, names[i]);
            lv_obj_align(n, LV_ALIGN_TOP_MID, 0, 12);
            chip_text[i] = dc_ui_label(chip[i], &dc_font_22, DC_COL_TEXT_2, "");
            lv_obj_align(chip_text[i], LV_ALIGN_BOTTOM_MID, 0, -12);
        }
        break;

    case DC_SETUP_WIFI:
        lv_label_set_text(heading, "Wi-Fi, for updates only");
        paragraph(scr, top + 80, &dc_font_28, DC_COL_TEXT_2,
                  "Dead Center uses Wi-Fi only to fetch new versions of itself. "
                  "Everything else works without it.");
        for (int i = 0; i < DC_WIFI_CHOICES; i++) {
            option[i] = dc_ui_box(scr, LEFT, top + 190 + i * 96, WIDE, 80, DC_COL_SURFACE);
            lv_obj_set_style_radius(option[i], 8, 0);
            lv_obj_set_style_border_width(option[i], 2, 0);
            lv_obj_set_style_transition(option[i], &fade, 0);
            lv_obj_add_flag(option[i], LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_event_cb(option[i], option_tapped, LV_EVENT_CLICKED, (void *)(intptr_t)i);
            option_text[i] = dc_ui_label(option[i], &dc_font_38, DC_COL_TEXT, "Choose a network");
            lv_obj_set_size(option_text[i], 600, lv_font_get_line_height(&dc_font_38)); /* network names can be long */
            lv_label_set_long_mode(option_text[i], LV_LABEL_LONG_DOT);
            option_note[i] = dc_ui_label(option[i], &dc_font_22, DC_COL_TEXT_2, "You'll need its password");
        }
        break;

    case DC_SETUP_PICKUP:
        body = paragraph(scr, top + 80, &dc_font_28, DC_COL_TEXT_2, "");
        numbered(scr, top + 130, 1, "Plug the spindle pickup into the socket marked SPINDLE.");
        snprintf(buf, sizeof buf, "With the %s switched off, turn the %s one full turn by hand.", m->word_machine,
                 m->word_hand_turn);
        numbered(scr, top + 190, 2, buf);
        for (int i = 0; i < DC_PICKUP_MAGNETS_MAX; i++) {
            dot[i] = dc_ui_box(scr, LEFT + i * 52, top + 262, 36, 36, DC_COL_SURFACE);
            lv_obj_set_style_radius(dot[i], 18, 0);
            lv_obj_set_style_border_width(dot[i], 2, 0);
            lv_obj_set_style_border_color(dot[i], lv_color_hex(DC_COL_DIVIDER), 0);
            lv_obj_set_style_transition(dot[i], &fade, 0);
        }
        count = dc_ui_label(scr, &dc_font_38, DC_COL_TEXT, "");
        lv_obj_set_pos(count, LEFT, top + 312);
        snprintf(buf, sizeof buf,
                 "The standard collar has %u magnet%s. If yours has a different number, turn the knob to set it.",
                 (unsigned)m->pickup_magnets, m->pickup_magnets == 1 ? "" : "s");
        paragraph(scr, top + 368, &dc_font_22, DC_COL_TEXT_2, buf);
        break;

    default: /* DC_SETUP_DONE */
        lv_label_set_text(heading, "All set");
        body = paragraph(scr, top + 90, &dc_font_38, DC_COL_TEXT, "");
        paragraph(scr, top + 210, &dc_font_28, DC_COL_TEXT_2,
                  "MODE moves between screens. The bottom row always says what each control does. "
                  "To come back here, choose First-time setup on the System screen.");
        paragraph(scr, top + 330, &dc_font_38, DC_COL_ORANGE, "Push the knob to finish.");
        break;
    }
    dc_ui_setup_update();
}

void dc_ui_setup_update(void)
{
    const dc_app_t *app = dc_ui_app;
    if (app->phase != DC_PHASE_SETUP || app->setup_step != built) return;
    char buf[64], ready[96], name[DC_WIFI_NAME_MAX + 1];

    switch (built) {
    case DC_SETUP_CONTROLS: {
        /* Chips read left to right like the controls; this maps each to its dc_input_t bit. */
        static const uint8_t bit[6] = { DC_IN_MODE, DC_IN_MATL, DC_IN_SET, DC_IN_MUTE, DC_IN_TURN, DC_IN_PUSH };
        bool all = app->controls_seen == DC_CONTROLS_ALL;
        dc_ui_text(heading, all ? "All six work" : "Try each control once");
        dc_ui_text(body, all ? "Push the knob to continue."
                             : "Press the four buttons, then turn the knob and push it. "
                               "Each one lights up here when it works.");
        dc_ui_color(body, all ? DC_COL_ORANGE : DC_COL_TEXT_2);
        for (int i = 0; i < 6; i++) {
            bool seen = (app->controls_seen >> bit[i]) & 1u;
            lv_obj_set_style_bg_color(chip[i], lv_color_hex(seen ? DC_COL_GREEN_BG : DC_COL_SURFACE), 0);
            lv_obj_set_style_border_color(chip[i], lv_color_hex(seen ? DC_COL_GREEN : DC_COL_DIVIDER), 0);
            dc_ui_text(chip_text[i], seen ? "Works" : "Waiting");
            dc_ui_color(chip_text[i], seen ? DC_COL_GREEN : DC_COL_TEXT_2);
            lv_obj_align(chip_text[i], LV_ALIGN_BOTTOM_MID, 0, -12);
        }
        break;
    }
    case DC_SETUP_WIFI:
        /* The second row depends on whether a network is already saved. */
        dc_wifi_show_name(name, sizeof name, app->wifi.name);
        if (!app->wifi.saved) snprintf(buf, sizeof buf, "Skip for now");
        else snprintf(buf, sizeof buf, app->setup_single ? "Forget %s" : "Keep %s", name);
        dc_ui_text(option_text[1], buf);
        dc_ui_text(option_note[1], !app->wifi.saved ? "You can do it later"
                                   : app->setup_single ? "Erases its password" : "");
        for (int i = 0; i < DC_WIFI_CHOICES; i++) {
            lv_obj_align(option_text[i], LV_ALIGN_LEFT_MID, 24, -2);
            lv_obj_align(option_note[i], LV_ALIGN_RIGHT_MID, -24, 0);
            bool on = app->wifi_choice == i;
            lv_obj_set_style_border_color(option[i], lv_color_hex(on ? DC_COL_ORANGE : DC_COL_DIVIDER), 0);
            lv_obj_set_style_bg_color(option[i], lv_color_hex(on ? DC_COL_ORANGE_BG : DC_COL_SURFACE), 0);
        }
        break;
    case DC_SETUP_PICKUP: {
        unsigned want = app->pickup_expect;
        unsigned seen = app->pickup_seen > want ? want : app->pickup_seen;
        bool ok = seen >= want;
        dc_ui_text(heading, ok ? "The pickup is working" : "Check the spindle pickup");
        snprintf(buf, sizeof buf, want == 1 ? "The magnet was seen. Push the knob to continue."
                                            : "All %u magnets were seen. Push the knob to continue.", want);
        dc_ui_text(body, ok ? buf : "This checks that every magnet on the collar is being read.");
        dc_ui_color(body, ok ? DC_COL_ORANGE : DC_COL_TEXT_2);
        for (unsigned i = 0; i < DC_PICKUP_MAGNETS_MAX; i++) {
            if (i < want) lv_obj_remove_flag(dot[i], LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(dot[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_bg_color(dot[i], lv_color_hex(i < seen ? DC_COL_GREEN : DC_COL_SURFACE), 0);
            lv_obj_set_style_border_color(dot[i], lv_color_hex(i < seen ? DC_COL_GREEN : DC_COL_DIVIDER), 0);
        }
        snprintf(buf, sizeof buf, "%u of %u magnet%s seen", seen, want, want == 1 ? "" : "s");
        dc_ui_text(count, buf);
        dc_ui_color(count, ok ? DC_COL_GREEN : DC_COL_TEXT);
        break;
    }
    case DC_SETUP_DONE:
        snprintf(ready, sizeof ready, "Dead Center is ready. Spindle speed shows as soon as the %s turns.",
                 app->machine->word_machine);
        dc_ui_text(body, app->settings.pickup_ppr
                             ? ready
                             : "Dead Center is ready. The spindle pickup still needs setting up; "
                               "it will offer to do that when you plug it in.");
        break;
    default:
        break;
    }
}
