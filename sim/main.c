/* Dead Center screen simulator.
 *
 * Runs the real interface and logic against a pretend lathe.
 *
 *   dead-center-sim                 open a window (needs SDL2)
 *   dead-center-sim --shots DIR     no window: play a script and save pictures
 *   dead-center-sim --fresh         forget saved settings first (runs setup again)
 *   dead-center-sim --hold-reset    start with MODE and MUTE held, as for a full reset
 *   dead-center-sim --machine ID    run as another machine from machines/ (see --machines)
 *   dead-center-sim --machines      list the machines built in
 */
#define _POSIX_C_SOURCE 200809L

#include "dc_ui.h"
#include "lvgl.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if LV_USE_SDL
#include LV_SDL_INCLUDE_PATH
#endif

#ifndef DC_MACHINE
#define DC_MACHINE "clausing-1301" /* the machine this build is for; set with -DDC_MACHINE=id */
#endif

static dc_app_t app;
static const dc_machine_t *machine;
static uint64_t clock_us = 1000000; /* the one clock everything runs on */

static uint64_t now_us(void) { return clock_us; }
static uint32_t now_ms(void) { return (uint32_t)(clock_us / 1000); }

/* ---- settings file ---------------------------------------------------- */

static const char *settings_path = "dead-center-sim-settings.bin";
static bool keep_settings = true;

static size_t file_load(void *ctx, uint8_t *buf, size_t cap)
{
    (void)ctx;
    if (!keep_settings) return 0;
    FILE *f = fopen(settings_path, "rb");
    if (!f) return 0;
    size_t n = fread(buf, 1, cap, f);
    int more = fgetc(f); /* a longer file is not ours */
    fclose(f);
    return more == EOF ? n : 0;
}

static bool file_save(void *ctx, const uint8_t *buf, size_t len)
{
    (void)ctx;
    if (!keep_settings) return true;
    FILE *f = fopen(settings_path, "wb");
    if (!f) return false;
    bool ok = fwrite(buf, 1, len, f) == len;
    return fclose(f) == 0 && ok;
}

static const dc_store_t store = { NULL, file_load, file_save };

/* ---- the pretend lathe ------------------------------------------------- */

static struct {
    double rpm, want;   /* the spindle eases toward `want` like a real one */
    bool cut;           /* cable knocked out: pulses stop dead */
    bool flaky;         /* pickup too far from the magnets: some pulses missed */
    dc_presence_t presence;
    uint64_t next_pulse;
    unsigned seed;
} lathe = { 0, 0, false, false, DC_PRESENT_UNKNOWN, 0, 12345u };

static unsigned dice(void)
{
    lathe.seed = lathe.seed * 1103515245u + 12345u;
    return (lathe.seed >> 16) & 0x7FFF;
}

static void lathe_run(uint32_t ms)
{
    double change = 600.0 * ms / 1000.0; /* speeds up and slows down at 600 RPM per second */
    if (lathe.rpm < lathe.want) lathe.rpm = lathe.rpm + change > lathe.want ? lathe.want : lathe.rpm + change;
    if (lathe.rpm > lathe.want) lathe.rpm = lathe.rpm - change < lathe.want ? lathe.want : lathe.rpm - change;
    if (lathe.rpm < 1.0) {
        lathe.next_pulse = 0;
        return;
    }
    if (lathe.next_pulse == 0) lathe.next_pulse = clock_us;
    while (lathe.next_pulse <= clock_us) {
        bool missed = lathe.cut || lathe.presence == DC_PRESENT_NO || (lathe.flaky && dice() % 12 == 0);
        if (!missed) dc_app_pulse(&app, lathe.next_pulse);
        lathe.next_pulse += (uint64_t)(60e6 / (lathe.rpm * machine->pickup_magnets));
    }
}

/* ---- pretend Wi-Fi: made-up networks; "wrongpass" is refused ------------- */

static uint64_t wifi_answer_at;
static dc_wifi_request_t wifi_doing;

