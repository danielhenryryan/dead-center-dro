/* Holding a key down to repeat it, for anything a key steps one at a time.
 *
 * The press itself is the first step. After a pause the steps repeat, slowly at
 * first, then faster up to a limit that can still be stopped on the one
 * wanted. Every key that repeats uses this, so they all feel the same. */
#ifndef DC_HOLD_H
#define DC_HOLD_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DC_HOLD_DELAY_US 500000u /* held this long before it repeats */
#define DC_HOLD_SLOW_US  300000u /* between the first repeats */
#define DC_HOLD_FAST_US  100000u /* never quicker than this: 10 a second */

typedef struct {
    bool on;
    uint64_t next_us;
    uint32_t gap_us;
} dc_hold_t;

/* The key was pressed, and its first step taken. */
void dc_hold_start(dc_hold_t *h, uint64_t now_us);
void dc_hold_stop(dc_hold_t *h);
/* Call every frame. True when one more step is due: never more than one a call,
 * so steps missed while the unit was busy are dropped, not caught up. */
bool dc_hold_step(dc_hold_t *h, bool held, uint64_t now_us);

#ifdef __cplusplus
}
#endif
#endif
