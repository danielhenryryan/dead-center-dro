#include "dc/dc_hold.h"
#include "dc_test.h"

static dc_hold_t h;

int main(void)
{
    uint64_t now = 1000000, last;
    CHECK(!dc_hold_step(&h, true, now)); /* held, but never pressed */

    dc_hold_start(&h, now);
    last = now;
    now += DC_HOLD_DELAY_US - 1;
    CHECK(!dc_hold_step(&h, true, now));
    now += 1;
    CHECK(dc_hold_step(&h, true, now));
    last = now;

    /* Each gap is no longer than the one before, and none is too short. */
    uint64_t before = DC_HOLD_SLOW_US, first = 0;
    for (int steps = 0; steps < 40;) {
        now += 1000;
        if (!dc_hold_step(&h, true, now)) continue;
        uint64_t gap = now - last;
        if (!first) first = gap;
        CHECK(gap <= before);
        CHECK(gap >= DC_HOLD_FAST_US);
        before = gap;
        last = now;
        steps++;
    }
    CHECK_EQ(first, DC_HOLD_SLOW_US);
    CHECK_EQ(before, DC_HOLD_FAST_US);

    /* A frame that came late gives one step, not all that were missed. */
    now += 2000000;
    CHECK(dc_hold_step(&h, true, now));
    CHECK(!dc_hold_step(&h, true, now + 1000));

    /* Let go: over, until the next press, which starts slowly again. */
    CHECK(!dc_hold_step(&h, false, now));
    CHECK(!dc_hold_step(&h, true, now + 5000000));
    now += 6000000;
    dc_hold_start(&h, now);
    CHECK(!dc_hold_step(&h, true, now + DC_HOLD_DELAY_US - 1));
    CHECK(dc_hold_step(&h, true, now + DC_HOLD_DELAY_US));
    CHECK(!dc_hold_step(&h, true, now + DC_HOLD_DELAY_US + DC_HOLD_SLOW_US - 1));

    dc_hold_stop(&h);
    CHECK(!dc_hold_step(&h, true, now + 9000000));
    TEST_END();
}
