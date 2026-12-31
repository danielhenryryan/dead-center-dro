#include "dc/dc_gearbox.h"
#include "dc_test.h"

#include <string.h>

/* True if the setting has these three lever positions. */
static bool at(const dc_gear_t *g, const char *a, const char *b, const char *c)
{
    return g && strcmp(g->at[0], a) == 0 && strcmp(g->at[1], b) == 0 && strcmp(g->at[2], c) == 0;
}

/* The Clausing 1301's chart, as copied from the plate on its gearbox. */
static void clausing_chart(void)
{
    const dc_machine_t *m = dc_machine_find("clausing-1301");
    CHECK(m != NULL);
    if (!m) return;
    CHECK_EQ(dc_gear_count(m), 54);
    CHECK_EQ(m->chart.control_count, 3);
    CHECK(strcmp(m->chart.control[0], "SLIDING GEAR LEVER") == 0);
    CHECK(strcmp(m->chart.control[1], "GEAR SELECTOR") == 0);
    CHECK(strcmp(m->chart.control[2], "THREAD-FEED LEVER") == 0);
    CHECK_EQ(m->chart.start, 27); /* A-C-1, a common finishing feed */
    CHECK(at(dc_gear(m, m->chart.start), "A", "C", "1"));

    /* Corners of the chart. */
    const dc_gear_t *g = dc_gear(m, 0);
    CHECK(at(g, "B", "C", "1"));
    CHECK(strcmp(g->tpi, "4") == 0 && strcmp(g->feed, ".0374") == 0);
    g = dc_gear(m, 53);
    CHECK(at(g, "A", "E", "9"));
    CHECK(strcmp(g->tpi, "224") == 0 && strcmp(g->feed, ".00067") == 0);

    /* A few read straight off the plate. */
    CHECK(at(dc_gear(m, 13), "B", "D", "5"));
    CHECK_EQ(dc_gear_tpi_x100(m, 13), 1150);
    CHECK_EQ(dc_gear_feed_millionths(m, 13), 13000);
    CHECK_EQ(dc_gear_tpi_x100(m, 4), 575);
    CHECK_EQ(dc_gear_feed_millionths(m, 27), 4600);  /* A-C-1 */
    CHECK_EQ(dc_gear_feed_millionths(m, 45), 1170);  /* A-E-1: .00117 */

    /* Out-of-range indexes give the ends. */
    CHECK(at(dc_gear(m, -5), "B", "C", "1"));
    CHECK(at(dc_gear(m, 99), "A", "E", "9"));

    /* The chart runs steadily from coarse to fine with no repeats. */
    for (int i = 1; i < dc_gear_count(m); i++) {
        CHECK(dc_gear_tpi_x100(m, i) > dc_gear_tpi_x100(m, i - 1));
        CHECK(dc_gear_feed_millionths(m, i) < dc_gear_feed_millionths(m, i - 1));
    }

    /* A copying check. On this gearbox feed x threads-per-inch is the same for
     * every setting (about 0.1496), so every feed must agree with its thread to
     * within one count of its last printed digit. A mistyped cell fails here. */
    for (int i = 0; i < dc_gear_count(m); i++) {
        uint64_t expect = 149600ull * 100 / dc_gear_tpi_x100(m, i); /* millionths */
        uint64_t feed = dc_gear_feed_millionths(m, i);
        uint64_t one_count = strlen(dc_gear(m, i)->feed) > 5 ? 10 : 100; /* 5 or 4 decimals */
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
        if (i >= 9) CHECK_EQ(dc_gear_tpi_x100(m, i), dc_gear_tpi_x100(m, i - 9) * 2);
    }

    /* Looking a thread up. */
    CHECK_EQ(dc_gear_for_tpi_x100(m, 1300), 15);  /* 13 TPI: B-D-7 */
    CHECK_EQ(dc_gear_for_tpi_x100(m, 2000), 20);  /* 20 TPI: B-E-3 */
    CHECK_EQ(dc_gear_for_tpi_x100(m, 1150), 13);  /* 11.5 TPI: pipe thread */
    CHECK_EQ(dc_gear_for_tpi_x100(m, 1900), -1);  /* 19 TPI is not on this chart */

    /* The nearest feed. */
    CHECK_EQ(dc_gear_nearest_feed(m, 4600), 27);
    CHECK_EQ(dc_gear_nearest_feed(m, 5000), 26);  /* .005 asked: .0053 is nearer than .0046 */
    CHECK_EQ(dc_gear_nearest_feed(m, 1000000), 0);
    CHECK_EQ(dc_gear_nearest_feed(m, 0), 53);

    /* Cross feed is half, as the plate says. */
    CHECK_EQ(dc_gear_cross_feed_millionths(m, 0), 18700);
    CHECK(strcmp(m->chart.cross_label, "Cross feed is half") == 0);
    CHECK(strcmp(m->chart.note, "Stop the spindle before moving any of these levers.") == 0);
    CHECK(strcmp(m->chart.thread_note, "Use the half nut lever for threading.") == 0);
}

/* A chart of a different shape: two controls, and a cell the plate leaves blank. */
static void another_shape(void)
{
    const dc_machine_t *m = dc_machine_find("example-lathe");
    CHECK(m != NULL);
    if (!m) return;
    CHECK_EQ(m->chart.control_count, 2);
    CHECK_EQ(dc_gear_count(m), 11); /* 3 rows of 4, less the blank */
    const dc_gear_t *g = dc_gear(m, 10);
    CHECK(strcmp(g->at[0], "C") == 0 && strcmp(g->at[1], "3") == 0 && g->at[2] == NULL);
    CHECK(strcmp(dc_gear(m, m->chart.start)->at[0], "B") == 0);
    CHECK_EQ(dc_gear_tpi_x100(m, 4), 1600);
    CHECK_EQ(dc_gear_for_tpi_x100(m, 4800), 10);
    CHECK_EQ(dc_gear_cross_feed_millionths(m, 0), 0); /* this plate states none */
    CHECK(m->chart.thread_note == NULL);
}

/* A machine with no chart at all, and no machine at all: nothing to look up. */
static void no_chart(void)
{
    const dc_machine_t *m = dc_machine_find("example-mill");
    CHECK(m != NULL);
    CHECK_EQ(dc_gear_count(m), 0);
    CHECK(dc_gear(m, 0) == NULL);
    CHECK_EQ(dc_gear_tpi_x100(m, 0), 0);
    CHECK_EQ(dc_gear_feed_millionths(m, 3), 0);
    CHECK_EQ(dc_gear_cross_feed_millionths(m, 0), 0);
    CHECK_EQ(dc_gear_for_tpi_x100(m, 1300), -1);
    CHECK_EQ(dc_gear_nearest_feed(m, 5000), -1);
    CHECK_EQ(dc_gear_count(NULL), 0);
    CHECK(dc_gear(NULL, 0) == NULL);
    CHECK_EQ(dc_gear_nearest_feed(NULL, 5000), -1);
}

int main(void)
{
    clausing_chart();
    another_shape();
    no_chart();
    TEST_END();
}
