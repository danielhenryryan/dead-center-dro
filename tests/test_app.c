#include "dc/dc_app.h"
#include "dc_test.h"

#include <string.h>

/* A stand-in for flash storage. */
static uint8_t disk[DC_SETTINGS_MAX_BYTES];
static size_t disk_len;
static int disk_writes;

static size_t disk_load(void *ctx, uint8_t *buf, size_t cap)
{
    (void)ctx;
    if (disk_len > cap) return 0;
    memcpy(buf, disk, disk_len);
    return disk_len;
}

static bool disk_save(void *ctx, const uint8_t *buf, size_t len)
{
    (void)ctx;
    if (len > sizeof disk) return false;
    memcpy(disk, buf, len);
    disk_len = len;
    disk_writes++;
    return true;
}

static const dc_store_t store = { NULL, disk_load, disk_save };
static dc_app_t app;
static const dc_machine_t *machine; /* the machine the unit under test is built for */
static uint64_t now;

static void power_on(void)
{
    now += 1000000;
    dc_app_init(&app, machine, &store, now);
}

static void press(dc_input_t in)
{
    now += 200000;
    dc_app_input(&app, in, 0, now);
}

static void turn(int detents)
{
    now += 200000;
    dc_app_input(&app, DC_IN_TURN, detents, now);
}

static void tick(uint64_t us)
{
    now += us;
    dc_app_tick(&app, now, DC_PRESENT_UNKNOWN);
}

static void pulses(int count, uint32_t dt)
{
    for (int i = 0; i < count; i++) {
        now += dt;
        dc_app_pulse(&app, now);
    }
}

static void walk_setup(bool with_pickup)
{
    press(DC_IN_PUSH); /* welcome */
    press(DC_IN_MODE); press(DC_IN_MATL); press(DC_IN_SET); press(DC_IN_MUTE);
    turn(1); press(DC_IN_PUSH);
    press(DC_IN_PUSH); /* controls done -> Wi-Fi */
    turn(1);           /* "skip for now" */
    press(DC_IN_PUSH); /* -> pickup */
    if (with_pickup) {
        pulses(machine->pickup_magnets, 150000);
        press(DC_IN_PUSH);
    } else {
        press(DC_IN_SET);
    }
    press(DC_IN_PUSH); /* finish */
}

/* Four pretend networks answer the search: two with passwords, one open, one
 * this unit cannot use. */
static void found_networks(void)
{
    static const dc_wifi_net_t nets[] = {
        { "Shop", -50, DC_WIFI_PASSWORD }, { "House", -58, DC_WIFI_PASSWORD },
        { "Guest", -70, DC_WIFI_OPEN }, { "Plant", -80, DC_WIFI_UNSUPPORTED },
    };
    CHECK_EQ(dc_wifi_take_request(&app.wifi), DC_WIFI_REQ_SEARCH);
    dc_wifi_found(&app.wifi, nets, 4);
}

/* Type with the knob alone, as someone would: change key set, turn, push. */
static void type_with_knob(const char *text)
{
    for (; *text; text++) {
        int set = app.wifi.key_set, key = -1;
        for (int s = 0; s < DC_WIFI_KEY_SETS && key < 0; s++, set = (set + 1) % DC_WIFI_KEY_SETS) {
            for (int k = 0; k < DC_WIFI_KEYS; k++) if (dc_wifi_key_char(set, k) == *text) { key = k; break; }
            if (key >= 0) break;
            press(DC_IN_MATL);
        }
        CHECK(key >= 0);
        if (key != app.wifi.key) turn(key - (int)app.wifi.key);
        press(DC_IN_PUSH);
    }
}

