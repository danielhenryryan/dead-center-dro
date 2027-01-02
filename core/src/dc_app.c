#include "dc/dc_app.h"

#include <string.h>

#define SAVE_DELAY_US     1000000ULL /* settle time before settings are written */
#define STRAY_WINDOW_US   5000000ULL
#define PICKUP_BOUNCE_US  2000ULL

static void mark_dirty(dc_app_t *app, uint64_t now_us)
{
    app->dirty = true;
    app->dirty_since_us = now_us; /* each change starts the wait again */
}

static void start_tach(dc_app_t *app, uint64_t now_us)
{
    dc_tach_config_t cfg = dc_tach_default_config();
    cfg.pulses_per_rev = app->settings.pickup_ppr;
    dc_tach_init(&app->tach, &cfg, now_us);
}

void dc_app_init(dc_app_t *app, const dc_machine_t *machine, const dc_store_t *store, uint64_t now_us)
{
    memset(app, 0, sizeof *app);
    app->store = store;
    app->machine = machine ? machine : dc_machine_at(0);
    dc_settings_defaults(&app->settings, app->machine);
    if (store && store->load) {
        uint8_t buf[DC_SETTINGS_MAX_BYTES];
        size_t n = store->load(store->ctx, buf, sizeof buf);
        dc_settings_decode(&app->settings, app->machine, buf, n); /* leaves defaults on any fault */
    }
    app->phase = DC_PHASE_BOOT;
    app->chart_index = app->machine->chart.start;
    app->screen = (dc_screen_t)app->settings.last_screen;
    start_tach(app, now_us);
}

void dc_app_save_now(dc_app_t *app)
{
    app->dirty = false;
    if (!app->store || !app->store->save) return;
    uint8_t buf[DC_SETTINGS_MAX_BYTES];
    size_t n = dc_settings_encode(&app->settings, app->machine, buf, sizeof buf);
    if (n) app->store->save(app->store->ctx, buf, n);
}

void dc_app_boot_done(dc_app_t *app)
{
    if (app->phase != DC_PHASE_BOOT || app->reset_armed) return;
    if (app->settings.setup_done) {
        app->phase = DC_PHASE_RUN;
        app->screen = (dc_screen_t)app->settings.last_screen;
    } else {
        app->phase = DC_PHASE_SETUP;
        app->setup_step = DC_SETUP_WELCOME;
        app->setup_single = false;
        app->controls_seen = 0;
    }
}

dc_context_t dc_app_context(const dc_app_t *app)
{
    if (app->phase == DC_PHASE_BOOT) return app->reset_prompt ? DC_CTX_RESET : DC_CTX_BOOT;
    if (app->phase == DC_PHASE_SETUP) {
        switch (app->setup_step) {
        case DC_SETUP_WELCOME:    return DC_CTX_SETUP_WELCOME;
        case DC_SETUP_CONTROLS:   return app->controls_seen == DC_CONTROLS_ALL ? DC_CTX_SETUP_CONTROLS_DONE : DC_CTX_SETUP_CONTROLS;
        case DC_SETUP_WIFI:       return DC_CTX_SETUP_WIFI;
        case DC_SETUP_WIFI_LIST:
            if (app->wifi.search == DC_WIFI_SEARCHING) return DC_CTX_WIFI_SEARCHING;
            return app->wifi.count ? DC_CTX_WIFI_LIST : DC_CTX_WIFI_NONE;
        case DC_SETUP_WIFI_PASS:
            if (app->wifi.pass_len == 0) return DC_CTX_WIFI_PASS_EMPTY;
            return app->wifi.pass_len < DC_WIFI_PASS_MIN ? DC_CTX_WIFI_PASS_SHORT : DC_CTX_WIFI_PASS;
        case DC_SETUP_WIFI_JOIN:
            switch (app->wifi.join) {
            case DC_WIFI_JOINING:     return DC_CTX_WIFI_JOINING;
            case DC_WIFI_JOINED:      return DC_CTX_WIFI_JOINED;
            case DC_WIFI_CANNOT_JOIN: return DC_CTX_WIFI_REFUSED;
            default:                  return DC_CTX_WIFI_FAILED;
            }
        case DC_SETUP_PICKUP:
            if (app->pickup_seen >= app->pickup_expect) return DC_CTX_SETUP_PICKUP_OK;
            return app->setup_single ? DC_CTX_SETUP_PICKUP_REDO : DC_CTX_SETUP_PICKUP;
        default:                  return DC_CTX_SETUP_DONE;
        }
    }
    switch (app->screen) {
    case DC_SCREEN_FEEDS:  return app->chart_threads ? DC_CTX_THREADS : DC_CTX_FEEDS;
    case DC_SCREEN_SYSTEM: return DC_CTX_SYSTEM;
    default: break;
    }
    if (app->edit == DC_EDIT_TARGET) return DC_CTX_EDIT_TARGET;
    if (app->edit == DC_EDIT_DIA) return DC_CTX_EDIT_DIA;
    bool chart = dc_gear_count(app->machine) > 0;
    if (app->reading.health == DC_TACH_LOST) return chart ? DC_CTX_SPINDLE_LOST : DC_CTX_SPINDLE_PLAIN_LOST;
    if (app->pickup_found) return DC_CTX_SPINDLE_FOUND;
    return chart ? DC_CTX_SPINDLE : DC_CTX_SPINDLE_PLAIN;
}

