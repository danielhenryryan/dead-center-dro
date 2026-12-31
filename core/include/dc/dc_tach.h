/* Spindle speed from pickup pulses, with dropout detection.
 *
 * The pickup is a Hall sensor facing a collar of evenly spaced magnets. Each
 * magnet gives one pulse. This module turns pulse times into a speed and, just
 * as important, into an honest statement about whether that speed can be
 * trusted. It never reports "stopped" when the truth is "I can't tell".
 *
 * Portable C: no hardware, no clock, no heap. Feed it microsecond timestamps.
 */
#ifndef DC_TACH_H
#define DC_TACH_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DC_TACH_HISTORY 16 /* pulse spacings kept; also the most magnets supported */

typedef enum {
    DC_TACH_NOT_SET_UP = 0, /* no pickup has been set up on this socket          */
    DC_TACH_UNPLUGGED,      /* the socket's presence line says nothing is there   */
    DC_TACH_STOPPED,        /* pickup is fine and the spindle is confirmed still  */
    DC_TACH_LIVE,           /* pulses arriving, reading is good                   */
    DC_TACH_WEAK,           /* reading is good, but pulses are being missed       */
    DC_TACH_LOST            /* pulses vanished mid-run: speed is NOT known        */
} dc_tach_health_t;

/* What the socket's presence line reports. UNKNOWN means the line is not wired,
 * so the module can only judge by the pulses themselves. */
typedef enum { DC_PRESENT_UNKNOWN = 0, DC_PRESENT_NO, DC_PRESENT_YES } dc_presence_t;

typedef struct {
    uint8_t  pulses_per_rev;  /* magnets on the collar; 0 = not set up            */
    uint32_t min_interval_us; /* anything closer together than this is noise      */
    uint32_t stop_timeout_us; /* no pulse for this long means stopped             */
    uint16_t lost_min_rpm;    /* above this, sudden silence is a fault, not a stop */
    uint32_t weak_window_us;  /* this many missed pulses ...                      */
    uint8_t  weak_count;      /* ... inside this window raise WEAK                */
} dc_tach_config_t;

typedef struct {
    dc_tach_config_t cfg;
    uint32_t iv[DC_TACH_HISTORY]; /* recent pulse spacings, newest at head - 1 */
    uint8_t  head, n;
    bool     have_last;
    uint64_t last_us;
    /* A gap of about two or more spacings is first assumed to be missed pulses,
     * then confirmed or undone by the pulse after it. */
    uint8_t  pending_k;
    uint32_t pending_dt, pending_ref;
    uint64_t miss_us[3]; /* times of the most recent confirmed misses */
    uint8_t  miss_n;
    uint32_t missed_total, glitch_total;
    bool     lost;
    bool     resuming;  /* lost, but pulses have started coming back */
    uint32_t lost_rpm_x10;
    bool     stopped_known;
    uint64_t stopped_since_us;
} dc_tach_t;

typedef struct {
    dc_tach_health_t health;
    bool     valid;          /* rpm_x10 is a real measurement (LIVE, WEAK, STOPPED) */
    uint32_t rpm_x10;        /* speed in tenths of an RPM                           */
    uint32_t lost_rpm_x10;   /* LOST only: the last good speed                      */
    uint32_t stopped_for_us; /* STOPPED only: how long it has been confirmed still  */
    uint32_t missed_total;   /* confirmed missed pulses since power-up              */
    uint32_t glitch_total;   /* rejected noise pulses since power-up                */
} dc_tach_reading_t;

/* Sensible values for the 8-magnet collar on a 45-2,000 RPM spindle. */
dc_tach_config_t dc_tach_default_config(void);

void dc_tach_init(dc_tach_t *t, const dc_tach_config_t *cfg, uint64_t now_us);

/* One pulse from the pickup, timestamped where it was captured. */
void dc_tach_pulse(dc_tach_t *t, uint64_t pulse_us);

/* Work out the current reading. Call it regularly (every display frame is fine). */
void dc_tach_update(dc_tach_t *t, uint64_t now_us, dc_presence_t presence,
                    dc_tach_reading_t *out);

/* The operator has seen the LOST message. Until pulses return the spindle is
 * then treated as stopped from this moment on. */
void dc_tach_ack_lost(dc_tach_t *t, uint64_t now_us);

#ifdef __cplusplus
}
#endif
#endif
