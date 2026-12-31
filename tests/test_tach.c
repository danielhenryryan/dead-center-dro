#include "dc/dc_tach.h"
#include "dc_test.h"

/* Spacing between magnets, in microseconds, at a given speed with 8 magnets. */
static uint32_t spacing(uint32_t rpm) { return 60000000u / (rpm * 8u); }

static dc_tach_t t;
static dc_tach_reading_t r;
static uint64_t now;

static void start(void)
{
    dc_tach_config_t c = dc_tach_default_config();
    now = 1000000;
    dc_tach_init(&t, &c, now);
}

static void pulses(int count, uint32_t dt)
{
    for (int i = 0; i < count; i++) {
        now += dt;
        dc_tach_pulse(&t, now);
    }
}

static void wait(uint64_t us)
{
    now += us;
    dc_tach_update(&t, now, DC_PRESENT_UNKNOWN, &r);
}

static void steady_speed(void)
{
    start();
    pulses(40, spacing(600));
    wait(100);
    CHECK_EQ(r.health, DC_TACH_LIVE);
    CHECK(r.valid);
    CHECK_NEAR(r.rpm_x10, 6000, 2);
    CHECK_EQ(r.missed_total, 0);
}

static void whole_range(void)
{
    static const uint32_t speeds[] = { 45, 100, 255, 750, 1000, 2000 };
    for (unsigned i = 0; i < sizeof speeds / sizeof speeds[0]; i++) {
        start();
        pulses(24, spacing(speeds[i]));
        wait(10);
        CHECK_EQ(r.health, DC_TACH_LIVE);
        CHECK_NEAR(r.rpm_x10, speeds[i] * 10, speeds[i] / 20 + 2); /* within 0.5 % */
    }
}

static void uneven_magnets_cancel_out(void)
{
    /* Magnets glued up to 6 % off their ideal positions. One turn still takes
     * exactly one turn's time, so the reading must not wobble. */
    static const int off[8] = { 6, -4, 3, -5, 2, -6, 4, 0 }; /* percent, sums to 0 */
    uint32_t base = spacing(500);
    start();
    for (int rev = 0; rev < 4; rev++) {
        for (int m = 0; m < 8; m++) {
            now += base + (uint32_t)((int)base * off[m] / 100);
            dc_tach_pulse(&t, now);
            if (rev >= 2) {
                dc_tach_update(&t, now, DC_PRESENT_UNKNOWN, &r);
                CHECK_NEAR(r.rpm_x10, 5000, 5);
            }
        }
    }
    CHECK_EQ(r.missed_total, 0);
    CHECK_EQ(r.glitch_total, 0);
}

static void stopped_is_confirmed(void)
{
    start();
    wait(3000000);
    CHECK_EQ(r.health, DC_TACH_STOPPED);
    CHECK(r.valid);
    CHECK_EQ(r.rpm_x10, 0);
    CHECK(r.stopped_for_us >= 3000000);
    /* A single pulse is motion: the stopped clock starts again. */
    pulses(1, 1000);
    wait(2000000);
    CHECK_EQ(r.health, DC_TACH_STOPPED);
    CHECK(r.stopped_for_us < 1000000);
}

static void coast_down_reads_as_stopping(void)
{
    start();
    pulses(20, spacing(800));
    uint32_t dt = spacing(800);
    uint32_t last = 100000;
    for (int i = 0; i < 40 && dt < 1400000; i++) {
        dt += dt / 8; /* each spacing 12 % longer than the one before */
        pulses(1, dt);
        dc_tach_update(&t, now, DC_PRESENT_UNKNOWN, &r);
        CHECK(r.health == DC_TACH_LIVE);
        CHECK(r.rpm_x10 <= last);
        last = r.rpm_x10;
    }
    wait(1600000);
    CHECK_EQ(r.health, DC_TACH_STOPPED);
    CHECK_EQ(r.missed_total, 0);
}

static void hard_brake_is_not_a_fault(void)
{
    /* A brake that lengthens every spacing by 40 %, then the spindle is still. */
    start();
    pulses(20, spacing(1000));
    uint32_t dt = spacing(1000);
    for (int i = 0; i < 6; i++) {
        dt = dt * 14 / 10;
        pulses(1, dt);
        dc_tach_update(&t, now, DC_PRESENT_UNKNOWN, &r);
        CHECK(r.health != DC_TACH_LOST);
    }
    for (int i = 0; i < 400; i++) {
        wait(5000);
        CHECK(r.health != DC_TACH_LOST);
    }
    CHECK_EQ(r.health, DC_TACH_STOPPED);
    CHECK_EQ(r.missed_total, 0);
}

static void one_missed_pulse_is_bridged(void)
{
    uint32_t dt = spacing(600);
    start();
    pulses(20, dt);
    pulses(1, dt * 2); /* one magnet not seen */
    dc_tach_update(&t, now, DC_PRESENT_UNKNOWN, &r);
    CHECK_NEAR(r.rpm_x10, 6000, 30); /* the reading does not dip */
    pulses(1, dt);
    dc_tach_update(&t, now, DC_PRESENT_UNKNOWN, &r);
    CHECK_EQ(r.missed_total, 1);
    CHECK_EQ(r.health, DC_TACH_LIVE); /* one miss is not yet a weak signal */
    pulses(10, dt);
    wait(10);
    CHECK_NEAR(r.rpm_x10, 6000, 5);
}