static void show_screen(dc_app_t *app, dc_screen_t s, uint64_t now_us)
{
    app->screen = s;
    app->edit = DC_EDIT_NONE;
    if (app->settings.last_screen != (uint8_t)s) {
        app->settings.last_screen = (uint8_t)s;
        mark_dirty(app, now_us);
    }
}

static void begin_pickup_step(dc_app_t *app)
{
    app->setup_step = DC_SETUP_PICKUP;
    app->pickup_expect = app->settings.pickup_ppr ? app->settings.pickup_ppr : app->machine->pickup_magnets;
    app->pickup_seen = 0;
    app->pickup_last_us = 0;
}

static void leave_setup(dc_app_t *app, uint64_t now_us)
{
    app->phase = DC_PHASE_RUN;
    app->setup_single = false;
    app->pickup_found = false;
    app->stray_pulses = 0;
    show_screen(app, DC_SCREEN_SPINDLE, now_us);
}

/* Leaving the pickup step, with the pickup either proven or skipped. */
static void finish_pickup(dc_app_t *app, bool working, uint64_t now_us)
{
    app->settings.pickup_ppr = working ? app->pickup_expect : 0;
    start_tach(app, now_us);
    mark_dirty(app, now_us);
    if (app->setup_single) {
        app->pickup_dismissed = !working;
        leave_setup(app, now_us);
    } else {
        app->setup_step = DC_SETUP_DONE;
    }
}

/* Wi-Fi is done with, one way or another: on to the next step of setup, or
 * back to the System screen if it was opened from there. */
static void finish_wifi(dc_app_t *app, uint64_t now_us)
{
    dc_wifi_clear_password(&app->wifi);
    if (app->setup_single) {
        leave_setup(app, now_us);
        show_screen(app, DC_SCREEN_SYSTEM, now_us);
    } else {
        begin_pickup_step(app);
    }
}

static void open_wifi_list(dc_app_t *app, uint64_t now_us)
{
    app->setup_step = DC_SETUP_WIFI_LIST;
    dc_wifi_search(&app->wifi, now_us);
}

/* Back from the list, to wherever it was opened from. */
static void close_wifi_list(dc_app_t *app, uint64_t now_us)
{
    dc_wifi_clear_password(&app->wifi);
    if (app->setup_single && !app->wifi.saved) finish_wifi(app, now_us);
    else app->setup_step = DC_SETUP_WIFI;
}

/* What one detent is worth in each of the knob's three gears. A slow turn is
 * always the first; see dc_knob.h for how the others are reached. */
static const uint32_t RPM_STEP[DC_KNOB_GEARS] = { 5, 10, 25 };
static const uint32_t DIA_STEP[DC_KNOB_GEARS] = { 5, 25, 100 }; /* thousandths of an inch */

static void begin_edit(dc_app_t *app, dc_edit_t what, uint32_t value)
{
    app->edit = what;
    app->edit_value = value;
    dc_knob_reset(&app->knob);
}

