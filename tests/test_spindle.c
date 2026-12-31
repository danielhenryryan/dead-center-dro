#include "dc/dc_spindle.h"
#include "dc_test.h"

int main(void)
{
    /* pi x 1.000 in x 570 RPM / 12 = 149.2 ft/min */
    CHECK_NEAR(dc_sfm_x10(5700, 1000), 1492, 1);
    /* pi x 4.000 in x 250 RPM / 12 = 261.8 ft/min */
    CHECK_NEAR(dc_sfm_x10(2500, 4000), 2618, 1);
    CHECK_EQ(dc_sfm_x10(0, 1000), 0);

    /* 100 ft/min on a 1 in bar is 382 RPM, and the two functions agree. */
    CHECK_EQ(dc_rpm_for_sfm(100, 1000), 382);
    CHECK_NEAR(dc_sfm_x10(dc_rpm_for_sfm(300, 2500) * 10, 2500), 3000, 4);
    CHECK_EQ(dc_rpm_for_sfm(100, 0), 0);

    /* Target band: +/-5 % to get on, +/-6 % to stay on. */
    CHECK_EQ(dc_target_state(DC_TARGET_NONE, 7500, 750), DC_TARGET_ON);
    CHECK_EQ(dc_target_state(DC_TARGET_NONE, 7125, 750), DC_TARGET_ON);    /* exactly -5 % */
    CHECK_EQ(dc_target_state(DC_TARGET_NONE, 7100, 750), DC_TARGET_BELOW);
    CHECK_EQ(dc_target_state(DC_TARGET_ON, 7100, 750), DC_TARGET_ON);      /* held */
    CHECK_EQ(dc_target_state(DC_TARGET_ON, 7000, 750), DC_TARGET_BELOW);   /* past -6 % */
    CHECK_EQ(dc_target_state(DC_TARGET_NONE, 7900, 750), DC_TARGET_ABOVE);
    CHECK_EQ(dc_target_state(DC_TARGET_ON, 7900, 750), DC_TARGET_ON);
    CHECK_EQ(dc_target_state(DC_TARGET_ON, 8000, 750), DC_TARGET_ABOVE);
    CHECK_EQ(dc_target_state(DC_TARGET_ON, 0, 750), DC_TARGET_NONE);
    CHECK_EQ(dc_target_state(DC_TARGET_ON, 7500, 0), DC_TARGET_NONE);

    /* The big digits don't flicker between two neighbors. */
    CHECK_EQ(dc_display_rpm(0, 5704), 570);
    CHECK_EQ(dc_display_rpm(570, 5706), 570);
    CHECK_EQ(dc_display_rpm(570, 5694), 570);
    CHECK_EQ(dc_display_rpm(570, 5709), 571);
    CHECK_EQ(dc_display_rpm(570, 5690), 569);
    CHECK_EQ(dc_display_rpm(570, 0), 0);

    /* Speed ranges: the lower range wins until the target nears its top. */
    const dc_machine_t *m = dc_machine_find("clausing-1301");
    CHECK(m != NULL);
    if (!m) TEST_END();
    CHECK_EQ(dc_range_for(m, 100), 0);
    CHECK_EQ(dc_range_for(m, 200), 0);   /* LOW and MID both reach it: LOW */
    CHECK_EQ(dc_range_for(m, 240), 1);   /* within 10 % of LOW's top: MID */
    CHECK_EQ(dc_range_for(m, 750), 1);
    CHECK_EQ(dc_range_for(m, 950), 2);
    CHECK_EQ(dc_range_for(m, 2000), 2);
    CHECK_EQ(dc_range_for(m, 30), -1);
    CHECK_EQ(dc_range_for(m, 2500), -1);
    CHECK_EQ(dc_range_for(0, 500), -1);

    /* The names are the manual's. */
    CHECK(m->range[0].name[0] == 'L' && m->range[1].name[0] == 'I' && m->range[2].name[0] == 'H');

    /* A speed the range cannot give means the machine is in another range. */
    const dc_range_t *mid = &m->range[1]; /* 180 to 1,000 */
    CHECK(!dc_range_excludes(mid, 7500));
    CHECK(!dc_range_excludes(mid, 10000));
    CHECK(!dc_range_excludes(mid, 10400));  /* a little over the top is allowed */
    CHECK(dc_range_excludes(mid, 10600));
    CHECK(dc_range_excludes(mid, 14800));
    CHECK(!dc_range_excludes(mid, 1750));   /* a little under the bottom too */
    CHECK(dc_range_excludes(mid, 1600));
    CHECK(!dc_range_excludes(mid, 0));      /* stopped says nothing about the range */
    CHECK(!dc_range_excludes(0, 5000));
    TEST_END();
}
