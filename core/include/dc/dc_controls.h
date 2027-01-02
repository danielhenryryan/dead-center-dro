/* The physical controls and the on-screen prompts that sit above them.
 *
 * One table (dc_softkeys) says what every control does in every situation. The
 * footer draws its labels from that table and the input handler acts on the
 * same situations, so a prompt can never describe a control wrongly. The
 * footer cells are placed from the real positions of the keys and knob in the
 * printed housing, so each label sits directly above its control.
 */
#ifndef DC_CONTROLS_H
#define DC_CONTROLS_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DC_SCREEN_W 1024
#define DC_SCREEN_H 600

/* Left to right, as they sit under the screen. */
typedef enum { DC_CTL_MODE = 0, DC_CTL_MATL, DC_CTL_SET, DC_CTL_MUTE, DC_CTL_KNOB, DC_CTL_COUNT } dc_control_t;

/* What the operator did. TURN carries a count of detents, + clockwise. */
typedef enum { DC_IN_MODE = 0, DC_IN_MATL, DC_IN_SET, DC_IN_MUTE, DC_IN_PUSH, DC_IN_TURN } dc_input_t;

/* Every situation the interface can be in. */
typedef enum {
    DC_CTX_BOOT = 0,
    DC_CTX_RESET,               /* MODE and MUTE held at power-on: erase everything? */
    DC_CTX_SETUP_WELCOME,
    DC_CTX_SETUP_CONTROLS,      /* waiting for each control to be tried */
    DC_CTX_SETUP_CONTROLS_DONE,
    DC_CTX_SETUP_WIFI,
    DC_CTX_WIFI_SEARCHING,
    DC_CTX_WIFI_NONE,           /* the search found nothing, or failed */
    DC_CTX_WIFI_LIST,
    DC_CTX_WIFI_PASS_EMPTY,     /* typing a password: nothing typed yet */
    DC_CTX_WIFI_PASS_SHORT,     /* too short to be a Wi-Fi password */
    DC_CTX_WIFI_PASS,
    DC_CTX_WIFI_JOINING,
    DC_CTX_WIFI_FAILED,
    DC_CTX_WIFI_REFUSED,        /* a network this unit cannot use */
    DC_CTX_WIFI_JOINED,
    DC_CTX_SETUP_PICKUP,        /* waiting for pulses */
    DC_CTX_SETUP_PICKUP_REDO,   /* the same, opened later from the System screen */
    DC_CTX_SETUP_PICKUP_OK,
    DC_CTX_SETUP_DONE,
    DC_CTX_SPINDLE,
    DC_CTX_SPINDLE_LOST,        /* signal-lost message is showing */
    DC_CTX_SPINDLE_FOUND,       /* an unconfigured pickup has started pulsing */
    DC_CTX_SPINDLE_PLAIN,       /* the spindle screen on a machine with no feed chart */
    DC_CTX_SPINDLE_PLAIN_LOST,
    DC_CTX_EDIT_TARGET,
    DC_CTX_EDIT_DIA,
    DC_CTX_FEEDS,   /* gearbox chart, showing feeds   */
    DC_CTX_THREADS, /* gearbox chart, showing threads */
    DC_CTX_SYSTEM,
    DC_CTX_COUNT
} dc_context_t;

/* A NULL label means the control does nothing here; the footer shows a dash. */
typedef struct {
    const char *key[4]; /* MODE, MATL, SET, MUTE */
    const char *turn;
    const char *push;
} dc_softkeys_t;

dc_softkeys_t dc_softkeys(dc_context_t ctx, bool muted);

/* True if this input does something in this situation. It is derived from the
 * same table as the labels. */
bool dc_input_active(dc_context_t ctx, dc_input_t in);

/* Where a control's footer cell goes, in screen pixels. */
typedef struct { int16_t center_px, width_px; } dc_cell_t;
dc_cell_t dc_control_cell(dc_control_t c);

#ifdef __cplusplus
}
#endif
#endif