static void wifi_run(void)
{
    static const dc_wifi_net_t nets[] = {
        { "Machine Shop", -48, DC_WIFI_PASSWORD }, { "Farmhouse", -63, DC_WIFI_PASSWORD },
        { "Farmhouse Guest", -66, DC_WIFI_OPEN },  { "Barn Camera", -71, DC_WIFI_PASSWORD },
        { "Feed Store Office", -79, DC_WIFI_UNSUPPORTED }, { "Neighbor", -84, DC_WIFI_PASSWORD },
        { "Neighbor 5G", -88, DC_WIFI_PASSWORD },
    };
    dc_wifi_request_t r = dc_wifi_take_request(&app.wifi);
    if (r != DC_WIFI_REQ_NONE) {
        wifi_doing = r;
        wifi_answer_at = clock_us + 1800000;
    }
    if (wifi_doing == DC_WIFI_REQ_NONE || clock_us < wifi_answer_at) return;
    if (wifi_doing == DC_WIFI_REQ_SEARCH) dc_wifi_found(&app.wifi, nets, sizeof nets / sizeof nets[0]);
    if (wifi_doing == DC_WIFI_REQ_JOIN) {
        dc_wifi_join_ended(&app.wifi, strcmp(app.wifi.pass, "wrongpass") == 0 ? DC_WIFI_BAD_PASSWORD : DC_WIFI_JOINED);
    }
    wifi_doing = DC_WIFI_REQ_NONE;
}

/* MODE and MUTE held down until this time, to try the full reset. */
static uint64_t reset_keys_until;

/* MUTE is held down in the window, which has to ask for it: key repeat there
 * sends the press again and again, and the real key does not. */
static bool mute_down;

/* Move everything forward by `ms`. */
static void advance(uint32_t ms)
{
    clock_us += (uint64_t)ms * 1000;
#if LV_USE_SDL
    if (mute_down) mute_down = SDL_GetKeyboardState(NULL)[SDL_SCANCODE_4] != 0;
#endif
    dc_app_keys_held(&app, clock_us < reset_keys_until ? DC_RESET_KEYS : mute_down ? 1u << DC_IN_MUTE : 0, clock_us);
    lathe_run(ms);
    wifi_run();
    dc_app_tick(&app, clock_us, lathe.presence);
    dc_ui_update();
    lv_timer_handler();
}

/* ---- pictures without a window ---------------------------------------- */

static uint8_t frame[DC_SCREEN_W * DC_SCREEN_H * 2];

static void flush(lv_display_t *d, const lv_area_t *area, uint8_t *px)
{
    (void)area;
    (void)px;
    lv_display_flush_ready(d);
}

static void put32(FILE *f, uint32_t v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); fputc((v >> 16) & 255, f); fputc((v >> 24) & 255, f); }

static bool save_bmp(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    uint32_t row = DC_SCREEN_W * 3, size = row * DC_SCREEN_H;
    fputc('B', f); fputc('M', f);
    put32(f, 54 + size); put32(f, 0); put32(f, 54);
    put32(f, 40); put32(f, DC_SCREEN_W); put32(f, DC_SCREEN_H);
    fputc(1, f); fputc(0, f); fputc(24, f); fputc(0, f);
    put32(f, 0); put32(f, size); put32(f, 2835); put32(f, 2835); put32(f, 0); put32(f, 0);
    for (int y = DC_SCREEN_H - 1; y >= 0; y--) {
        for (int x = 0; x < DC_SCREEN_W; x++) {
            const uint8_t *p = &frame[((size_t)y * DC_SCREEN_W + (size_t)x) * 2];
            unsigned v = (unsigned)p[0] | ((unsigned)p[1] << 8);
            unsigned r = (v >> 11) & 31, g = (v >> 5) & 63, b = v & 31;
            fputc((int)((b << 3) | (b >> 2)), f);
            fputc((int)((g << 2) | (g >> 4)), f);
            fputc((int)((r << 3) | (r >> 2)), f);
        }
    }
    return fclose(f) == 0;
}

