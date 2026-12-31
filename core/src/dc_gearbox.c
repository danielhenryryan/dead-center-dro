#include "dc/dc_gearbox.h"

#include <stddef.h>

int dc_gear_count(const dc_machine_t *m)
{
    return m && m->chart.gear ? m->chart.gear_count : 0;
}

const dc_gear_t *dc_gear(const dc_machine_t *m, int index)
{
    int count = dc_gear_count(m);
    if (count == 0) return NULL;
    if (index < 0) index = 0;
    if (index >= count) index = count - 1;
    return &m->chart.gear[index];
}

/* Reads a plain decimal such as "11.5" or ".0130" as a whole number of
 * 1/scale units, where scale is a power of ten. */
static uint32_t parse(const char *s, uint32_t scale)
{
    uint64_t whole = 0, frac = 0, place = 1;
    for (; *s >= '0' && *s <= '9'; s++) whole = whole * 10 + (uint64_t)(*s - '0');
    if (*s == '.') {
        for (s++; *s >= '0' && *s <= '9' && place < scale; s++) {
            frac = frac * 10 + (uint64_t)(*s - '0');
            place *= 10;
        }
    }
    return (uint32_t)(whole * scale + frac * (scale / place));
}

uint32_t dc_gear_tpi_x100(const dc_machine_t *m, int index)
{
    const dc_gear_t *g = dc_gear(m, index);
    return g ? parse(g->tpi, 100) : 0;
}

uint32_t dc_gear_feed_millionths(const dc_machine_t *m, int index)
{
    const dc_gear_t *g = dc_gear(m, index);
    return g ? parse(g->feed, 1000000) : 0;
}

uint32_t dc_gear_cross_feed_millionths(const dc_machine_t *m, int index)
{
    if (!m || m->chart.cross_den == 0) return 0;
    uint64_t feed = dc_gear_feed_millionths(m, index);
    return (uint32_t)(feed * m->chart.cross_num / m->chart.cross_den);
}

int dc_gear_for_tpi_x100(const dc_machine_t *m, uint32_t tpi_x100)
{
    int count = dc_gear_count(m);
    for (int i = 0; i < count; i++) {
        if (dc_gear_tpi_x100(m, i) == tpi_x100) return i;
    }
    return -1;
}

int dc_gear_nearest_feed(const dc_machine_t *m, uint32_t feed_millionths)
{
    int count = dc_gear_count(m);
    int best = -1;
    uint32_t best_gap = UINT32_MAX;
    for (int i = 0; i < count; i++) {
        uint32_t f = dc_gear_feed_millionths(m, i);
        uint32_t gap = f > feed_millionths ? f - feed_millionths : feed_millionths - f;
        if (gap < best_gap) {
            best_gap = gap;
            best = i;
        }
    }
    return best;
}
