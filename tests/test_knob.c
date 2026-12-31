#include "dc/dc_knob.h"
#include "dc_test.h"

static dc_knob_t k;
static uint64_t now;

/* One detent, `ms` after the last one. Returns the gear it turned in. */
static uint8_t click(int direction, uint32_t ms)
{
    now += (uint64_t)ms * 1000;
    return dc_knob_gear(&k, direction, now);
}

int main(void)
{
    /* ---- moving a value ---- */
    /* Fine steps of 5 from anywhere stay on multiples of 5. */
    CHECK_EQ(dc_knob_move(750, 1, 5, 45, 2000), 755);
    CHECK_EQ(dc_knob_move(750, -3, 5, 45, 2000), 735);
    /* It stops dead at the limits, and comes back off them on the same grid.
     * (The fault this replaces: after hitting 45, steps of 10 gave 55, 65, ...) */
    CHECK_EQ(dc_knob_move(50, -1, 5, 45, 2000), 45);
    CHECK_EQ(dc_knob_move(45, -5, 5, 45, 2000), 45);
    CHECK_EQ(dc_knob_move(45, 1, 5, 45, 2000), 50);
    CHECK_EQ(dc_knob_move(45, 1, 10, 45, 2000), 50);
    CHECK_EQ(dc_knob_move(45, 2, 10, 45, 2000), 60);
    CHECK_EQ(dc_knob_move(45, 1, 25, 45, 2000), 50);
    CHECK_EQ(dc_knob_move(1995, 1, 5, 45, 2000), 2000);
    CHECK_EQ(dc_knob_move(2000, 9, 25, 45, 2000), 2000);
    CHECK_EQ(dc_knob_move(2000, -1, 5, 45, 2000), 1995);
    CHECK_EQ(dc_knob_move(2000, -1, 25, 45, 2000), 1975);
    /* Bigger steps land on round numbers for that step. */
    CHECK_EQ(dc_knob_move(755, 1, 25, 45, 2000), 775);
    CHECK_EQ(dc_knob_move(755, -1, 25, 45, 2000), 750);
    CHECK_EQ(dc_knob_move(755, 1, 10, 45, 2000), 760);
    CHECK_EQ(dc_knob_move(760, -1, 10, 45, 2000), 750);
    CHECK_EQ(dc_knob_move(755, 3, 25, 45, 2000), 825);
    /* Odd inputs are harmless. */
    CHECK_EQ(dc_knob_move(750, 0, 5, 45, 2000), 750);
    CHECK_EQ(dc_knob_move(10, 0, 5, 45, 2000), 45);
    CHECK_EQ(dc_knob_move(750, 1, 0, 45, 2000), 750);
    CHECK_EQ(dc_knob_move(3, -1, 5, 0, 100), 0);

    /* ---- which gear ---- */
    dc_knob_reset(&k);
    now = 1000000;

    /* A slow, careful turn is always fine, however long it goes on. */
    for (int i = 0; i < 40; i++) CHECK_EQ(click(1, 200), 0);
    /* A steady medium pace, eight detents a second, is still fine. */
    for (int i = 0; i < 40; i++) CHECK_EQ(click(1, 125), 0);

    /* A brisk turn shifts to the middle gear, but not on its first detents. */
    click(1, 400);
    CHECK_EQ(click(1, 60), 0);
    CHECK_EQ(click(1, 60), 0);
    CHECK_EQ(click(1, 60), 1);
    CHECK_EQ(click(1, 60), 1);

    /* A fast spin reaches the top gear, but again not on its first detents. */
    click(1, 400);
    CHECK_EQ(click(1, 20), 0);
    CHECK_EQ(click(1, 20), 0);
    CHECK_EQ(click(1, 20), 2);
    CHECK_EQ(click(1, 20), 2);

    /* Slowing down shifts back down without a pause. */
    CHECK_EQ(click(1, 100), 1);
    CHECK_EQ(click(1, 120), 1);
    CHECK_EQ(click(1, 120), 0);

    /* One quick flick of two detents cannot shift up. */
    click(1, 400);
    CHECK_EQ(click(1, 15), 0);
    CHECK_EQ(click(1, 300), 0);

    /* A pause drops to fine at once. */
    click(1, 400);
    click(1, 20); click(1, 20);
    CHECK_EQ(click(1, 20), 2);
    CHECK_EQ(click(1, 160), 0);

    /* So does reversing: correcting an overshoot is always fine. */
    click(1, 400);
    click(1, 20); click(1, 20);
    CHECK_EQ(click(1, 20), 2);
    CHECK_EQ(click(-1, 20), 0);
    CHECK_EQ(click(-1, 20), 0);

    /* Detents reported together count as that many, sharing the time. */
    dc_knob_reset(&k);
    now += 1000000;
    CHECK_EQ(dc_knob_gear(&k, 1, now), 0);
    now += 60000;
    CHECK_EQ(dc_knob_gear(&k, 3, now), 2); /* three detents in 60 ms */
    CHECK_EQ(dc_knob_gear(&k, 0, now), 0);
    TEST_END();
}