static void setup_input(dc_app_t *app, dc_context_t ctx, dc_input_t in, int detents, uint64_t now_us)
{
    switch (ctx) {
    case DC_CTX_SETUP_WELCOME:
        app->setup_step = DC_SETUP_CONTROLS;
        break;
    case DC_CTX_SETUP_CONTROLS:
        app->controls_seen |= (uint8_t)(1u << in);
        break;
    case DC_CTX_SETUP_CONTROLS_DONE:
        if (in == DC_IN_MODE) app->setup_step = DC_SETUP_WELCOME;
        else { app->setup_step = DC_SETUP_WIFI; app->wifi_choice = 0; }
        break;
    case DC_CTX_SETUP_WIFI:
        if (in == DC_IN_MODE) {
            if (app->setup_single) finish_wifi(app, now_us);
            else app->setup_step = DC_SETUP_CONTROLS;
        } else if (in == DC_IN_TURN) {
            int c = (int)app->wifi_choice + (detents > 0 ? 1 : -1);
            if (c < 0) c = 0;
            if (c > DC_WIFI_CHOICES - 1) c = DC_WIFI_CHOICES - 1;
            app->wifi_choice = (uint8_t)c;
        } else if (app->wifi_choice == 0) {
            open_wifi_list(app, now_us);
        } else {
            if (app->setup_single) dc_wifi_forget(&app->wifi);
            finish_wifi(app, now_us);
        }
        break;
    case DC_CTX_WIFI_SEARCHING:
        close_wifi_list(app, now_us);
        break;
    case DC_CTX_WIFI_NONE:
    case DC_CTX_WIFI_LIST:
        if (in == DC_IN_MODE) {
            close_wifi_list(app, now_us);
        } else if (in == DC_IN_SET) {
            dc_wifi_search(&app->wifi, now_us);
        } else if (in == DC_IN_TURN) {
            dc_wifi_pick(&app->wifi, detents);
        } else {
            dc_wifi_choose(&app->wifi);
            if (app->wifi.target.security == DC_WIFI_PASSWORD) {
                app->setup_step = DC_SETUP_WIFI_PASS;
            } else {
                app->setup_step = DC_SETUP_WIFI_JOIN;
                if (app->wifi.target.security == DC_WIFI_OPEN) dc_wifi_start_join(&app->wifi, now_us);
            }
        }
        break;
    case DC_CTX_WIFI_PASS_EMPTY:
    case DC_CTX_WIFI_PASS_SHORT:
    case DC_CTX_WIFI_PASS:
        switch (in) {
        case DC_IN_MODE: app->setup_step = DC_SETUP_WIFI_LIST; break; /* what was typed is kept */
        case DC_IN_MATL: dc_wifi_next_keys(&app->wifi); break;
        case DC_IN_MUTE:
            dc_wifi_delete(&app->wifi);
            dc_hold_start(&app->delete_hold, now_us);
            break;
        case DC_IN_TURN: dc_wifi_move_key(&app->wifi, detents); break;
        case DC_IN_PUSH: dc_wifi_type(&app->wifi); break;
        case DC_IN_SET:
            app->setup_step = DC_SETUP_WIFI_JOIN;
            dc_wifi_start_join(&app->wifi, now_us);
            break;
        }
        break;
    case DC_CTX_WIFI_JOINING:
        dc_wifi_cancel_join(&app->wifi);
        app->setup_step = app->wifi.target.security == DC_WIFI_PASSWORD ? DC_SETUP_WIFI_PASS : DC_SETUP_WIFI_LIST;
        break;
    case DC_CTX_WIFI_FAILED:
        if (in == DC_IN_MODE) {
            app->setup_step = DC_SETUP_WIFI_LIST;
        } else if (dc_wifi_check_password(&app->wifi)) {
            app->setup_step = DC_SETUP_WIFI_PASS; /* with what was typed, to be put right */
        } else {
            dc_wifi_start_join(&app->wifi, now_us);
        }
        break;
    case DC_CTX_WIFI_REFUSED:
        app->setup_step = DC_SETUP_WIFI_LIST;
        break;
    case DC_CTX_WIFI_JOINED:
        finish_wifi(app, now_us);
        break;
    case DC_CTX_SETUP_PICKUP:
    case DC_CTX_SETUP_PICKUP_REDO:
        if (in == DC_IN_TURN) {
            /* How many magnets the collar has: 8 as built, fewer for a test rig. */
            int n = (int)app->pickup_expect + detents;
            app->pickup_expect = (uint8_t)(n < 1 ? 1 : n > DC_PICKUP_MAGNETS_MAX ? DC_PICKUP_MAGNETS_MAX : n);
        } else if (in == DC_IN_SET) {
            finish_pickup(app, false, now_us);
        } else if (app->setup_single) {
            leave_setup(app, now_us); /* cancel: what was set up before still stands */
        } else {
            app->setup_step = DC_SETUP_WIFI;
        }
        break;
    case DC_CTX_SETUP_PICKUP_OK:
        if (in == DC_IN_PUSH) finish_pickup(app, true, now_us);
        else if (app->setup_single) leave_setup(app, now_us);
        else app->setup_step = DC_SETUP_WIFI;
        break;
    case DC_CTX_SETUP_DONE:
        if (in == DC_IN_MODE) {
            app->setup_step = DC_SETUP_PICKUP; /* keeps the count, so a proven pickup still shows as proven */
        } else {
            app->settings.setup_done = true;
            mark_dirty(app, now_us);
            leave_setup(app, now_us);
        }
        break;
    default:
        break;
    }
}

