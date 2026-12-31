#include "dc/dc_tach.h"

#include <string.h>

dc_tach_config_t dc_tach_default_config(void)
{
    dc_tach_config_t c;
    c.pulses_per_rev  = 8;
    c.min_interval_us = 1000;     /* 2,000 RPM x 8 magnets is 3,750 us apart */
    c.stop_timeout_us = 1500000;  /* 1.5 s without a pulse: under 5 RPM      */
    c.lost_min_rpm    = 300;
    c.weak_window_us  = 10000000; /* three misses in ten seconds             */
    c.weak_count      = 3;
    return c;
}

static void clear_history(dc_tach_t *t)
{
    t->head = 0;
    t->n = 0;
    t->have_last = false;
    t->pending_k = 0;
}

void dc_tach_init(dc_tach_t *t, const dc_tach_config_t *cfg, uint64_t now_us)
{
    memset(t, 0, sizeof *t);
    t->cfg = *cfg;
    if (t->cfg.pulses_per_rev > DC_TACH_HISTORY) t->cfg.pulses_per_rev = DC_TACH_HISTORY;
    if (t->cfg.weak_count == 0 || t->cfg.weak_count > 3) t->cfg.weak_count = 3;
    t->stopped_known = true;
    t->stopped_since_us = now_us;
}

static void push(dc_tach_t *t, uint32_t dt)
{
    t->iv[t->head] = dt;
    t->head = (uint8_t)((t->head + 1) % DC_TACH_HISTORY);
    if (t->n < DC_TACH_HISTORY) t->n++;
}

static void pop(dc_tach_t *t, uint8_t k)
{
    if (k > t->n) k = t->n;
    t->head = (uint8_t)((t->head + DC_TACH_HISTORY - k) % DC_TACH_HISTORY);
    t->n = (uint8_t)(t->n - k);
}

/* The i-th most recent spacing; 0 is the newest. */
static uint32_t recent(const dc_tach_t *t, uint8_t i)
{
    return t->iv[(t->head + DC_TACH_HISTORY - 1 - i) % DC_TACH_HISTORY];
}

/* Mean of `count` spacings starting `skip` back from the newest. */
static uint32_t mean(const dc_tach_t *t, uint8_t skip, uint8_t count)
{
    uint64_t sum = 0;
    for (uint8_t i = 0; i < count; i++) sum += recent(t, (uint8_t)(skip + i));
    return count ? (uint32_t)(sum / count) : 0;
}

static bool within(uint32_t value, uint64_t target, unsigned percent)
{
    uint64_t tol = target * percent / 100;
    return (uint64_t)value + tol >= target && (uint64_t)value <= target + tol;
}

static void record_miss(dc_tach_t *t, uint64_t now_us, uint8_t pulses)
{
    t->missed_total += pulses;
    for (uint8_t i = 0; i < pulses && i < 3; i++) {
        t->miss_us[2] = t->miss_us[1];
        t->miss_us[1] = t->miss_us[0];
        t->miss_us[0] = now_us;
        if (t->miss_n < 3) t->miss_n++;
    }
}

void dc_tach_pulse(dc_tach_t *t, uint64_t now_us)
{
    if (t->cfg.pulses_per_rev == 0) return;

    if (t->lost && !t->resuming) { /* the signal is coming back: measure from scratch */
        t->resuming = true;
        clear_history(t);
    }
    t->stopped_known = false; /* a pulse means something moved */

    if (!t->have_last) {
        t->have_last = true;
        t->last_us = now_us;
        return;
    }
    if (now_us <= t->last_us) return;

    uint64_t gap = now_us - t->last_us;
    if (gap < t->cfg.min_interval_us) {
        t->glitch_total++;
        return;
    }
    if (gap >= t->cfg.stop_timeout_us) { /* first pulse after a stop */
        clear_history(t);
        t->have_last = true;
        t->last_us = now_us;
        return;
    }
    uint32_t dt = (uint32_t)gap;

    if (t->pending_k) {
        /* The last gap looked like missed pulses. If the spacing is now back to
         * what it was, it was. If not, the spindle really did slow down, so put
         * the true gap back in place of the evened-out ones. */
        if (within(dt, t->pending_ref, 30)) {
            record_miss(t, now_us, (uint8_t)(t->pending_k - 1));
        } else {
            pop(t, t->pending_k);
            push(t, t->pending_dt);
        }
        t->pending_k = 0;
    }

    if (t->n >= 3) {
        uint32_t ref = mean(t, 0, 3);
        if ((uint64_t)dt * 100 < (uint64_t)ref * 35) { /* far too soon: noise */
            t->glitch_total++;
            return;
        }
        uint32_t k = ref ? (dt + ref / 2) / ref : 1;
        if (k >= 2 && k <= 4 && within(dt, (uint64_t)k * ref, 20)) {
            t->pending_k = (uint8_t)k;
            t->pending_dt = dt;
            t->pending_ref = ref;
            for (uint32_t i = 0; i < k; i++) push(t, dt / k);
            t->last_us = now_us;
            return;
        }
    }
    push(t, dt);
    t->last_us = now_us;
    /* A lost signal counts as back only once there is a speed to show again. */
    if (t->lost && t->n >= 2) {
        t->lost = false;
        t->resuming = false;
    }
}