static void wifi_from_the_system_screen(void)
{
    disk_len = 0;
    power_on();
    press(DC_IN_PUSH);
    walk_setup(true);
    press(DC_IN_MODE); press(DC_IN_MODE);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SYSTEM);
    turn(1);
    press(DC_IN_PUSH); /* nothing saved, so straight to the search */
    CHECK_EQ(dc_app_context(&app), DC_CTX_WIFI_SEARCHING);
    press(DC_IN_MODE); /* and straight back */
    CHECK_EQ(dc_app_context(&app), DC_CTX_SYSTEM);

    press(DC_IN_PUSH);
    tick(21000000); /* no answer */
    CHECK_EQ(dc_app_context(&app), DC_CTX_WIFI_NONE);
    press(DC_IN_SET);
    CHECK_EQ(dc_app_context(&app), DC_CTX_WIFI_SEARCHING);
    found_networks();
    CHECK_EQ(dc_app_context(&app), DC_CTX_WIFI_LIST);

    /* One it cannot use says so and goes back to the list. */
    turn(10);
    press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_WIFI_REFUSED);
    CHECK_EQ(dc_wifi_take_request(&app.wifi), DC_WIFI_REQ_NONE);
    press(DC_IN_MODE);
    turn(-10);
    press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_WIFI_PASS_EMPTY);

    press(DC_IN_SET); /* too short: there is no Connect yet */
    press(DC_IN_MUTE);
    CHECK_EQ(dc_app_context(&app), DC_CTX_WIFI_PASS_EMPTY);
    type_with_knob("Lathe 1");
    press(DC_IN_SET);
    CHECK_EQ(dc_app_context(&app), DC_CTX_WIFI_PASS_SHORT);
    type_with_knob("3?");
    CHECK_EQ(dc_app_context(&app), DC_CTX_WIFI_PASS);
    CHECK(strcmp(app.wifi.pass, "Lathe 13?") == 0);
    CHECK(!app.settings.muted); /* MUTE deletes here; it does not mute */

    /* Going back to look at the list does not lose it. */
    press(DC_IN_MODE);
    press(DC_IN_PUSH);
    CHECK(strcmp(app.wifi.pass, "Lathe 13?") == 0);

    press(DC_IN_SET);
    CHECK_EQ(dc_app_context(&app), DC_CTX_WIFI_JOINING);
    CHECK_EQ(dc_wifi_take_request(&app.wifi), DC_WIFI_REQ_JOIN);
    press(DC_IN_MODE); /* cancel */
    CHECK_EQ(dc_app_context(&app), DC_CTX_WIFI_PASS);
    CHECK_EQ(dc_wifi_take_request(&app.wifi), DC_WIFI_REQ_CANCEL);
    dc_wifi_join_ended(&app.wifi, DC_WIFI_JOINED); /* too late to count */
    CHECK_EQ(dc_app_context(&app), DC_CTX_WIFI_PASS);

    press(DC_IN_SET);
    dc_wifi_join_ended(&app.wifi, DC_WIFI_BAD_PASSWORD);
    CHECK_EQ(dc_app_context(&app), DC_CTX_WIFI_FAILED);
    press(DC_IN_PUSH); /* back to the keys, with what was typed */
    CHECK_EQ(dc_app_context(&app), DC_CTX_WIFI_PASS);
    press(DC_IN_SET);
    dc_wifi_join_ended(&app.wifi, DC_WIFI_NO_ANSWER);
    press(DC_IN_PUSH); /* it may still be the password: back to the keys */
    CHECK_EQ(dc_app_context(&app), DC_CTX_WIFI_PASS);
    press(DC_IN_MUTE);
    type_with_knob("!");
    press(DC_IN_SET);
    dc_wifi_join_ended(&app.wifi, DC_WIFI_NO_ADDRESS);
    press(DC_IN_PUSH); /* the password was not the trouble: just try again */
    CHECK_EQ(dc_app_context(&app), DC_CTX_WIFI_JOINING);
    CHECK(strcmp(app.wifi.pass, "Lathe 13!") == 0);
    dc_wifi_join_ended(&app.wifi, DC_WIFI_JOINED);
    CHECK_EQ(app.wifi.pass_len, 0);
    CHECK_EQ(app.wifi.pass[0], 0);
    press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SYSTEM);
    CHECK(app.wifi.connected && strcmp(app.wifi.name, "Shop") == 0);

    /* With one saved, it offers to change it or forget it. */
    (void)dc_wifi_take_request(&app.wifi);
    press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_WIFI);
    press(DC_IN_MODE);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SYSTEM);
    CHECK(app.wifi.saved);
    press(DC_IN_PUSH);
    turn(1);
    press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SYSTEM);
    CHECK(!app.wifi.saved);
    CHECK_EQ(dc_wifi_take_request(&app.wifi), DC_WIFI_REQ_FORGET);
}

/* Running setup again and choosing the second row keeps the saved network. */
static void setup_again_keeps_the_network(void)
{
    disk_len = 0;
    power_on();
    dc_wifi_status(&app.wifi, "Shop", true);
    press(DC_IN_PUSH);
    walk_setup(true);
    CHECK(app.wifi.saved);
    CHECK_EQ(dc_wifi_take_request(&app.wifi), DC_WIFI_REQ_NONE);
}

