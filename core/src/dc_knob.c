#include "dc/dc_knob.h"

#include <string.h>

void dc_knob_reset(dc_knob_t *k)
{
    memset(k, 0, sizeof *k);
}

uint8_t dc_knob_gear(dc_knob_t *k, int detents, uint64_t now_us)
{
    if (detents == 0) return 0;
    int8_t direction = detents > 0 ? 1 : -1;
    uint32_t many = (uint32_t)(detents > 0 ? detents : -detents);
    uint64_t since = now_us - k->last_us;

    /* A pause or a reversal starts a new burst, in the fine gear. */
    if (k->direction != direction || k->last_us == 0 || now_us < k->last_us || since >= DC_KNOB_PAUSE_US) {
        k->direction = direction;
        k->count = 0;
        k->last_us = now_us;
        return 0;
    }
    k->last_us = now_us;

    /* Several detents reported together share the time since the last report. */
    uint32_t each = (uint32_t)(since / many);
    for (uint32_t i = 0; i < many && i < 3; i++) {
        k->gap[2] = k->gap[1];
        k->gap[1] = k->gap[0];
        k->gap[0] = each;
        if (k->count < 3) k->count++;
    }
    /* It takes three spacings at speed to shift up: one quick flick can't. */
    if (k->count < 3) return 0;
    uint32_t average = (k->gap[0] + k->gap[1] + k->gap[2]) / 3;
    if (average < DC_KNOB_FAST_US) return 2;
    if (average < DC_KNOB_MEDIUM_US) return 1;
    return 0;
}

uint32_t dc_knob_move(uint32_t value, int detents, uint32_t step, uint32_t lo, uint32_t hi)
{
    if (step == 0 || detents == 0) return value < lo ? lo : value > hi ? hi : value;
    uint64_t v = value;
    uint32_t many = (uint32_t)(detents > 0 ? detents : -detents);
    for (uint32_t i = 0; i < many; i++) {
        if (detents > 0) {
            v = (v / step + 1) * step; /* next multiple up */
            if (v >= hi) return hi;
        } else {
            uint64_t down = v % step ? v / step * step : (v >= step ? v - step : 0);
            if (down <= lo) return lo;
            v = down;
        }
    }
    if (v < lo) return lo;
    return (uint32_t)v;
}
