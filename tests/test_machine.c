/* Every machine built in must be sound, whatever its profile says. These
 * checks run over the whole table, so a new machine is covered the moment its
 * file is added. tools/machines.py makes the same checks on the files; these
 * guard the table the firmware actually carries. */
#include "dc/dc_gearbox.h"
#include "dc/dc_machine.h"
#include "dc/dc_spindle.h"
#include "dc/dc_tach.h"
#include "dc_test.h"

#include <string.h>

static bool plain(const char *s, size_t most)
{
    if (!s || !s[0] || strlen(s) > most) return false;
    for (; *s; s++) {
        if (*s < 0x20 || *s > 0x7E) return false;
    }
    return true;
}

/* Chart values are drawn in the large type, which has only these. */
static bool large_type(const char *s, size_t most)
{
    return s && s[0] && strlen(s) <= most && strspn(s, "0123456789.ABCDE-") == strlen(s);
}

static void check_machine(const dc_machine_t *m)
{
    CHECK(plain(m->id, 32));
    CHECK(plain(m->name, 24));
    CHECK(plain(m->title, 24));
    CHECK(plain(m->word_machine, 12));
    CHECK(plain(m->word_hand_turn, 12));
    CHECK(plain(m->word_work, 12));
    CHECK(plain(m->selector, 20));
    CHECK(dc_machine_find(m->id) == m);

    /* Ranges: slowest first, each a real span, and together the whole machine. */
    CHECK(m->range_count >= 1 && m->range_count <= DC_RANGES_MAX);
    uint16_t low = UINT16_MAX, high = 0;
    for (int i = 0; i < m->range_count; i++) {
        const dc_range_t *r = &m->range[i];
        CHECK(plain(r->name, 12));
        CHECK(r->min_rpm >= 5 && r->min_rpm < r->max_rpm && r->max_rpm <= 6000);
        if (i) CHECK(r->min_rpm >= m->range[i - 1].min_rpm && r->max_rpm >= m->range[i - 1].max_rpm);
        if (r->min_rpm < low) low = r->min_rpm;
        if (r->max_rpm > high) high = r->max_rpm;
        CHECK(r->mark_count <= DC_MARK_RECTS_MAX);
        for (int k = 0; k < r->mark_count; k++) {
            const dc_mark_rect_t *q = &r->mark[k];
            CHECK(q->w >= 1 && q->h >= 1);
            CHECK(q->x + q->w <= DC_MARK_GRID && q->y + q->h <= DC_MARK_GRID);
        }
        /* Every speed in a range has a range to use, and it is never the
         * wrong one for a spindle already turning at that speed. */
        for (uint32_t rpm = r->min_rpm; rpm <= r->max_rpm; rpm += 5) {
            int want = dc_range_for(m, rpm);
            CHECK(want >= 0);
            if (want >= 0) CHECK(!dc_range_excludes(&m->range[want], rpm * 10));
        }
    }
    CHECK_EQ(m->min_rpm, low);
    CHECK_EQ(m->max_rpm, high);
    CHECK(m->start_target_rpm >= m->min_rpm && m->start_target_rpm <= m->max_rpm);
    CHECK_EQ(m->start_target_rpm % 5, 0);
    CHECK(dc_range_for(m, m->start_target_rpm) >= 0);

    /* The pickup: at top speed the magnets must still pass slowly enough to be
     * told from electrical noise, with room to spare. */
    CHECK(m->pickup_magnets >= 1 && m->pickup_magnets <= 16);
    uint32_t spacing_us = 60000000u / ((uint32_t)m->max_rpm * m->pickup_magnets);
    CHECK(spacing_us >= dc_tach_default_config().min_interval_us * 3 / 2);

    /* The chart, if the machine has one. */
    const dc_chart_t *c = &m->chart;
    if (c->control_count == 0) {
        CHECK_EQ(dc_gear_count(m), 0);
        CHECK(c->gear == NULL);
        return;
    }
    CHECK(c->control_count <= DC_CHART_CONTROLS_MAX);
    CHECK(dc_gear_count(m) >= 1 && dc_gear_count(m) <= 200);
    CHECK(c->start < c->gear_count);
    for (int i = 0; i < c->control_count; i++) CHECK(plain(c->control[i], 18));
    for (int i = 0; i < dc_gear_count(m); i++) {
        const dc_gear_t *g = dc_gear(m, i);
        for (int k = 0; k < DC_CHART_CONTROLS_MAX; k++) {
            if (k < c->control_count) CHECK(large_type(g->at[k], 3));
            else CHECK(g->at[k] == NULL);
        }
        CHECK(large_type(g->tpi, 6));
        CHECK(large_type(g->feed, 6));
        CHECK(dc_gear_tpi_x100(m, i) > 0);
        CHECK(dc_gear_feed_millionths(m, i) > 0);
        /* No two settings are the same lever positions. */
        for (int j = 0; j < i; j++) {
            bool same = true;
            for (int k = 0; k < c->control_count; k++) same = same && strcmp(g->at[k], dc_gear(m, j)->at[k]) == 0;
            CHECK(!same);
        }
    }
    if (c->cross_den) {
        CHECK(c->cross_num >= 1);
        CHECK(plain(c->cross_label, 24));
    } else {
        CHECK(c->cross_label == NULL);
    }
    if (c->note) CHECK(plain(c->note, 60));
    if (c->thread_note) CHECK(plain(c->thread_note, 44));
}

