/* Turning raw switch levels and encoder counts into clean presses and detents.
 *
 * Metal contacts bounce for a few milliseconds when they open and close. A key
 * counts as pressed or let go only once its level has held steady for
 * DC_KEYS_SETTLE_US. The encoder's bounce counts up and back down again, so it
 * cancels out; a detent is reported only for a full detent's travel.
 */
#ifndef DC_PANEL_H
#define DC_PANEL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DC_KEYS_MAX 8
#define DC_KEYS_SETTLE_US 10000u  /* a level must hold this long to count       */
#define DC_DETENT_REST_US 200000u /* still for this long: the knob is in a detent */

typedef struct {
    uint8_t  held;                   /* one bit per key, steadied */
    uint8_t  raw;                    /* as last read              */
    uint64_t changed_us[DC_KEYS_MAX]; /* when each raw level last changed */
} dc_keys_t;

/* `raw` has a bit set for each key that is down. Keys already down here (at
 * power-on) are held, but are never reported as pressed. */
void dc_keys_init(dc_keys_t *k, uint8_t raw, uint64_t now_us);

/* Call every millisecond or so. Returns the keys that have just been pressed. */
uint8_t dc_keys_update(dc_keys_t *k, uint8_t raw, uint64_t now_us);

typedef struct {
    int32_t  last;       /* encoder count last seen            */
    int32_t  travel;     /* counts since the last whole detent */
    uint64_t moved_us;
} dc_detents_t;

void dc_detents_init(dc_detents_t *d, int32_t count, uint64_t now_us);

/* Whole detents turned since the last call, + when the count goes up. */
int dc_detents_update(dc_detents_t *d, int32_t count, int32_t counts_per_detent, uint64_t now_us);

#ifdef __cplusplus
}
#endif
#endif
