/* How the knob changes a value.
 *
 * A slow turn always moves in the finest step. Turning faster moves in bigger
 * steps, in three gentle gears, so a far-off value is quick to reach without
 * the setting ever running away:
 *
 *   - a burst always starts in the fine gear, and needs several detents at
 *     speed before it shifts up
 *   - any pause, or a change of direction, drops straight back to fine
 *   - values land on round numbers for the gear in use, and stop dead at the
 *     limits
 */
#ifndef DC_KNOB_H
#define DC_KNOB_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DC_KNOB_GEARS 3

/* Timing between detents. These are the numbers to tune on the real knob. */
#define DC_KNOB_PAUSE_US  150000u /* a gap this long ends a burst                   */
#define DC_KNOB_MEDIUM_US 90000u  /* detents closer than this average: middle gear  */
#define DC_KNOB_FAST_US   35000u  /* detents closer than this average: top gear     */

typedef struct {
    uint64_t last_us;
    uint32_t gap[3]; /* recent detent spacings in this burst */
    uint8_t  count;
    int8_t   direction;
} dc_knob_t;

void dc_knob_reset(dc_knob_t *k);

/* Which gear (0 fine .. 2 coarse) these detents turn in. Call once per knob
 * event, in order. */
uint8_t dc_knob_gear(dc_knob_t *k, int detents, uint64_t now_us);

/* Move `value` by `detents` steps of `step`, landing on multiples of `step`
 * and never going outside lo..hi. */
uint32_t dc_knob_move(uint32_t value, int detents, uint32_t step, uint32_t lo, uint32_t hi);

#ifdef __cplusplus
}
#endif
#endif