static void toggle_mute(dc_app_t *app, uint64_t now_us)
{
    app->settings.muted = !app->settings.muted;
    mark_dirty(app, now_us);
}

static void run_input(dc_app_t *app, dc_context_t ctx, dc_input_t in, int detents, uint64_t now_us)
{
    if (in == DC_IN_MUTE) {
        toggle_mute(app, now_us);
        return;
    }
    switch (ctx) {
    case DC_CTX_SPINDLE:
    case DC_CTX_SPINDLE_LOST:
        if (in == DC_IN_MODE) show_screen(app, DC_SCREEN_FEEDS, now_us);
        else if (in == DC_IN_MATL) show_screen(app, DC_SCREEN_FEEDS, now_us);
        else if (in == DC_IN_PUSH && ctx == DC_CTX_SPINDLE_LOST) dc_tach_ack_lost(&app->tach, now_us);
        else begin_edit(app, DC_EDIT_TARGET, app->settings.target_rpm);
        break;
    case DC_CTX_SPINDLE_PLAIN:
    case DC_CTX_SPINDLE_PLAIN_LOST:
        /* No feed chart on this machine, so MODE goes straight to System. */
        if (in == DC_IN_MODE) show_screen(app, DC_SCREEN_SYSTEM, now_us);
        else if (in == DC_IN_PUSH && ctx == DC_CTX_SPINDLE_PLAIN_LOST) dc_tach_ack_lost(&app->tach, now_us);
        else begin_edit(app, DC_EDIT_TARGET, app->settings.target_rpm);
        break;
    case DC_CTX_SPINDLE_FOUND:
        if (in == DC_IN_MODE) {
            app->pickup_found = false;
            app->pickup_dismissed = true;
        } else {
            app->phase = DC_PHASE_SETUP;
            app->setup_single = true;
            begin_pickup_step(app);
        }
        break;
    case DC_CTX_EDIT_TARGET:
        if (in == DC_IN_MODE) {
            app->edit = DC_EDIT_NONE;
        } else if (in == DC_IN_TURN) {
            uint8_t gear = dc_knob_gear(&app->knob, detents, now_us);
            app->edit_value = dc_knob_move(app->edit_value, detents, RPM_STEP[gear],
                                           app->machine->min_rpm, app->machine->max_rpm);
        } else {
            if (app->settings.target_rpm != app->edit_value) {
                app->settings.target_rpm = (uint16_t)app->edit_value;
                mark_dirty(app, now_us);
            }
            begin_edit(app, DC_EDIT_DIA, app->settings.dia_thou);
        }
        break;
    case DC_CTX_EDIT_DIA:
        if (in == DC_IN_MODE) {
            app->edit = DC_EDIT_NONE;
        } else if (in == DC_IN_TURN) {
            uint8_t gear = dc_knob_gear(&app->knob, detents, now_us);
            app->edit_value = dc_knob_move(app->edit_value, detents, DIA_STEP[gear],
                                           DC_DIA_THOU_MIN, DC_DIA_THOU_MAX);
        } else {
            if (app->settings.dia_thou != app->edit_value) {
                app->settings.dia_thou = app->edit_value;
                mark_dirty(app, now_us);
            }
            app->edit = DC_EDIT_NONE;
        }
        break;
    case DC_CTX_FEEDS:
    case DC_CTX_THREADS:
        if (in == DC_IN_MODE) {
            show_screen(app, DC_SCREEN_SYSTEM, now_us);
        } else if (in == DC_IN_SET) {
            app->chart_threads = !app->chart_threads;
        } else {
            /* One setting per detent, with no gears: a chart is short. */
            int last = dc_gear_count(app->machine) - 1;
            int i = (int)app->chart_index + detents;
            app->chart_index = (uint8_t)(i < 0 ? 0 : i > last ? last : i);
        }
        break;
    case DC_CTX_SYSTEM:
        if (in == DC_IN_MODE) {
            show_screen(app, DC_SCREEN_SPINDLE, now_us);
        } else if (in == DC_IN_TURN) {
            int c = (int)app->system_choice + (detents > 0 ? 1 : -1);
            app->system_choice = (uint8_t)(c < 0 ? 0 : c > DC_SYSTEM_CHOICES - 1 ? DC_SYSTEM_CHOICES - 1 : c);
        } else if (app->system_choice == 0) {
            /* Check the pickup again. Nothing changes unless the check is finished. */
            app->phase = DC_PHASE_SETUP;
            app->setup_single = true;
            begin_pickup_step(app);
        } else if (app->system_choice == 1) {
            app->phase = DC_PHASE_SETUP;
            app->setup_single = true;
            app->wifi_choice = 0;
            if (app->wifi.saved) app->setup_step = DC_SETUP_WIFI; /* change it or forget it */
            else open_wifi_list(app, now_us);
        } else {
            app->phase = DC_PHASE_SETUP;
            app->setup_single = false;
            app->setup_step = DC_SETUP_WELCOME;
            app->controls_seen = 0;
        }
        break;
    default:
        break;
    }
}

