#include "dc/dc_hold.h"

void dc_hold_start(dc_hold_t *h, uint64_t now_us)
{
    h->on = true;
    h->next_us = now_us + DC_HOLD_DELAY_US;
    h->gap_us = DC_HOLD_SLOW_US;
}

void dc_hold_stop(dc_hold_t *h)
{
    h->on = false;
}

bool dc_hold_step(dc_hold_t *h, bool held, uint64_t now_us)
{
    if (!held) h->on = false;
    if (!h->on || now_us < h->next_us) return false;
    h->next_us = now_us + h->gap_us;
    h->gap_us -= h->gap_us / 8; /* each gap an eighth shorter than the last */
    if (h->gap_us < DC_HOLD_FAST_US) h->gap_us = DC_HOLD_FAST_US;
    return true;
}