static void first_power_on_runs_setup(void)
{
    disk_len = 0;
    power_on();
    CHECK_EQ(dc_app_context(&app), DC_CTX_BOOT);
    press(DC_IN_SET); /* any control only skips the animation */
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_WELCOME);

    press(DC_IN_MODE); /* nothing but the knob works on the welcome step */
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_WELCOME);
    press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_CONTROLS);

    /* Every control has to be tried before the step completes. */
    press(DC_IN_MODE); press(DC_IN_MATL); press(DC_IN_SET); press(DC_IN_MUTE); press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_CONTROLS);
    CHECK(!app.settings.muted); /* MUTE was only being tried, not used */
    turn(-1);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_CONTROLS_DONE);
    press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_WIFI);

    /* Choosing a network here, then going on to the pickup. */
    CHECK_EQ(app.wifi_choice, 0);
    press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_WIFI_SEARCHING);
    found_networks();
    turn(2); /* the open one */
    press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_WIFI_JOINING);
    dc_wifi_join_ended(&app.wifi, DC_WIFI_JOINED);
    CHECK_EQ(dc_app_context(&app), DC_CTX_WIFI_JOINED);
    press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_PICKUP);

    /* The pickup step waits until all eight magnets have gone past. */
    pulses(7, 150000);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_PICKUP);
    pulses(1, 150000);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_PICKUP_OK);
    press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_DONE);
    CHECK(!app.settings.setup_done);
    press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE);
    CHECK(app.settings.setup_done);
    CHECK_EQ(app.settings.pickup_ppr, 8);

    /* Saved after a short settle, not on every change. */
    int before = disk_writes;
    tick(1200000);
    CHECK_EQ(disk_writes, before + 1);
    tick(1200000);
    CHECK_EQ(disk_writes, before + 1);

    /* The wait runs from the last change, so a burst of them is one write. */
    for (int i = 0; i < 5; i++) {
        press(DC_IN_MUTE);
        tick(600000);
    }
    CHECK_EQ(disk_writes, before + 1);
    tick(600000);
    CHECK_EQ(disk_writes, before + 2);
    CHECK(app.settings.muted);
}

static void comes_back_on_the_last_screen(void)
{
    disk_len = 0;
    power_on();
    press(DC_IN_PUSH);
    walk_setup(true);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE);
    press(DC_IN_MODE);
    CHECK_EQ(dc_app_context(&app), DC_CTX_FEEDS);
    press(DC_IN_MODE);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SYSTEM);
    tick(1200000);

    power_on(); /* power cycle */
    CHECK_EQ(dc_app_context(&app), DC_CTX_BOOT);
    dc_app_boot_done(&app);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SYSTEM);
    press(DC_IN_MODE);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE);
    tick(1200000);
    power_on();
    dc_app_boot_done(&app);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE);
}

static void damaged_settings_fall_back_to_setup(void)
{
    disk[5] ^= 0x40;
    power_on();
    dc_app_boot_done(&app);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_WELCOME);
    CHECK_EQ(app.settings.target_rpm, 750);
}

static void a_pickup_plugged_in_later_is_noticed(void)
{
    disk_len = 0;
    power_on();
    press(DC_IN_PUSH);
    walk_setup(false); /* pickup skipped */
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE);
    CHECK_EQ(app.settings.pickup_ppr, 0);
    tick(1000);
    CHECK_EQ(app.reading.health, DC_TACH_NOT_SET_UP);

    pulses(2, 100000);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE);
    pulses(1, 100000);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE_FOUND);
    press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_PICKUP_REDO);
    pulses(8, 150000);
    press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE); /* straight back to work */
    CHECK_EQ(app.settings.pickup_ppr, 8);

    /* "Not now" is respected until the next power-up. */
    disk_len = 0;
    power_on();
    press(DC_IN_PUSH);
    walk_setup(false);
    pulses(3, 100000);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE_FOUND);
    press(DC_IN_MODE);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE);
    pulses(10, 100000);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE);

    /* With a presence line, plugging in is enough: no pulses needed. */
    tick(1200000);
    power_on();
    dc_app_boot_done(&app);
    now += 1000;
    dc_app_tick(&app, now, DC_PRESENT_YES);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE_FOUND);
}