void dc_app_input(dc_app_t *app, dc_input_t in, int detents, uint64_t now_us)
{
    dc_context_t ctx = dc_app_context(app);
    dc_hold_stop(&app->delete_hold); /* using any other control ends a repeat */
    if (ctx == DC_CTX_RESET) return;
    if (ctx == DC_CTX_BOOT) {
        /* Any control skips the start-up animation, nothing more. MODE and MUTE
         * don't, since holding them at power-on is how a full reset is asked for. */
        if (in != DC_IN_MODE && in != DC_IN_MUTE) dc_app_boot_done(app);
        return;
    }
    if (!dc_input_active(ctx, in)) return;
    if (in == DC_IN_TURN && detents == 0) return;
    if (app->phase == DC_PHASE_SETUP) setup_input(app, ctx, in, detents, now_us);
    else run_input(app, ctx, in, detents, now_us);
}

/* Back to the state of a unit that has never been switched on. */
static void factory_reset(dc_app_t *app, uint64_t now_us)
{
    dc_settings_defaults(&app->settings, app->machine);
    dc_app_save_now(app);
    dc_wifi_forget(&app->wifi);
    app->screen = DC_SCREEN_SPINDLE;
    app->edit = DC_EDIT_NONE;
    app->chart_threads = false;
    app->chart_index = app->machine->chart.start;
    app->system_choice = 0;
    app->pickup_found = false;
    app->pickup_dismissed = false;
    start_tach(app, now_us);
    app->reset_done = true;
    app->reset_left_s = 0;
}