int main(void)
{
    CHECK(dc_machine_count() >= 1);
    CHECK(dc_machine_at(dc_machine_count()) == NULL);
    CHECK(dc_machine_find("no-such-machine") == NULL);
    CHECK(dc_machine_find(NULL) == NULL);

    for (unsigned i = 0; i < dc_machine_count(); i++) {
        const dc_machine_t *m = dc_machine_at(i);
        CHECK(m != NULL);
        if (!m) continue;
        check_machine(m);
        /* Ids and keys are unique, so stored settings can't cross machines. */
        for (unsigned j = 0; j < i; j++) {
            CHECK(strcmp(m->id, dc_machine_at(j)->id) != 0);
            CHECK(m->key != dc_machine_at(j)->key);
        }
    }

    /* The Clausing 1301, as its manual and plates give it. */
    const dc_machine_t *m = dc_machine_find("clausing-1301");
    CHECK(m != NULL);
    if (m) {
        CHECK(strcmp(m->name, "Clausing 1301") == 0);
        CHECK(strcmp(m->title, "CLAUSING 1301") == 0);
        CHECK(!m->example);
        CHECK_EQ(m->kind, DC_KIND_LATHE);
        CHECK(strcmp(m->word_machine, "lathe") == 0);
        CHECK(strcmp(m->word_hand_turn, "chuck") == 0);
        CHECK(strcmp(m->word_work, "work") == 0);
        CHECK(strcmp(m->selector, "range selector") == 0);
        CHECK_EQ(m->pickup_magnets, 8);
        CHECK_EQ(m->min_rpm, 45);
        CHECK_EQ(m->max_rpm, 2000);
        CHECK_EQ(m->start_target_rpm, 750);
        CHECK_EQ(m->range_count, 3);
        CHECK(strcmp(m->range[0].name, "LOW") == 0 && m->range[0].min_rpm == 45 && m->range[0].max_rpm == 255);
        CHECK(strcmp(m->range[1].name, "INTERMEDIATE") == 0 && m->range[1].min_rpm == 180 && m->range[1].max_rpm == 1000);
        CHECK(strcmp(m->range[2].name, "HIGH") == 0 && m->range[2].min_rpm == 360 && m->range[2].max_rpm == 2000);
        /* The selector's marks: two small squares, a framed rectangle, two bars. */
        CHECK(m->range[0].mark_count == 2 && m->range[0].mark[0].line == 2);
        CHECK(m->range[1].mark_count == 1 && m->range[1].mark[0].w == 34);
        CHECK(m->range[2].mark_count == 2 && m->range[2].mark[0].line == 0);
    }

    /* The made-up examples say so. */
    CHECK(dc_machine_find("example-lathe") && dc_machine_find("example-lathe")->example);
    CHECK(dc_machine_find("example-mill") && dc_machine_find("example-mill")->kind == DC_KIND_MILL);
    TEST_END();
}
