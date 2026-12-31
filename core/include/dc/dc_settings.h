/* What Dead Center remembers between power cycles.
 *
 * Settings are stored as a small versioned record with a checksum. Anything
 * read back from storage is treated as untrusted: a record that is damaged,
 * from an unknown version, written for a different machine, or holds a value
 * out of range for this machine is rejected whole and the defaults are used
 * instead.
 */
#ifndef DC_SETTINGS_H
#define DC_SETTINGS_H

#include "dc/dc_machine.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { DC_SCREEN_SPINDLE = 0, DC_SCREEN_FEEDS, DC_SCREEN_SYSTEM, DC_SCREEN_COUNT } dc_screen_t;
typedef enum { DC_UNITS_INCH = 0, DC_UNITS_MM, DC_UNITS_COUNT } dc_units_t;

/* The target speed's limits are the machine's own (dc_machine_t). */
#define DC_DIA_THOU_MIN   50     /* 0.050 in */
#define DC_DIA_THOU_MAX   20000  /* 20 in    */

typedef struct {
    bool     setup_done;
    uint8_t  last_screen;   /* dc_screen_t: the MODE screen to come back to */
    bool     muted;
    uint8_t  units;         /* dc_units_t */
    uint8_t  idle_dim_min;  /* 0 = never, else 2, 5 or 10 */
    uint8_t  pickup_ppr;    /* magnets on the spindle collar; 0 = pickup not set up */
    uint16_t target_rpm;
    uint32_t dia_thou;      /* workpiece diameter, thousandths of an inch */
} dc_settings_t;

#define DC_SETTINGS_MAX_BYTES 32

void dc_settings_defaults(dc_settings_t *s, const dc_machine_t *m);
bool dc_settings_valid(const dc_settings_t *s, const dc_machine_t *m);

/* Returns the number of bytes written, or 0 if the buffer is too small. */
size_t dc_settings_encode(const dc_settings_t *s, const dc_machine_t *m, uint8_t *buf, size_t cap);

/* Fills `s` and returns true only for a sound record written for this machine;
 * otherwise `s` holds the defaults. */
bool dc_settings_decode(dc_settings_t *s, const dc_machine_t *m, const uint8_t *buf, size_t len);

/* Where the record is kept: flash on the device, a file in the simulator. */
typedef struct {
    void *ctx;
    size_t (*load)(void *ctx, uint8_t *buf, size_t cap); /* bytes read, 0 if none */
    bool (*save)(void *ctx, const uint8_t *buf, size_t len);
} dc_store_t;

#ifdef __cplusplus
}
#endif
#endif