static void repeated_misses_raise_weak(void)
{
    uint32_t dt = spacing(600);
    start();
    pulses(20, dt);
    for (int i = 0; i < 3; i++) {
        pulses(1, dt * 2);
        pulses(12, dt);
    }
    wait(10);
    CHECK_EQ(r.missed_total, 3);
    CHECK_EQ(r.health, DC_TACH_WEAK);
    CHECK(r.valid);
    CHECK_NEAR(r.rpm_x10, 6000, 10);
    /* Eleven clean seconds later the warning has cleared by itself. */
    pulses((int)(11000000 / dt), dt);
    wait(10);
    CHECK_EQ(r.health, DC_TACH_LIVE);
}

static void sudden_silence_is_lost_not_stopped(void)
{
    start();
    pulses(40, spacing(800));
    wait(100000); /* a tenth of a second with nothing */
    CHECK_EQ(r.health, DC_TACH_LOST);
    CHECK(!r.valid);
    CHECK_NEAR(r.lost_rpm_x10, 8000, 5);
    wait(10000000); /* it never turns into "stopped" by itself */
    CHECK_EQ(r.health, DC_TACH_LOST);
    /* One returning pulse is not yet a reading; the second is. */
    pulses(1, 1000);
    dc_tach_update(&t, now, DC_PRESENT_UNKNOWN, &r);
    CHECK_EQ(r.health, DC_TACH_LOST);
    pulses(4, spacing(800));
    wait(10);
    CHECK_EQ(r.health, DC_TACH_LIVE);
    CHECK_NEAR(r.rpm_x10, 8000, 10);
}

static void lost_can_be_acknowledged(void)
{
    start();
    pulses(40, spacing(800));
    wait(100000);
    CHECK_EQ(r.health, DC_TACH_LOST);
    dc_tach_ack_lost(&t, now);
    wait(1000);
    CHECK_EQ(r.health, DC_TACH_STOPPED);
    CHECK(r.stopped_for_us < 100000);
}

static void slow_spindle_can_simply_stop(void)
{
    /* Below the lost threshold a sudden stop is believable. */
    start();
    pulses(30, spacing(120));
    for (int i = 0; i < 400; i++) {
        wait(5000);
        CHECK(r.health != DC_TACH_LOST);
    }
    CHECK_EQ(r.health, DC_TACH_STOPPED);
}

static void noise_is_rejected(void)
{
    uint32_t dt = spacing(600);
    start();
    pulses(20, dt);
    for (int i = 0; i < 10; i++) {
        now += 200; /* a spike right after a real pulse */
        dc_tach_pulse(&t, now);
        now += dt - 200;
        dc_tach_pulse(&t, now);
    }
    wait(10);
    CHECK_EQ(r.glitch_total, 10);
    CHECK_NEAR(r.rpm_x10, 6000, 5);
    CHECK_EQ(r.health, DC_TACH_LIVE);
}

static void smooth_start_is_not_noise(void)
{
    /* Constant acceleration from rest: spacings shrink quickly but smoothly. */
    start();
    uint64_t t0 = now;
    for (int k = 1; k <= 60; k++) {
        /* pulse k arrives at t = 50 ms x sqrt(k) */
        uint64_t lo = 0, hi = 50000ULL * 60ULL;
        while (lo < hi) {
            uint64_t mid = (lo + hi) / 2;
            if (mid * mid < 50000ULL * 50000ULL * (uint64_t)k) lo = mid + 1; else hi = mid;
        }
        now = t0 + lo;
        dc_tach_pulse(&t, now);
    }
    wait(10);
    CHECK_EQ(r.glitch_total, 0);
    CHECK_EQ(r.missed_total, 0);
    CHECK_EQ(r.health, DC_TACH_LIVE);
}

static void presence_line(void)
{
    start();
    pulses(40, spacing(800));
    now += 1000;
    dc_tach_update(&t, now, DC_PRESENT_NO, &r);
    CHECK_EQ(r.health, DC_TACH_UNPLUGGED);
    CHECK(!r.valid);
    now += 1000;
    dc_tach_update(&t, now, DC_PRESENT_YES, &r);
    CHECK_EQ(r.health, DC_TACH_STOPPED);
    CHECK(r.stopped_for_us < 10000); /* stillness is counted from when it was plugged back in */
}

static void not_set_up(void)
{
    dc_tach_config_t c = dc_tach_default_config();
    c.pulses_per_rev = 0;
    now = 5;
    dc_tach_init(&t, &c, now);
    pulses(20, 5000);
    wait(10);
    CHECK_EQ(r.health, DC_TACH_NOT_SET_UP);
    CHECK(!r.valid);
}

int main(void)
{
    steady_speed();
    whole_range();
    uneven_magnets_cancel_out();
    stopped_is_confirmed();
    coast_down_reads_as_stopping();
    hard_brake_is_not_a_fault();
    one_missed_pulse_is_bridged();
    repeated_misses_raise_weak();
    sudden_silence_is_lost_not_stopped();
    lost_can_be_acknowledged();
    slow_spindle_can_simply_stop();
    noise_is_rejected();
    smooth_start_is_not_noise();
    presence_line();
    not_set_up();
    TEST_END();
}
