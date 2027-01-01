#include "dc/dc_panel.h"
#include "dc_test.h"

static dc_keys_t k;
static dc_detents_t d;
static uint64_t now = 1000000;

/* Hold a raw level for `ms`, read every millisecond. Returns how many presses
 * of any key were reported. */
static int keys(uint8_t raw, int ms)
{
    int presses = 0;
    for (int i = 0; i < ms; i++) {
        now += 1000;
        for (uint8_t p = dc_keys_update(&k, raw, now); p; p = (uint8_t)(p & (p - 1))) presses++;
    }
    return presses;
}

static int turn(int32_t count, uint32_t ms)
{
    now += (uint64_t)ms * 1000;
    return dc_detents_update(&d, count, 4, now);
}

int main(void)
{
    /* ---- keys ---- */
    dc_keys_init(&k, 0, now);
    CHECK_EQ(keys(0, 50), 0);

    /* One press, however long it is held, is reported once. */
    CHECK_EQ(keys(1, 500), 1);
    CHECK_EQ(k.held, 1);
    CHECK_EQ(keys(0, 50), 0);
    CHECK_EQ(k.held, 0);

    /* Bounce going down and coming up gives one press, not several. */
    int presses = 0;
    for (int i = 0; i < 6; i++) presses += keys((uint8_t)(i & 1), 2);
    presses += keys(1, 60);
    for (int i = 0; i < 6; i++) presses += keys((uint8_t)(i & 1), 2);
    presses += keys(0, 60);
    CHECK_EQ(presses, 1);

    /* A spike shorter than the settling time is noise. */
    CHECK_EQ(keys(4, 5), 0);
    CHECK_EQ(keys(0, 50), 0);

    /* Two quick presses are two. */
    CHECK_EQ(keys(2, 40) + keys(0, 40) + keys(2, 40) + keys(0, 40), 2);

    /* Keys are independent: one bouncing doesn't hold up another. */
    presses = 0;
    for (int i = 0; i < 20; i++) presses += keys((uint8_t)(8 | (i & 1)), 1);
    CHECK_EQ(presses, 1);
    CHECK_EQ(k.held, 8);
    CHECK_EQ(keys(0, 50), 0);

    /* Held at power-on: held, but never a press, until let go and pressed again. */
    dc_keys_init(&k, 9, now);
    CHECK_EQ(k.held, 9);
    CHECK_EQ(keys(9, 100), 0);
    CHECK_EQ(keys(0, 50), 0);
    CHECK_EQ(k.held, 0);
    CHECK_EQ(keys(9, 50), 2);

    /* ---- knob ---- */
    dc_detents_init(&d, 100, now);
    CHECK_EQ(turn(100, 10), 0);
    /* Four counts make a detent, either way. */
    CHECK_EQ(turn(101, 5), 0);
    CHECK_EQ(turn(102, 5), 0);
    CHECK_EQ(turn(103, 5), 0);
    CHECK_EQ(turn(104, 5), 1);
    CHECK_EQ(turn(100, 5), -1);
    /* Bounce, and a part turn that springs back, are nothing. */
    CHECK_EQ(turn(101, 1) + turn(100, 1) + turn(101, 1) + turn(100, 1), 0);
    CHECK_EQ(turn(103, 5) + turn(100, 5), 0);
    /* Several at once are all counted, and the rest carried over. */
    CHECK_EQ(turn(110, 5), 2);
    CHECK_EQ(turn(112, 5), 1);
    CHECK_EQ(turn(92, 5), -5);
    /* A missed count is forgotten once the knob rests, so clicks stay whole. */
    CHECK_EQ(turn(95, 5), 0);
    CHECK_EQ(turn(95, 250), 0);
    CHECK_EQ(turn(98, 5), 0);
    CHECK_EQ(turn(99, 5), 1);
    /* A bad setting is harmless. */
    CHECK_EQ(dc_detents_update(&d, 500, 0, now), 0);
    TEST_END();
}