static const char *shot_dir;
static int shot_count, shot_failed;

static void run(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 5) advance(5);
}

static void shot(const char *name)
{
    char path[512];
    run(400); /* let any fade finish */
    snprintf(path, sizeof path, "%s/%02d-%s.bmp", shot_dir, ++shot_count, name);
    if (!save_bmp(path)) {
        fprintf(stderr, "could not write %s\n", path);
        shot_failed++;
    }
}

static void press(dc_input_t in) { dc_app_input(&app, in, 0, clock_us); run(60); }
static void turn(int detents) { dc_app_input(&app, DC_IN_TURN, detents, clock_us); run(200); }
static void magnets(int count)
{
    for (int i = 0; i < count; i++) {
        clock_us += 150000;
        dc_app_pulse(&app, clock_us);
    }
}

/* Type with the knob: change key set, turn to the key, push. */
static void type(const char *text)
{
    for (; *text; text++) {
        for (int k = 0, sets = 0; sets < DC_WIFI_KEY_SETS;) {
            if (dc_wifi_key_char(app.wifi.key_set, k) == *text) {
                if (k != app.wifi.key) turn(k - (int)app.wifi.key);
                press(DC_IN_PUSH);
                break;
            }
            if (++k == DC_WIFI_KEYS) { k = 0; sets++; press(DC_IN_MATL); }
        }
    }
}

static void start_app(void)
{
    dc_app_init(&app, machine, &store, clock_us);
    dc_app_keys_held(&app, clock_us < reset_keys_until ? DC_RESET_KEYS : 0, clock_us);
    dc_ui_init(&app, now_us);
}