void dc_app_keys_held(dc_app_t *app, uint8_t keys, uint64_t now_us)
{
    if (dc_hold_step(&app->delete_hold, (keys & (1u << DC_IN_MUTE)) != 0, now_us)) dc_wifi_delete(&app->wifi);
    if (app->phase != DC_PHASE_BOOT) return;
    bool both = (keys & DC_RESET_KEYS) == DC_RESET_KEYS;
    if (!app->reset_tracking) {
        /* Only keys already down at power-on count. Pressing them later, while
         * the logo is showing, does nothing. */
        app->reset_tracking = true;
        app->reset_armed = both;
        app->reset_since_us = now_us;
        return;
    }
    if (!app->reset_armed) return;
    if (!both) { /* let go: carry on starting up, erased or not */
        app->reset_armed = false;
        app->reset_prompt = false;
        return;
    }
    if (app->reset_done) return;
    uint64_t held = now_us - app->reset_since_us;
    if (held >= DC_RESET_HOLD_US) {
        factory_reset(app, now_us);
        return;
    }
    app->reset_prompt = held >= DC_RESET_SHOW_US;
    app->reset_left_s = (uint8_t)((DC_RESET_HOLD_US - held + 999999u) / 1000000u);
}

void dc_app_pulse(dc_app_t *app, uint64_t pulse_us)
{
    if (app->phase == DC_PHASE_SETUP && app->setup_step == DC_SETUP_PICKUP) {
        if (app->pickup_seen == 0 || pulse_us - app->pickup_last_us >= PICKUP_BOUNCE_US) {
            if (app->pickup_seen < 255) app->pickup_seen++;
            app->pickup_last_us = pulse_us;
        }
    }
    if (app->settings.pickup_ppr) {
        dc_tach_pulse(&app->tach, pulse_us);
        return;
    }
    /* Pulses on a pickup that was never set up: after a few, offer to set it up. */
    if (app->phase != DC_PHASE_RUN || app->pickup_found || app->pickup_dismissed) return;
    if (app->stray_pulses == 0 || pulse_us - app->stray_first_us > STRAY_WINDOW_US) {
        app->stray_pulses = 1;
        app->stray_first_us = pulse_us;
    } else if (++app->stray_pulses >= 3) {
        app->pickup_found = true;
    }
}

void dc_app_tick(dc_app_t *app, uint64_t now_us, dc_presence_t presence)
{
    dc_tach_update(&app->tach, now_us, presence, &app->reading);
    if (app->reading.valid) {
        app->shown_rpm = dc_display_rpm(app->shown_rpm, app->reading.rpm_x10);
        app->target_state = dc_target_state(app->target_state, app->reading.rpm_x10, app->settings.target_rpm);
    } else {
        app->shown_rpm = 0;
        app->target_state = DC_TARGET_NONE;
    }
    if (!app->settings.pickup_ppr && presence == DC_PRESENT_YES && app->phase == DC_PHASE_RUN &&
        !app->pickup_dismissed) {
        app->pickup_found = true;
    }
    dc_wifi_tick(&app->wifi, now_us);
    if (app->dirty && now_us - app->dirty_since_us >= SAVE_DELAY_US) dc_app_save_now(app);
}

uint32_t dc_app_target_rpm(const dc_app_t *app)
{
    return app->edit == DC_EDIT_TARGET ? app->edit_value : app->settings.target_rpm;
}

uint32_t dc_app_dia_thou(const dc_app_t *app)
{
    return app->edit == DC_EDIT_DIA ? app->edit_value : app->settings.dia_thou;
}

int32_t dc_app_deviation_rpm(const dc_app_t *app)
{
    return (int32_t)app->shown_rpm - (int32_t)app->settings.target_rpm;
}

uint32_t dc_app_sfm_x10(const dc_app_t *app)
{
    return app->reading.valid ? dc_sfm_x10(app->reading.rpm_x10, dc_app_dia_thou(app)) : 0;
}

int dc_app_range(const dc_app_t *app)
{
    return dc_range_for(app->machine, dc_app_target_rpm(app));
}

bool dc_app_wrong_range(const dc_app_t *app)
{
    int range = dc_app_range(app);
    if (range < 0 || !app->reading.valid) return false;
    return dc_range_excludes(&app->machine->range[range], app->reading.rpm_x10);
}
