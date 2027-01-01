#include "dc/dc_panel.h"

#include <string.h>

void dc_keys_init(dc_keys_t *k, uint8_t raw, uint64_t now_us)
{
    memset(k, 0, sizeof *k);
    k->held = raw;
    k->raw = raw;
    for (unsigned i = 0; i < DC_KEYS_MAX; i++) k->changed_us[i] = now_us;
}

uint8_t dc_keys_update(dc_keys_t *k, uint8_t raw, uint64_t now_us)
{
    unsigned pressed = 0;
    for (unsigned i = 0; i < DC_KEYS_MAX; i++) {
        unsigned bit = 1u << i;
        if ((raw ^ k->raw) & bit) {
            k->changed_us[i] = now_us;
        } else if (((raw ^ k->held) & bit) && now_us - k->changed_us[i] >= DC_KEYS_SETTLE_US) {
            k->held = (uint8_t)(k->held ^ bit);
            pressed |= k->held & bit;
        }
    }
    k->raw = raw;
    return (uint8_t)pressed;
}

void dc_detents_init(dc_detents_t *d, int32_t count, uint64_t now_us)
{
    d->last = count;
    d->travel = 0;
    d->moved_us = now_us;
}

int dc_detents_update(dc_detents_t *d, int32_t count, int32_t counts_per_detent, uint64_t now_us)
{
    if (counts_per_detent <= 0) return 0;
    if (count == d->last) {
        /* The knob only rests in a detent, so any part of one left over is a
         * count that was missed. Drop it, or every later click would be off. */
        if (now_us - d->moved_us >= DC_DETENT_REST_US) d->travel = 0;
        return 0;
    }
    d->travel += count - d->last;
    d->last = count;
    d->moved_us = now_us;
    int32_t whole = d->travel / counts_per_detent;
    d->travel -= whole * counts_per_detent;
    return (int)whole;
}
