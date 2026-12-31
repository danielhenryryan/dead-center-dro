#include "dc/dc_settings.h"
#include "dc_test.h"

#include <string.h>

int main(void)
{
    dc_settings_t a, b;
    uint8_t buf[DC_SETTINGS_MAX_BYTES];
    const dc_machine_t *m = dc_machine_find("clausing-1301");
    const dc_machine_t *mill = dc_machine_find("example-mill");
    CHECK(m != NULL && mill != NULL);
    if (!m || !mill) TEST_END();

    dc_settings_defaults(&a, m);
    CHECK(dc_settings_valid(&a, m));
    CHECK_EQ(a.target_rpm, 750); /* the machine's own starting target */
    CHECK(!a.setup_done);
    CHECK_EQ(a.last_screen, DC_SCREEN_SPINDLE);
    CHECK_EQ(a.pickup_ppr, 0);

    /* Round trip. */
    a.setup_done = true;
    a.last_screen = DC_SCREEN_SYSTEM;
    a.muted = true;
    a.pickup_ppr = 8;
    a.target_rpm = 1234;
    a.dia_thou = 2375;
    size_t n = dc_settings_encode(&a, m, buf, sizeof buf);
    CHECK(n > 0 && n <= DC_SETTINGS_MAX_BYTES);
    CHECK(dc_settings_decode(&b, m, buf, n));
    CHECK(b.setup_done);
    CHECK_EQ(b.last_screen, DC_SCREEN_SYSTEM);
    CHECK(b.muted);
    CHECK_EQ(b.pickup_ppr, 8);
    CHECK_EQ(b.target_rpm, 1234);
    CHECK_EQ(b.dia_thou, 2375);

    /* Too small a buffer writes nothing. */
    CHECK_EQ(dc_settings_encode(&a, m, buf, 4), 0);

    /* Nothing stored, short, long, or empty: defaults. */
    CHECK(!dc_settings_decode(&b, m, NULL, 0));
    CHECK(!b.setup_done);
    CHECK(!dc_settings_decode(&b, m, buf, n - 1));
    CHECK(!dc_settings_decode(&b, m, buf, n + 1));
    CHECK(!dc_settings_decode(&b, m, buf, 0));

    /* Any single flipped bit is caught, and leaves defaults behind. */
    for (size_t byte = 0; byte < n; byte++) {
        for (int bit = 0; bit < 8; bit++) {
            uint8_t bad[DC_SETTINGS_MAX_BYTES];
            memcpy(bad, buf, n);
            bad[byte] ^= (uint8_t)(1u << bit);
            CHECK(!dc_settings_decode(&b, m, bad, n));
            CHECK_EQ(b.target_rpm, 750);
        }
    }

    /* Out-of-range values can't be written or read. */
    dc_settings_t bad = a;
    bad.target_rpm = 9000;
    CHECK(!dc_settings_valid(&bad, m));
    CHECK_EQ(dc_settings_encode(&bad, m, buf, sizeof buf), 0);
    bad = a;
    bad.last_screen = DC_SCREEN_COUNT;
    CHECK(!dc_settings_valid(&bad, m));
    bad = a;
    bad.dia_thou = 0;
    CHECK(!dc_settings_valid(&bad, m));
    bad = a;
    bad.idle_dim_min = 3;
    CHECK(!dc_settings_valid(&bad, m));
    bad = a;
    bad.pickup_ppr = 200;
    CHECK(!dc_settings_valid(&bad, m));

    /* The target's limits are the machine's: 45 to 2,000 RPM on the Clausing. */
    bad = a;
    bad.target_rpm = 44;
    CHECK(!dc_settings_valid(&bad, m));
    bad.target_rpm = 45;
    CHECK(dc_settings_valid(&bad, m));
    bad.target_rpm = 2000;
    CHECK(dc_settings_valid(&bad, m));
    bad.target_rpm = 2001;
    CHECK(!dc_settings_valid(&bad, m));
    bad.target_rpm = 3000; /* fine on a machine that goes that fast */
    CHECK(dc_settings_valid(&bad, mill));

    /* Settings kept for one machine are not used on another, even when every
     * value would be in range there. */
    n = dc_settings_encode(&a, m, buf, sizeof buf);
    CHECK(n > 0);
    CHECK(dc_settings_decode(&b, m, buf, n));
    CHECK(!dc_settings_decode(&b, mill, buf, n));
    CHECK(!b.setup_done);
    CHECK_EQ(b.target_rpm, mill->start_target_rpm);

    /* A machine with no feed chart can't come back on the chart screen. */
    dc_settings_defaults(&bad, mill);
    bad.last_screen = DC_SCREEN_FEEDS;
    CHECK(!dc_settings_valid(&bad, mill));
    CHECK(dc_settings_valid(&bad, m));

    /* No machine: nothing is valid, and nothing is written or read. */
    CHECK(!dc_settings_valid(&a, NULL));
    CHECK_EQ(dc_settings_encode(&a, NULL, buf, sizeof buf), 0);
    CHECK(!dc_settings_decode(&b, NULL, buf, n));
    TEST_END();
}
