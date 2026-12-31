#include "dc/dc_spindle.h"

/* pi x 1,000,000 */
#define PI_MICRO 3141593ULL

uint32_t dc_sfm_x10(uint32_t rpm_x10, uint32_t dia_thou)
{
    /* (rpm_x10 / 10) x (dia_thou / 1000) x pi / 12, times 10 for the result */
    uint64_t n = (uint64_t)rpm_x10 * dia_thou * PI_MICRO;
    uint64_t d = 12ULL * 1000ULL * 1000000ULL;
    uint64_t v = (n + d / 2) / d;
    return v > UINT32_MAX ? UINT32_MAX : (uint32_t)v;
}

uint32_t dc_rpm_for_sfm(uint32_t sfm, uint32_t dia_thou)
{
    if (dia_thou == 0) return 0;
    uint64_t n = (uint64_t)sfm * 12ULL * 1000ULL * 1000000ULL;
    uint64_t d = (uint64_t)dia_thou * PI_MICRO;
    uint64_t v = (n + d / 2) / d;
    return v > UINT32_MAX ? UINT32_MAX : (uint32_t)v;
}

dc_target_state_t dc_target_state(dc_target_state_t previous, uint32_t rpm_x10, uint32_t target_rpm)
{
    if (target_rpm == 0 || rpm_x10 == 0) return DC_TARGET_NONE;
    uint64_t rpm = (uint64_t)rpm_x10 * 100;        /* thousandths of an RPM */
    uint64_t target = (uint64_t)target_rpm * 1000;
    unsigned band = previous == DC_TARGET_ON ? DC_TARGET_HOLD_PERMILLE : DC_TARGET_BAND_PERMILLE;
    uint64_t tol = target * band / 1000;
    if (rpm + tol < target) return DC_TARGET_BELOW;
    if (rpm > target + tol) return DC_TARGET_ABOVE;
    return DC_TARGET_ON;
}

uint32_t dc_display_rpm(uint32_t shown_rpm, uint32_t rpm_x10)
{
    if (rpm_x10 == 0) return 0;
    uint32_t shown_x10 = shown_rpm * 10;
    uint32_t diff = rpm_x10 > shown_x10 ? rpm_x10 - shown_x10 : shown_x10 - rpm_x10;
    if (diff < 8) return shown_rpm; /* within 0.8 RPM of what is on screen */
    return (rpm_x10 + 5) / 10;
}

const dc_machine_t *dc_machine_clausing_1301(void)
{
    static const dc_machine_t m = {
        "Clausing 1301", 45, 2000, 3,
        { { "LOW", 45, 255 }, { "INTERMEDIATE", 180, 1000 }, { "HIGH", 360, 2000 }, { 0, 0, 0 } }
    };
    return &m;
}

bool dc_range_excludes(const dc_range_t *r, uint32_t rpm_x10)
{
    if (!r || rpm_x10 == 0) return false;
    uint64_t rpm = (uint64_t)rpm_x10 * 10;          /* hundredths of an RPM */
    uint64_t low = (uint64_t)r->min_rpm * 95;       /* 5 % under the bottom */
    uint64_t high = (uint64_t)r->max_rpm * 105;     /* 5 % over the top     */
    return rpm < low || rpm > high;
}

int dc_range_for(const dc_machine_t *m, uint32_t target_rpm)
{
    if (!m) return -1;
    for (int i = 0; i < m->range_count; i++) {
        const dc_range_t *r = &m->range[i];
        if (target_rpm < r->min_rpm || target_rpm > r->max_rpm) continue;
        bool near_top = (uint64_t)target_rpm * 10 > (uint64_t)r->max_rpm * 9;
        bool next_fits = i + 1 < m->range_count && target_rpm >= m->range[i + 1].min_rpm &&
                         target_rpm <= m->range[i + 1].max_rpm;
        if (near_top && next_fits) continue;
        return i;
    }
    return -1;
}
