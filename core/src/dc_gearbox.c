#include "dc/dc_gearbox.h"

#define ROWS 6
#define COLS 9

/* Rows as the plate lists them, top to bottom. */
static const char ROW[ROWS][2] = { { 'B', 'C' }, { 'B', 'D' }, { 'B', 'E' }, { 'A', 'C' }, { 'A', 'D' }, { 'A', 'E' } };

static const char *const TPI[ROWS][COLS] = {
    { "4", "4.5", "5", "5.5", "5.75", "6", "6.5", "6.75", "7" },
    { "8", "9", "10", "11", "11.5", "12", "13", "13.5", "14" },
    { "16", "18", "20", "22", "23", "24", "26", "27", "28" },
    { "32", "36", "40", "44", "46", "48", "52", "54", "56" },
    { "64", "72", "80", "88", "92", "96", "104", "108", "112" },
    { "128", "144", "160", "176", "184", "192", "208", "216", "224" },
};

/* Every cell is as the plate prints it; the two worn ones (B-E-8 and A-D-8)
 * were confirmed by the owner at the lathe. A-D-8 reads .00136 on the plate,
 * where the gearing works out to about .00138. The plate's figure is kept so
 * the screen and the lathe agree. */
static const char *const FEED[ROWS][COLS] = {
    { ".0374", ".0332", ".0299", ".0272", ".0260", ".0249", ".0230", ".0221", ".0213" },
    { ".0187", ".0166", ".0149", ".0136", ".0130", ".0124", ".0115", ".0110", ".0106" },
    { ".0093", ".0083", ".0074", ".0068", ".0065", ".0062", ".0057", ".0055", ".0053" },
    { ".0046", ".0041", ".0037", ".0034", ".0032", ".0031", ".0028", ".0027", ".0026" },
    { ".0023", ".0020", ".0018", ".0017", ".0016", ".0015", ".0014", ".00136", ".00134" },
    { ".00117", ".00104", ".00093", ".00085", ".00081", ".00078", ".00072", ".00069", ".00067" },
};

static int clamp(int index)
{
    if (index < 0) return 0;
    if (index >= DC_GEAR_COUNT) return DC_GEAR_COUNT - 1;
    return index;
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

dc_gear_t dc_gear(int index)
{
    int i = clamp(index);
    dc_gear_t g;
    g.sliding_gear = ROW[i / COLS][0];
    g.gear_selector = ROW[i / COLS][1];
    g.lever = (uint8_t)(i % COLS + 1);
    g.tpi = TPI[i / COLS][i % COLS];
    g.feed = FEED[i / COLS][i % COLS];
    return g;
}

uint32_t dc_gear_tpi_x100(int index)
{
    return parse(dc_gear(index).tpi, 100);
}

uint32_t dc_gear_feed_millionths(int index)
{
    return parse(dc_gear(index).feed, 1000000);
}

uint32_t dc_gear_cross_feed_millionths(int index)
{
    return dc_gear_feed_millionths(index) / 2;
}

int dc_gear_for_tpi_x100(uint32_t tpi_x100)
{
    for (int i = 0; i < DC_GEAR_COUNT; i++) {
        if (dc_gear_tpi_x100(i) == tpi_x100) return i;
    }
    return -1;
}

int dc_gear_nearest_feed(uint32_t feed_millionths)
{
    int best = 0;
    uint32_t best_gap = UINT32_MAX;
    for (int i = 0; i < DC_GEAR_COUNT; i++) {
        uint32_t f = dc_gear_feed_millionths(i);
        uint32_t gap = f > feed_millionths ? f - feed_millionths : feed_millionths - f;
        if (gap < best_gap) {
            best_gap = gap;
            best = i;
        }
    }
    return best;
}
