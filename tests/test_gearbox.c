#include "dc/dc_gearbox.h"
#include "dc_test.h"

#include <string.h>

int main(void)
{
    /* Corners of the chart. */
    dc_gear_t g = dc_gear(0);
    CHECK(g.sliding_gear == 'B' && g.gear_selector == 'C' && g.lever == 1);
    CHECK(strcmp(g.tpi, "4") == 0 && strcmp(g.feed, ".0374") == 0);
    g = dc_gear(53);
    CHECK(g.sliding_gear == 'A' && g.gear_selector == 'E' && g.lever == 9);
    CHECK(strcmp(g.tpi, "224") == 0 && strcmp(g.feed, ".00067") == 0);

    /* A few read straight off the plate. */
    g = dc_gear(13); /* row BD, lever 5 */
    CHECK(g.sliding_gear == 'B' && g.gear_selector == 'D' && g.lever == 5);
    CHECK_EQ(dc_gear_tpi_x100(13), 1150);
    CHECK_EQ(dc_gear_feed_millionths(13), 13000);
    CHECK_EQ(dc_gear_tpi_x100(4), 575);
    CHECK_EQ(dc_gear_feed_millionths(27), 4600);  /* A-C-1 */
    CHECK_EQ(dc_gear_feed_millionths(45), 1170);  /* A-E-1: .00117 */

    /* Out-of-range indexes give the ends. */
    CHECK_EQ(dc_gear(-5).lever, 1);
    CHECK_EQ(dc_gear(99).lever, 9);

    /* The chart runs steadily from coarse to fine with no repeats. */
    for (int i = 1; i < DC_GEAR_COUNT; i++) {
        CHECK(dc_gear_tpi_x100(i) > dc_gear_tpi_x100(i - 1));
        CHECK(dc_gear_feed_millionths(i) < dc_gear_feed_millionths(i - 1));
    }

    /* A copying check. On this gearbox feed x threads-per-inch is the same for
     * every setting (about 0.1496), so every feed must agree with its thread to
     * within one count of its last printed digit. A mistyped cell fails here. */
    for (int i = 0; i < DC_GEAR_COUNT; i++) {
        uint64_t expect = 149600ull * 100 / dc_gear_tpi_x100(i); /* millionths */
        uint64_t feed = dc_gear_feed_millionths(i);
        uint64_t one_count = strlen(dc_gear(i).feed) > 5 ? 10 : 100; /* 5 or 4 decimals */
        uint64_t gap = expect > feed ? expect - feed : feed - expect;
        if (i == 43) {
            /* A-D-8: the plate prints .00136 where the gearing gives .00138.
             * Confirmed at the lathe, and kept as printed. */
            CHECK_EQ(feed, 1360);
            CHECK(gap <= 30);
        } else {
            CHECK(gap <= one_count);
        }
        /* Each row is double the pitch of the row above. */
        if (i >= 9) CHECK_EQ(dc_gear_tpi_x100(i), dc_gear_tpi_x100(i - 9) * 2);
    }

    /* Looking a thread up. */
    CHECK_EQ(dc_gear_for_tpi_x100(1300), 15);  /* 13 TPI: B-D-7 */
    CHECK_EQ(dc_gear_for_tpi_x100(2000), 20);  /* 20 TPI: B-E-3 */
    CHECK_EQ(dc_gear_for_tpi_x100(1150), 13);  /* 11.5 TPI: pipe thread */
    CHECK_EQ(dc_gear_for_tpi_x100(1900), -1);  /* 19 TPI is not on this chart */

    /* The nearest feed. */
    CHECK_EQ(dc_gear_nearest_feed(4600), 27);
    CHECK_EQ(dc_gear_nearest_feed(5000), 26);  /* .005 asked: .0053 is nearer than .0046 */
    CHECK_EQ(dc_gear_nearest_feed(1000000), 0);
    CHECK_EQ(dc_gear_nearest_feed(0), 53);

    /* Cross feed is half. */
    CHECK_EQ(dc_gear_cross_feed_millionths(0), 18700);
    TEST_END();
}