static void target_and_diameter_editing(void)
{
    disk_len = 0;
    power_on();
    press(DC_IN_PUSH);
    walk_setup(true);

    turn(5); /* the knob does nothing until editing is asked for */
    CHECK_EQ(app.settings.target_rpm, 750);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE);

    press(DC_IN_SET);
    CHECK_EQ(dc_app_context(&app), DC_CTX_EDIT_TARGET);
    turn(3); /* slow detents are 5 RPM each */
    CHECK_EQ(dc_app_target_rpm(&app), 765);
    press(DC_IN_MODE); /* cancel */
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE);
    CHECK_EQ(app.settings.target_rpm, 750);

    press(DC_IN_PUSH);
    turn(-4);
    press(DC_IN_PUSH); /* save, move on to diameter */
    CHECK_EQ(app.settings.target_rpm, 730);
    CHECK_EQ(dc_app_context(&app), DC_CTX_EDIT_DIA);
    turn(25); /* 0.005 in each */
    CHECK_EQ(dc_app_dia_thou(&app), 1125);
    press(DC_IN_SET); /* "Done" saves too */
    CHECK_EQ(app.settings.dia_thou, 1125);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE);

    /* A fast spin moves in bigger steps, and values stop at the machine's limits. */
    press(DC_IN_SET);
    for (int i = 0; i < 100; i++) {
        now += 20000;
        dc_app_input(&app, DC_IN_TURN, 1, now);
    }
    CHECK_EQ(dc_app_target_rpm(&app), 2000);
    for (int i = 0; i < 100; i++) {
        now += 20000;
        dc_app_input(&app, DC_IN_TURN, -1, now);
    }
    CHECK_EQ(dc_app_target_rpm(&app), 45);

    /* Coming back off a limit, every value is still a multiple of 5, turning
     * slowly or briskly. (Steps of 10 from 45 once gave 55, 65, 75 ...) */
    turn(1);
    CHECK_EQ(dc_app_target_rpm(&app), 50);
    for (int i = 0; i < 30; i++) {
        turn(1);
        CHECK_EQ(dc_app_target_rpm(&app) % 5, 0);
    }
    CHECK_EQ(dc_app_target_rpm(&app), 200);
    for (int i = 0; i < 12; i++) {
        now += 60000;
        dc_app_input(&app, DC_IN_TURN, 1, now);
        CHECK_EQ(dc_app_target_rpm(&app) % 5, 0);
    }
    CHECK_EQ(dc_app_target_rpm(&app) % 10, 0); /* the middle gear lands on tens */
    press(DC_IN_MODE);
    CHECK_EQ(app.settings.target_rpm, 730);
}

static void live_reading_and_mute(void)
{
    disk_len = 0;
    power_on();
    press(DC_IN_PUSH);
    walk_setup(true);
    tick(2000000);
    CHECK_EQ(app.reading.health, DC_TACH_STOPPED);

    pulses(40, 60000000u / (570u * 8u));
    tick(100);
    CHECK_EQ(app.reading.health, DC_TACH_LIVE);
    CHECK_NEAR(app.shown_rpm, 570, 1);
    CHECK_EQ(app.target_state, DC_TARGET_BELOW);
    CHECK_NEAR(dc_app_deviation_rpm(&app), -180, 1);
    CHECK_NEAR(dc_app_sfm_x10(&app), 1492, 4);
    CHECK_EQ(dc_app_range(&app), 1);

    CHECK(!dc_app_wrong_range(&app)); /* 570 is within Intermediate's 180 to 1,000 */

    /* 1,480 RPM cannot be the Intermediate range the 750 target needs. */
    pulses(200, 60000000u / (1480u * 8u));
    tick(100);
    CHECK_NEAR(app.shown_rpm, 1480, 2);
    CHECK(dc_app_wrong_range(&app));
    /* Stopped, nothing can be said about the range. */
    tick(3000000);
    CHECK_EQ(app.reading.health, DC_TACH_STOPPED);
    CHECK(!dc_app_wrong_range(&app));

    press(DC_IN_MUTE);
    CHECK(app.settings.muted);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE);
    press(DC_IN_MUTE);
    CHECK(!app.settings.muted);
}