static int play_script(void)
{
    lv_display_t *d = lv_display_create(DC_SCREEN_W, DC_SCREEN_H);
    lv_display_set_buffers(d, frame, NULL, sizeof frame, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(d, flush);
    keep_settings = false;
    start_app();

    run(900);  shot("start-up");
    run(1200); shot("setup-welcome");
    press(DC_IN_PUSH); press(DC_IN_MODE); press(DC_IN_SET);
    shot("setup-controls");
    press(DC_IN_MATL); press(DC_IN_MUTE); turn(1); press(DC_IN_PUSH);
    shot("setup-controls-done");
    press(DC_IN_PUSH); shot("setup-wifi");
    press(DC_IN_PUSH); shot("wifi-searching");
    run(2000); shot("wifi-networks");
    press(DC_IN_PUSH); type("wro"); shot("wifi-password");
    type("ngpass"); press(DC_IN_SET); shot("wifi-connecting");
    run(2000); shot("wifi-wrong-password");
    press(DC_IN_PUSH); press(DC_IN_SET);
    dc_wifi_join_ended(&app.wifi, DC_WIFI_NO_ANSWER);
    run(100); shot("wifi-no-answer");
    press(DC_IN_PUSH); press(DC_IN_MATL); press(DC_IN_MATL); turn(5); press(DC_IN_PUSH); shot("wifi-password-symbols");
    press(DC_IN_SET); run(2000); shot("wifi-connected");
    press(DC_IN_PUSH);
    /* Part of a turn by hand, then the rest of it. */
    int collar = machine->pickup_magnets, part = collar > 3 ? 3 : collar - 1;
    run(100); magnets(part); shot("setup-pickup");
    magnets(collar - part); shot("setup-pickup-working");
    press(DC_IN_PUSH); shot("setup-done");
    press(DC_IN_PUSH); run(1800); shot("spindle-stopped");

    /* Speeds are worked out from the machine's own starting target, so the
     * same script suits any machine: under it, on it, over it, then far enough
     * over that the range in use can't reach the target. */
    double target = app.settings.target_rpm;
    int range = dc_app_range(&app);
    double wrong = range >= 0 ? machine->range[range].max_rpm * 37.0 / 25.0 : target * 2.0;
    lathe.want = target * 19.0 / 25.0; run(4000); shot("spindle-below-target");
    lathe.want = target; run(3000); shot("spindle-on-target");
    lathe.want = target * 181.0 / 150.0; run(3000); shot("spindle-above-target");
    lathe.want = wrong; run(3000); shot("spindle-change-range");
    lathe.want = target; run(3000);
    lathe.flaky = true; run(6000); shot("spindle-weak-signal");
    lathe.flaky = false; run(11000);
    lathe.cut = true; run(300); shot("spindle-signal-lost");
    lathe.cut = false; run(1500);
    lathe.presence = DC_PRESENT_NO; run(300); shot("spindle-pickup-unplugged");
    lathe.presence = DC_PRESENT_UNKNOWN; run(1500);

    press(DC_IN_SET); turn(1); turn(1); turn(1); shot("edit-target");
    press(DC_IN_PUSH); turn(1); shot("edit-diameter");
    press(DC_IN_MODE);
    press(DC_IN_MUTE); shot("spindle-muted");
    press(DC_IN_MUTE);
    if (dc_gear_count(machine)) {
        press(DC_IN_MODE); shot("feed-chart");
        turn(-14); press(DC_IN_SET); shot("thread-chart");
        press(DC_IN_SET);
    }
    press(DC_IN_MODE); shot("system");
    turn(1); press(DC_IN_PUSH); shot("wifi-change-or-forget");
    press(DC_IN_MODE);

    /* A unit whose pickup was skipped during setup, then plugged in later. */
    lathe.want = 0; lathe.rpm = 0;
    start_app();
    run(2300);
    press(DC_IN_PUSH);
    press(DC_IN_MODE); press(DC_IN_MATL); press(DC_IN_SET); press(DC_IN_MUTE); turn(1); press(DC_IN_PUSH);
    press(DC_IN_PUSH); turn(1); press(DC_IN_PUSH); /* skip Wi-Fi */
    press(DC_IN_SET);                              /* skip the pickup */
    press(DC_IN_PUSH);
    run(600); shot("spindle-no-pickup");
    magnets(3); shot("spindle-pickup-found");

    /* Switched on with MODE and MUTE held: the full reset. */
    reset_keys_until = clock_us + 7000000;
    start_app();
    run(2600); shot("reset-warning");
    run(3300); shot("reset-done");

    printf("%d pictures written to %s\n", shot_count - shot_failed, shot_dir);
    return shot_failed ? 1 : 0;
}

/* ---- the window -------------------------------------------------------- */

#if LV_USE_SDL
static bool quit;

/* A running speed a little under the machine's starting target. */
static double run_speed(void)
{
    return machine->start_target_rpm * 19.0 / 25.0;
}

static void on_key(lv_event_t *e)
{
    uint32_t key = lv_event_get_key(e);
    switch (key) {
    case '1': dc_app_input(&app, DC_IN_MODE, 0, clock_us); break;
    case '2': dc_app_input(&app, DC_IN_MATL, 0, clock_us); break;
    case '3': dc_app_input(&app, DC_IN_SET, 0, clock_us); break;
    case '4':
        if (!mute_down) dc_app_input(&app, DC_IN_MUTE, 0, clock_us);
        mute_down = true;
        break;
    case LV_KEY_LEFT:  dc_app_input(&app, DC_IN_TURN, -1, clock_us); break;
    case LV_KEY_RIGHT: dc_app_input(&app, DC_IN_TURN, 1, clock_us); break;
    case LV_KEY_ENTER:
    case ' ': dc_app_input(&app, DC_IN_PUSH, 0, clock_us); break;
    case LV_KEY_UP:   lathe.want = lathe.want + 50 > machine->max_rpm ? machine->max_rpm : lathe.want + 50; break;
    case LV_KEY_DOWN: lathe.want = lathe.want - 50 < 0 ? 0 : lathe.want - 50; break;
    case 'g': lathe.want = run_speed(); break;
    case 's': lathe.want = 0; break;
    case 'm': dc_app_pulse(&app, clock_us); break; /* one magnet passes, as when turning the chuck by hand */
    case 'x': lathe.cut = !lathe.cut; break;
    case 'f': lathe.flaky = !lathe.flaky; break;
    case 'u': lathe.presence = lathe.presence == DC_PRESENT_NO ? DC_PRESENT_YES : DC_PRESENT_NO; break;
    case 'q': quit = true; break;
    default: break;
    }
}

static int open_window(void)
{
    char help[800];
    lv_sdl_window_create(DC_SCREEN_W, DC_SCREEN_H);
    lv_sdl_mouse_create();
    lv_indev_t *keys = lv_sdl_keyboard_create();
    lv_group_t *group = lv_group_create();
    lv_indev_set_group(keys, group);
    lv_obj_t *sink = lv_obj_create(lv_layer_sys());
    lv_obj_remove_style_all(sink);
    lv_obj_set_size(sink, 0, 0);
    lv_group_add_obj(group, sink);
    lv_obj_add_event_cb(sink, on_key, LV_EVENT_KEY, NULL);
    start_app();

    snprintf(help, sizeof help,
             "Dead Center simulator: %s\n"
             "  Controls   1 MODE   2 MATL   3 SET   4 MUTE   Left/Right turn the knob   Enter push it\n"
             "             (or click the bottom row of the screen)\n"
             "  Machine    g run at %.0f   Up/Down faster or slower   s stop   m one magnet by hand\n"
             "  Faults     f missed pulses on/off   x cut the signal on/off   u unplug/plug the pickup\n"
             "  Wi-Fi      made-up networks; the password wrongpass is refused, any other works\n"
             "  Other      q quit",
             machine->name, run_speed());
    puts(help);

    struct timespec last, t;
    clock_gettime(CLOCK_MONOTONIC, &last);
    while (!quit) {
        clock_gettime(CLOCK_MONOTONIC, &t);
        long ms = (t.tv_sec - last.tv_sec) * 1000L + (t.tv_nsec - last.tv_nsec) / 1000000L;
        if (ms > 0) {
            last = t;
            advance(ms > 100 ? 100u : (uint32_t)ms);
        }
        struct timespec nap = { 0, 4000000L };
        nanosleep(&nap, NULL);
    }
    dc_app_save_now(&app);
    return 0;
}
#endif

int main(int argc, char **argv)
{
    const char *machine_id = DC_MACHINE;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--shots") == 0 && i + 1 < argc) shot_dir = argv[++i];
        else if (strcmp(argv[i], "--fresh") == 0) remove(settings_path);
        else if (strcmp(argv[i], "--hold-reset") == 0) reset_keys_until = clock_us + 7000000;
        else if (strcmp(argv[i], "--machine") == 0 && i + 1 < argc) machine_id = argv[++i];
        else if (strcmp(argv[i], "--machines") == 0) {
            for (unsigned k = 0; k < dc_machine_count(); k++) {
                const dc_machine_t *m = dc_machine_at(k);
                printf("%-18s %s%s\n", m->id, m->name, m->example ? "  (made-up example)" : "");
            }
            return 0;
        } else {
            fprintf(stderr, "usage: %s [--fresh] [--hold-reset] [--machine ID] [--machines] [--shots DIR]\n", argv[0]);
            return 2;
        }
    }
    machine = dc_machine_find(machine_id);
    if (!machine) {
        fprintf(stderr, "There is no machine called %s. Run with --machines to see the list.\n", machine_id);
        return 2;
    }
    lv_init();
    lv_tick_set_cb(now_ms);
    if (shot_dir) return play_script();
#if LV_USE_SDL
    return open_window();
#else
    fprintf(stderr, "Built without SDL2, so there is no window. Use --shots DIR, or install SDL2 and rebuild.\n");
    return 2;
#endif
}
