#include "dc/dc_settings.h"

#include <string.h>

#define MAGIC0 'D'
#define MAGIC1 'C'
#define FORMAT 2
#define BODY_BYTES 16 /* the machine's key, then the settings */
#define RECORD_BYTES (4 + BODY_BYTES + 4) /* magic, format, length; body; checksum */

void dc_settings_defaults(dc_settings_t *s, const dc_machine_t *m)
{
    memset(s, 0, sizeof *s);
    s->setup_done = false;
    s->last_screen = DC_SCREEN_SPINDLE;
    s->muted = false;
    s->units = DC_UNITS_INCH;
    s->idle_dim_min = 5;
    s->pickup_ppr = 0;
    s->target_rpm = m ? m->start_target_rpm : 0;
    s->dia_thou = 1000;
}

bool dc_settings_valid(const dc_settings_t *s, const dc_machine_t *m)
{
    if (!m) return false;
    if (s->last_screen >= DC_SCREEN_COUNT) return false;
    if (s->last_screen == DC_SCREEN_FEEDS && m->chart.gear_count == 0) return false;
    if (s->units >= DC_UNITS_COUNT) return false;
    if (s->idle_dim_min != 0 && s->idle_dim_min != 2 && s->idle_dim_min != 5 && s->idle_dim_min != 10) return false;
    if (s->pickup_ppr > 16) return false;
    if (s->target_rpm < m->min_rpm || s->target_rpm > m->max_rpm) return false;
    if (s->dia_thou < DC_DIA_THOU_MIN || s->dia_thou > DC_DIA_THOU_MAX) return false;
    return true;
}

static uint32_t crc32(const uint8_t *p, size_t n)
{
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        c ^= p[i];
        for (int b = 0; b < 8; b++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

size_t dc_settings_encode(const dc_settings_t *s, const dc_machine_t *m, uint8_t *buf, size_t cap)
{
    if (cap < RECORD_BYTES || !dc_settings_valid(s, m)) return 0;
    uint8_t *p = buf;
    *p++ = MAGIC0;
    *p++ = MAGIC1;
    *p++ = FORMAT;
    *p++ = BODY_BYTES;
    *p++ = (uint8_t)(m->key & 0xFF);
    *p++ = (uint8_t)((m->key >> 8) & 0xFF);
    *p++ = (uint8_t)((m->key >> 16) & 0xFF);
    *p++ = (uint8_t)((m->key >> 24) & 0xFF);
    *p++ = s->setup_done ? 1 : 0;
    *p++ = s->last_screen;
    *p++ = s->muted ? 1 : 0;
    *p++ = s->units;
    *p++ = s->idle_dim_min;
    *p++ = s->pickup_ppr;
    *p++ = (uint8_t)(s->target_rpm & 0xFF);
    *p++ = (uint8_t)(s->target_rpm >> 8);
    *p++ = (uint8_t)(s->dia_thou & 0xFF);
    *p++ = (uint8_t)((s->dia_thou >> 8) & 0xFF);
    *p++ = (uint8_t)((s->dia_thou >> 16) & 0xFF);
    *p++ = (uint8_t)((s->dia_thou >> 24) & 0xFF);
    uint32_t c = crc32(buf, (size_t)(p - buf));
    *p++ = (uint8_t)(c & 0xFF);
    *p++ = (uint8_t)((c >> 8) & 0xFF);
    *p++ = (uint8_t)((c >> 16) & 0xFF);
    *p++ = (uint8_t)((c >> 24) & 0xFF);
    return (size_t)(p - buf);
}

bool dc_settings_decode(dc_settings_t *s, const dc_machine_t *m, const uint8_t *buf, size_t len)
{
    dc_settings_defaults(s, m);
    if (!m || !buf || len != RECORD_BYTES) return false;
    if (buf[0] != MAGIC0 || buf[1] != MAGIC1 || buf[2] != FORMAT || buf[3] != BODY_BYTES) return false;
    const uint8_t *e = buf + 4 + BODY_BYTES;
    uint32_t stored = (uint32_t)e[0] | ((uint32_t)e[1] << 8) | ((uint32_t)e[2] << 16) | ((uint32_t)e[3] << 24);
    if (stored != crc32(buf, 4 + BODY_BYTES)) return false;

    dc_settings_t t;
    memset(&t, 0, sizeof t);
    const uint8_t *p = buf + 4;
    uint32_t key = (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    if (key != m->key) return false; /* settings kept for a different machine */
    p += 4;
    if (p[0] > 1 || p[2] > 1) return false; /* flags must be 0 or 1 */
    t.setup_done = p[0] == 1;
    t.last_screen = p[1];
    t.muted = p[2] == 1;
    t.units = p[3];
    t.idle_dim_min = p[4];
    t.pickup_ppr = p[5];
    t.target_rpm = (uint16_t)(p[6] | (p[7] << 8));
    t.dia_thou = (uint32_t)p[8] | ((uint32_t)p[9] << 8) | ((uint32_t)p[10] << 16) | ((uint32_t)p[11] << 24);
    if (!dc_settings_valid(&t, m)) return false;
    *s = t;
    return true;
}