static void lost_signal_message(void)
{
    disk_len = 0;
    power_on();
    press(DC_IN_PUSH);
    walk_setup(true);
    pulses(60, 60000000u / (800u * 8u));
    tick(100000);
    CHECK_EQ(app.reading.health, DC_TACH_LOST);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE_LOST);
    CHECK_EQ(app.shown_rpm, 0);
    CHECK_EQ(app.target_state, DC_TARGET_NONE);
    press(DC_IN_PUSH); /* "clear message" */
    tick(1000);
    CHECK_EQ(app.reading.health, DC_TACH_STOPPED);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE);
}

static void gearbox_chart_screen(void)
{
    disk_len = 0;
    power_on();
    press(DC_IN_PUSH);
    walk_setup(true);
    press(DC_IN_MATL); /* "Feed chart" */
    CHECK_EQ(dc_app_context(&app), DC_CTX_FEEDS);
    CHECK_EQ(app.chart_index, 27);
    turn(1);
    CHECK_EQ(app.chart_index, 28);
    turn(-40); /* stops at the coarse end */
    CHECK_EQ(app.chart_index, 0);
    turn(100); /* and at the fine end */
    CHECK_EQ(app.chart_index, 53);
    press(DC_IN_SET);
    CHECK_EQ(dc_app_context(&app), DC_CTX_THREADS);
    CHECK_EQ(app.chart_index, 53); /* same setting, shown as a thread */
    press(DC_IN_PUSH); /* pushing the knob does nothing here */
    CHECK_EQ(dc_app_context(&app), DC_CTX_THREADS);
    press(DC_IN_SET);
    CHECK_EQ(dc_app_context(&app), DC_CTX_FEEDS);
    press(DC_IN_MODE);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SYSTEM);
}

static void hold(uint8_t keys, uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 50) {
        now += 50000;
        dc_app_keys_held(&app, keys, now);
        dc_app_tick(&app, now, DC_PRESENT_UNKNOWN);
    }
}

static void full_reset_at_power_on(void)
{
    disk_len = 0;
    power_on();
    dc_app_keys_held(&app, 0, now);
    press(DC_IN_PUSH);
    walk_setup(true);
    press(DC_IN_MUTE);
    press(DC_IN_MODE);
    tick(1200000);
    CHECK(app.settings.setup_done && app.settings.muted);

    /* Pressing both keys after power-on, while the logo shows, does nothing. */
    power_on();
    dc_app_keys_held(&app, 0, now);
    hold(DC_RESET_KEYS, 8000);
    CHECK(!app.reset_prompt);
    CHECK(app.settings.setup_done);

    /* One key alone at power-on does nothing either. */
    power_on();
    hold((uint8_t)(1u << DC_IN_MODE), 8000);
    CHECK(!app.reset_prompt);
    CHECK(app.settings.setup_done);

    /* Both held from power-on: nothing for a second, then a warning. */
    power_on();
    hold(DC_RESET_KEYS, 800);
    CHECK_EQ(dc_app_context(&app), DC_CTX_BOOT);
    hold(DC_RESET_KEYS, 700);
    CHECK_EQ(dc_app_context(&app), DC_CTX_RESET);
    CHECK(app.reset_left_s >= 4 && app.reset_left_s <= 5);
    dc_app_boot_done(&app); /* the logo timer cannot end start-up mid-hold */
    CHECK_EQ(dc_app_context(&app), DC_CTX_RESET);
    /* Letting go cancels, and nothing is lost. */
    hold(0, 100);
    CHECK_EQ(dc_app_context(&app), DC_CTX_BOOT);
    CHECK(app.settings.setup_done && app.settings.muted);
    hold(DC_RESET_KEYS, 8000); /* pressing again now is too late to count */
    CHECK(app.settings.setup_done);
    dc_app_boot_done(&app);
    CHECK_EQ(dc_app_context(&app), DC_CTX_FEEDS); /* the screen it was on, as usual */

    /* Held the whole six seconds: everything is erased and saved that way. */
    power_on();
    hold(DC_RESET_KEYS, 5800);
    CHECK(!app.reset_done);
    CHECK(app.settings.setup_done);
    hold(DC_RESET_KEYS, 400);
    CHECK(app.reset_done);
    CHECK_EQ(dc_wifi_take_request(&app.wifi), DC_WIFI_REQ_FORGET);
    CHECK(!app.wifi.saved);
    CHECK(!app.settings.setup_done && !app.settings.muted);
    CHECK_EQ(app.settings.pickup_ppr, 0);
    CHECK_EQ(app.settings.target_rpm, 750);
    CHECK_EQ(dc_app_context(&app), DC_CTX_RESET); /* the screen stays until the keys are let go */
    hold(0, 100);
    dc_app_boot_done(&app);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_WELCOME);
    /* And it is still erased after another power cycle. */
    power_on();
    dc_app_keys_held(&app, 0, now);
    dc_app_boot_done(&app);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_WELCOME);
}

