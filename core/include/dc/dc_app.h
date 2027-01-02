/* The whole behavior of Dead Center, with no screen and no hardware attached.
 *
 * Inputs go in (a control was used, a pulse arrived, time passed) and state
 * comes out for the screen to draw. Keeping it this way means every rule about
 * what a button does, what the unit remembers, and how setup flows can be
 * tested on a desk without the lathe.
 */
#ifndef DC_APP_H
#define DC_APP_H

#include "dc/dc_controls.h"
#include "dc/dc_gearbox.h"
#include "dc/dc_hold.h"
#include "dc/dc_knob.h"
#include "dc/dc_settings.h"
#include "dc/dc_spindle.h"
#include "dc/dc_tach.h"
#include "dc/dc_wifi.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { DC_PHASE_BOOT = 0, DC_PHASE_SETUP, DC_PHASE_RUN } dc_phase_t;

typedef enum {
    DC_SETUP_WELCOME = 0,
    DC_SETUP_CONTROLS,   /* try every control once */
    DC_SETUP_WIFI,       /* choose how, or skip */
    DC_SETUP_WIFI_LIST,  /* networks in reach */
    DC_SETUP_WIFI_PASS,  /* type the password */
    DC_SETUP_WIFI_JOIN,  /* joining, and how it ended */
    DC_SETUP_PICKUP,     /* spindle pickup check */
    DC_SETUP_DONE,
    DC_SETUP_STEP_COUNT
} dc_setup_step_t;

typedef enum { DC_EDIT_NONE = 0, DC_EDIT_TARGET, DC_EDIT_DIA } dc_edit_t;

#define DC_CONTROLS_ALL 0x3F /* MODE, MATL, SET, MUTE, turn, push */
#define DC_PICKUP_MAGNETS_MAX 16
#define DC_SYSTEM_CHOICES 3  /* 0 = check the pickup again, 1 = Wi-Fi, 2 = run first-time setup */

/* Holding MODE and MUTE while switching on erases everything. */
#define DC_RESET_KEYS ((1u << DC_IN_MODE) | (1u << DC_IN_MUTE))
#define DC_RESET_SHOW_US 1000000u /* held this long: say what is about to happen */
#define DC_RESET_HOLD_US 6000000u /* held this long: do it */
#define DC_WIFI_CHOICES 2    /* 0 = choose a network, 1 = skip it, keep the saved one, or forget it */

typedef struct {
    dc_settings_t settings;
    const dc_store_t *store;
    const dc_machine_t *machine;
    bool dirty;
    uint64_t dirty_since_us; /* when the last unsaved change was made */

    dc_tach_t tach;
    dc_tach_reading_t reading;
    uint32_t shown_rpm;              /* steadied whole RPM for the big digits */
    dc_target_state_t target_state;

    dc_phase_t phase;
    dc_screen_t screen;
    dc_edit_t edit;
    uint32_t edit_value;
    dc_knob_t knob;

    bool chart_threads;    /* the gearbox chart is showing threads, not feeds */
    uint8_t chart_index;   /* which setting of the machine's chart is shown */

    dc_setup_step_t setup_step;
    bool setup_single;     /* setup was opened for one step; return to work after it */
    uint8_t controls_seen; /* bit per control tried */
    uint8_t wifi_choice;
    dc_wifi_t wifi;
    dc_hold_t delete_hold; /* MUTE held while typing the password */
    uint8_t pickup_expect; /* magnets per turn the pickup check is looking for */
    uint8_t pickup_seen;   /* pulses counted during the pickup check */
    uint64_t pickup_last_us;

    uint8_t system_choice; /* row picked on the System screen */

    bool reset_tracking;   /* the keys have been looked at since power-on */
    bool reset_armed;      /* MODE and MUTE were down at power-on and still are */
    bool reset_prompt;     /* the reset screen is showing */
    bool reset_done;       /* everything has been erased; waiting for the keys to be let go */
    uint8_t reset_left_s;  /* seconds of holding still needed */
    uint64_t reset_since_us;

    bool pickup_found;     /* pulses are arriving on a pickup that isn't set up */
    bool pickup_dismissed;
    uint8_t stray_pulses;
    uint64_t stray_first_us;
} dc_app_t;

/* `machine` is the profile this unit is built for; NULL means the first one. */
void dc_app_init(dc_app_t *app, const dc_machine_t *machine, const dc_store_t *store, uint64_t now_us);

/* The start-up animation has finished (or was skipped). */
void dc_app_boot_done(dc_app_t *app);

/* A control was used. `detents` matters only for DC_IN_TURN. */
void dc_app_input(dc_app_t *app, dc_input_t in, int detents, uint64_t now_us);

/* Which keys are down right now: one bit per dc_input_t. Call it every tick,
 * and once straight after dc_app_init, before any key press is passed on. It
 * is used at power-on for the full reset, and to repeat a key that is held. */
void dc_app_keys_held(dc_app_t *app, uint8_t keys, uint64_t now_us);

/* A pulse arrived from the spindle pickup socket. */
void dc_app_pulse(dc_app_t *app, uint64_t pulse_us);

/* Time has passed. Call every frame. */
void dc_app_tick(dc_app_t *app, uint64_t now_us, dc_presence_t pickup_presence);

/* Write settings out now instead of waiting for the usual short delay. */
void dc_app_save_now(dc_app_t *app);

dc_context_t dc_app_context(const dc_app_t *app);

/* Values the spindle screen shows. */
uint32_t dc_app_target_rpm(const dc_app_t *app); /* the value being edited, while editing */
uint32_t dc_app_dia_thou(const dc_app_t *app);
int32_t dc_app_deviation_rpm(const dc_app_t *app);
uint32_t dc_app_sfm_x10(const dc_app_t *app);
int dc_app_range(const dc_app_t *app);

/* True when the spindle is turning at a speed the range the target needs
 * cannot give: the range has to be changed, with the spindle stopped. */
bool dc_app_wrong_range(const dc_app_t *app);

#ifdef __cplusplus
}
#endif
#endif