/* A gap that was taken for missed pulses needs the next pulse to arrive on time
 * to confirm it. Once that pulse is overdue the gap was a real slow-down. */
static void settle_pending(dc_tach_t *t, uint64_t since)
{
    if (!t->pending_k) return;
    if (since <= (uint64_t)t->pending_ref + (uint64_t)t->pending_ref * 30 / 100) return;
    pop(t, t->pending_k);
    push(t, t->pending_dt);
    t->pending_k = 0;
}

static void set_stopped(dc_tach_t *t, uint64_t now_us, dc_tach_reading_t *out)
{
    if (!t->stopped_known) {
        t->stopped_known = true;
        t->stopped_since_us = now_us;
    }
    uint64_t still = now_us - t->stopped_since_us;
    out->health = DC_TACH_STOPPED;
    out->valid = true;
    out->rpm_x10 = 0;
    out->stopped_for_us = still > UINT32_MAX ? UINT32_MAX : (uint32_t)still;
}

void dc_tach_update(dc_tach_t *t, uint64_t now_us, dc_presence_t presence,
                    dc_tach_reading_t *out)
{
    memset(out, 0, sizeof *out);
    out->missed_total = t->missed_total;
    out->glitch_total = t->glitch_total;

    if (t->cfg.pulses_per_rev == 0) {
        out->health = DC_TACH_NOT_SET_UP;
        return;
    }
    if (presence == DC_PRESENT_NO) {
        clear_history(t);
        t->lost = false;
        t->resuming = false;
        t->stopped_known = false;
        out->health = DC_TACH_UNPLUGGED;
        return;
    }
    if (t->lost) {
        out->health = DC_TACH_LOST;
        out->lost_rpm_x10 = t->lost_rpm_x10;
        return;
    }

    uint64_t since = (t->have_last && now_us > t->last_us) ? now_us - t->last_us : 0;
    settle_pending(t, since);

    if (t->n == 0) {
        /* Fewer than two pulses so far. One lone pulse is motion, but there is
         * no speed to show yet, so the spindle reads as stopped until either a
         * second pulse arrives or the stop time runs out. */
        if (t->have_last && since < t->cfg.stop_timeout_us) {
            out->health = DC_TACH_STOPPED;
            out->valid = true;
            return;
        }
        t->have_last = false;
        set_stopped(t, now_us, out);
        return;
    }

    if (since >= t->cfg.stop_timeout_us) {
        clear_history(t);
        set_stopped(t, now_us, out);
        return;
    }

    uint8_t ppr = t->cfg.pulses_per_rev;
    uint8_t m = t->n < ppr ? t->n : ppr;
    /* Summing one full turn of spacings cancels uneven magnet spacing. */
    uint64_t rev_us = (uint64_t)mean(t, 0, m) * ppr;
    if (rev_us == 0) rev_us = 1;
    uint32_t rpm_x10 = (uint32_t)(600000000ULL / rev_us);
    uint32_t last_dt = recent(t, 0);

    /* Sudden loss. A spindle cannot go from a steady speed to nothing inside a
     * few magnet spacings: the spacings would have grown first. Steady pulses
     * followed by silence therefore means the signal went, not the spindle. */
    if (t->n >= 4 && rpm_x10 >= (uint32_t)t->cfg.lost_min_rpm * 10 &&
        since > (uint64_t)last_dt * 4) {
        uint32_t before = mean(t, 1, 3);
        if ((uint64_t)last_dt * 100 <= (uint64_t)before * 125) {
            t->lost = true;
            t->lost_rpm_x10 = rpm_x10;
            out->health = DC_TACH_LOST;
            out->lost_rpm_x10 = rpm_x10;
            return;
        }
    }

    /* Coasting down: once a pulse is overdue the speed can be no higher than
     * the silence allows, so the reading falls smoothly instead of freezing. */
    if (since > (uint64_t)last_dt + last_dt / 2) {
        uint64_t slowest = since * ppr;
        if (slowest > rev_us) rpm_x10 = (uint32_t)(600000000ULL / slowest);
    }

    bool weak = t->miss_n >= t->cfg.weak_count &&
                now_us - t->miss_us[t->cfg.weak_count - 1] <= t->cfg.weak_window_us;
    out->health = weak ? DC_TACH_WEAK : DC_TACH_LIVE;
    out->valid = true;
    out->rpm_x10 = rpm_x10;
}

void dc_tach_ack_lost(dc_tach_t *t, uint64_t now_us)
{
    if (!t->lost) return;
    t->lost = false;
    t->resuming = false;
    clear_history(t);
    t->stopped_known = true;
    t->stopped_since_us = now_us;
}