static void pickup_calibration(void)
{
    /* A test rig with one magnet: turn the count down to 1 during setup. */
    disk_len = 0;
    power_on();
    press(DC_IN_PUSH);
    press(DC_IN_PUSH);
    press(DC_IN_MODE); press(DC_IN_MATL); press(DC_IN_SET); press(DC_IN_MUTE); turn(1); press(DC_IN_PUSH);
    press(DC_IN_PUSH); turn(1); press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_PICKUP);
    CHECK_EQ(app.pickup_expect, 8);
    turn(-20);
    CHECK_EQ(app.pickup_expect, 1); /* never below one */
    turn(40);
    CHECK_EQ(app.pickup_expect, 16);
    turn(-15);
    pulses(1, 150000);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_PICKUP_OK);
    press(DC_IN_PUSH);
    press(DC_IN_PUSH);
    CHECK_EQ(app.settings.pickup_ppr, 1);
    /* 600 RPM with one magnet is one pulse every 100 ms. */
    pulses(30, 100000);
    tick(100);
    CHECK_NEAR(app.shown_rpm, 600, 1);

    /* Checking the pickup again from the System screen. */
    tick(3000000);
    press(DC_IN_MODE); press(DC_IN_MODE);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SYSTEM);
    turn(-1);
    press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_PICKUP_REDO);
    CHECK_EQ(app.pickup_expect, 1); /* starts from what it was */
    turn(7);
    press(DC_IN_MODE); /* cancel: the old calibration stands */
    CHECK_EQ(app.settings.pickup_ppr, 1);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE);

    press(DC_IN_MODE); press(DC_IN_MODE);
    press(DC_IN_PUSH);
    turn(7);
    pulses(8, 150000);
    press(DC_IN_PUSH); /* finished: now it changes */
    CHECK_EQ(app.settings.pickup_ppr, 8);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE);

    /* "Forget pickup" clears just the calibration; the rest of the settings stay. */
    press(DC_IN_MODE); press(DC_IN_MODE);
    press(DC_IN_PUSH);
    press(DC_IN_SET);
    CHECK_EQ(app.settings.pickup_ppr, 0);
    CHECK(app.settings.setup_done);
    tick(1000);
    CHECK_EQ(app.reading.health, DC_TACH_NOT_SET_UP);
}

static void setup_can_be_run_again(void)
{
    disk_len = 0;
    power_on();
    press(DC_IN_PUSH);
    walk_setup(true);
    press(DC_IN_MODE);
    press(DC_IN_MODE);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SYSTEM);
    turn(1); turn(1); /* down to "First-time setup" */
    press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_WELCOME);
    press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_CONTROLS); /* a fresh run checks the controls again */
    press(DC_IN_MODE); press(DC_IN_MATL); press(DC_IN_SET); press(DC_IN_MUTE);
    turn(1); press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_CONTROLS_DONE);
    /* Back steps work all the way through, without redoing what was done. */
    press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_WIFI);
    press(DC_IN_MODE);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_CONTROLS_DONE);
    press(DC_IN_MODE);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_WELCOME);
    press(DC_IN_PUSH);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SETUP_CONTROLS_DONE);
}

/* A machine with no feed chart has no chart screen and no key that goes to
 * one, and keeps to its own speed limits. */
static void a_machine_without_a_chart(void)
{
    const dc_machine_t *clausing = machine;
    machine = dc_machine_find("example-mill");
    CHECK(machine != NULL);
    if (!machine) {
        machine = clausing;
        return;
    }
    disk_len = 0;
    power_on();
    press(DC_IN_PUSH);
    walk_setup(true);
    CHECK_EQ(app.settings.pickup_ppr, 4); /* this machine's collar */
    CHECK_EQ(app.settings.target_rpm, 900);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE_PLAIN);

    press(DC_IN_MATL); /* no feed chart to show */
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE_PLAIN);
    press(DC_IN_MODE); /* next screen is System */
    CHECK_EQ(dc_app_context(&app), DC_CTX_SYSTEM);
    press(DC_IN_MODE);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE_PLAIN);

    /* The target stops at this machine's limits, not the Clausing's. */
    press(DC_IN_SET);
    CHECK_EQ(dc_app_context(&app), DC_CTX_EDIT_TARGET);
    for (int i = 0; i < 400; i++) turn(5);
    CHECK_EQ(dc_app_target_rpm(&app), 4200);
    for (int i = 0; i < 400; i++) turn(-5);
    CHECK_EQ(dc_app_target_rpm(&app), 60);
    press(DC_IN_MODE);
    CHECK_EQ(app.settings.target_rpm, 900); /* cancelled */
    CHECK_EQ(dc_app_range(&app), 1);        /* 900 is in HIGH */

    /* Losing the signal still gets its message, and a way to dismiss it. */
    pulses(60, 60000000u / (800u * 4u)); /* 800 RPM with four magnets, then nothing */
    tick(100000);
    CHECK_EQ(app.reading.health, DC_TACH_LOST);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE_PLAIN_LOST);
    press(DC_IN_MATL);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE_PLAIN_LOST);
    press(DC_IN_PUSH);
    tick(1000);
    CHECK_EQ(dc_app_context(&app), DC_CTX_SPINDLE_PLAIN);

    /* What it saved is for this machine only: the Clausing starts fresh. */
    dc_app_save_now(&app);
    CHECK(disk_len > 0);
    power_on();
    CHECK(app.settings.setup_done);
    machine = clausing;
    power_on();
    CHECK(!app.settings.setup_done);
    CHECK_EQ(app.settings.target_rpm, 750);
}

/* With no machine named, the first one built in is used. */
static void no_machine_named(void)
{
    disk_len = 0;
    now += 1000000;
    dc_app_init(&app, NULL, &store, now);
    CHECK(app.machine == dc_machine_at(0));
    CHECK(app.machine != NULL);
}

/* Hold MUTE for `ms`, a frame at a time, as the board does. */
static void hold_mute(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 10) {
        now += 10000;
        dc_app_keys_held(&app, 1u << DC_IN_MUTE, now);
    }
}

static void holding_mute_deletes_on(void)
{
    disk_len = 0;
    power_on();
    dc_app_boot_done(&app);
    app.setup_step = DC_SETUP_WIFI_PASS;
    for (int i = 0; i < 20; i++) press(DC_IN_PUSH);
    CHECK_EQ(app.wifi.pass_len, 20);

    /* A press takes one off, even if it is a slow one. */
    press(DC_IN_MUTE);
    hold_mute(400);
    dc_app_keys_held(&app, 0, now);
    hold_mute(3000); /* held again with no press seen: nothing */
    CHECK_EQ(app.wifi.pass_len, 19);

    press(DC_IN_MUTE);
    hold_mute(500);
    CHECK_EQ(app.wifi.pass_len, 17);

    /* Another control ends it, though MUTE is still down. */
    press(DC_IN_PUSH);
    hold_mute(3000);
    CHECK_EQ(app.wifi.pass_len, 18);

    /* Tapped on the screen: no key is down, so it never repeats. */
    press(DC_IN_MUTE);
    for (int i = 0; i < 300; i++) { now += 10000; dc_app_keys_held(&app, 0, now); }
    CHECK_EQ(app.wifi.pass_len, 17);

    /* Held to the end, it stops at nothing and never turns into a mute. */
    press(DC_IN_MUTE);
    hold_mute(10000);
    CHECK_EQ(app.wifi.pass_len, 0);
    CHECK_EQ(dc_app_context(&app), DC_CTX_WIFI_PASS_EMPTY);
    press(DC_IN_PUSH);
    hold_mute(3000);
    CHECK_EQ(app.wifi.pass_len, 1);
    CHECK(!app.settings.muted);
}

int main(void)
{
    machine = dc_machine_find("clausing-1301");
    CHECK(machine != NULL);
    if (!machine) TEST_END();
    first_power_on_runs_setup();
    wifi_from_the_system_screen();
    holding_mute_deletes_on();
    setup_again_keeps_the_network();
    comes_back_on_the_last_screen();
    damaged_settings_fall_back_to_setup();
    a_pickup_plugged_in_later_is_noticed();
    target_and_diameter_editing();
    live_reading_and_mute();
    lost_signal_message();
    gearbox_chart_screen();
    full_reset_at_power_on();
    pickup_calibration();
    setup_can_be_run_again();
    a_machine_without_a_chart();
    no_machine_named();
    TEST_END();
}
