/*
 * The weighing: counts to milligrams, the power-on zero, tare, calibration,
 * the filter from 80 samples a second, settled, and when to notify.
 */

#include "check.h"
#include "weigh.h"

#include <errno.h>
#include <stdint.h>

// 80 samples a second: one every 12.5 ms. Sample k is at k * 25 / 2 ms.
static uint32_t sampleMs(uint32_t _k)
{
    return _k * 25u / 2u;
}

// Feeds _n samples of _counts, from sample number *_k on.
static void feed(struct weigh *_w, uint32_t *_k, int _n, int32_t _counts)
{
    for (int i = 0; i < _n; ++i, ++*_k)
    {
        weigh_sample(_w, _counts, sampleMs(*_k));
    }
}

static struct frame now(const struct weigh *_w)
{
    struct frame f;
    weigh_frame(_w, &f);
    return f;
}

// 400 counts a gram; the first 8 samples, at 1000 counts, are the zero.
static void testCountsBecomeMilligrams(void)
{
    struct weigh w;
    weigh_init(&w, 400000);
    uint32_t k = 0;
    feed(&w, &k, 8, 1000);
    feed(&w, &k, 16, 1000 + 400 * 150);
    const struct frame f = now(&w);
    NEAR(f.net_mg, 150000, 100);
    NEAR(f.gross_mg, 150000, 100);
    CHECK((f.flags & FRAME_UNCALIBRATED) == 0);
    CHECK((f.flags & FRAME_OVER) == 0);
    CHECK(f.t_ms == sampleMs(k - 1)); // when the newest sample was measured
}

static void testATareMovesTheNetAndNotTheGross(void)
{
    struct weigh w;
    weigh_init(&w, 400000);
    uint32_t k = 0;
    feed(&w, &k, 8, 0);
    feed(&w, &k, 16, 400 * 150);
    weigh_tare(&w);
    NEAR(now(&w).net_mg, 0, 100);
    feed(&w, &k, 16, 400 * 165);
    const struct frame f = now(&w);
    NEAR(f.net_mg, 15000, 100);
    NEAR(f.gross_mg, 165000, 100);
}

// The NAU7802's 24 bits at their ends, with a factor of one count a gram:
// far past what an int32 of milligrams holds. It clamps, and says so.
static void testNoOverflowAtTheChipsLimits(void)
{
    struct weigh w;
    weigh_init(&w, 1000);
    uint32_t k = 0;
    feed(&w, &k, 8, 0);
    feed(&w, &k, 16, 8388607);
    struct frame f = now(&w);
    CHECK(f.gross_mg == INT32_MAX);
    CHECK(f.net_mg == INT32_MAX);
    CHECK((f.flags & FRAME_OVER) != 0);
    feed(&w, &k, 16, -8388608);
    f = now(&w);
    CHECK(f.gross_mg == INT32_MIN);
    CHECK((f.flags & FRAME_OVER) != 0);
}

// More than 2 kg on it is over the range; 2 kg itself isn't.
static void testOverTwoKilosIsOverTheRange(void)
{
    struct weigh w;
    weigh_init(&w, 400000);
    uint32_t k = 0;
    feed(&w, &k, 8, 0);
    feed(&w, &k, 16, 400 * 2000);
    CHECK((now(&w).flags & FRAME_OVER) == 0);
    feed(&w, &k, 16, 400 * 2001);
    CHECK((now(&w).flags & FRAME_OVER) != 0);
}

// Uncalibrated, 123,456 counts above the zero are the 500 g weight.
static void testCalibrationFindsTheFactor(void)
{
    struct weigh w;
    weigh_init(&w, 0);
    uint32_t k = 0;
    feed(&w, &k, 8, 0);
    feed(&w, &k, 16, 123456);
    CHECK(weigh_calibrate(&w, 500000) == 0);
    NEAR(weigh_counts_per_kg(&w), 246912, 1);
    const struct frame f = now(&w);
    NEAR(f.net_mg, 500000, 100);
    CHECK((f.flags & FRAME_UNCALIBRATED) == 0);
}

// Against a tare: the weight on it after a tare with it empty.
static void testCalibrationCountsFromTheTare(void)
{
    struct weigh w;
    weigh_init(&w, 0);
    uint32_t k = 0;
    feed(&w, &k, 8, 0);
    feed(&w, &k, 16, 50000); // a plate, tared
    weigh_tare(&w);
    feed(&w, &k, 16, 50000 + 123456);
    CHECK(weigh_calibrate(&w, 500000) == 0);
    NEAR(weigh_counts_per_kg(&w), 246912, 1);
}

// A load cell wired the other way round counts down: the factor is
// negative, and the weight still comes out positive.
static void testAReversedLoadCellStillWeighs(void)
{
    struct weigh w;
    weigh_init(&w, 0);
    uint32_t k = 0;
    feed(&w, &k, 8, 0);
    feed(&w, &k, 16, -123456);
    CHECK(weigh_calibrate(&w, 500000) == 0);
    NEAR(weigh_counts_per_kg(&w), -246912, 1);
    NEAR(now(&w).net_mg, 500000, 100);
}

static void testABadCalibrationIsRefused(void)
{
    struct weigh w;
    weigh_init(&w, 400000);
    uint32_t k = 0;
    feed(&w, &k, 8, 0);
    feed(&w, &k, 16, 400 * 500);
    CHECK(weigh_calibrate(&w, 0) == -EINVAL);
    CHECK(weigh_counts_per_kg(&w) == 400000);
    CHECK(weigh_calibrate(&w, -500000) == -EINVAL);
    CHECK(weigh_counts_per_kg(&w) == 400000);
    feed(&w, &k, 16, 999); // nothing on it, near enough
    CHECK(weigh_calibrate(&w, 500000) == -EINVAL);
    CHECK(weigh_counts_per_kg(&w) == 400000);
    feed(&w, &k, 16, -999);
    CHECK(weigh_calibrate(&w, 500000) == -EINVAL);
    CHECK(weigh_counts_per_kg(&w) == 400000);
}

// No factor stored: still frames, one count a milligram, with a flag.
static void testUncalibratedSendsCountsWithAFlag(void)
{
    struct weigh w;
    weigh_init(&w, 0);
    uint32_t k = 0;
    feed(&w, &k, 8, 7000);
    feed(&w, &k, 16, 7500);
    const struct frame f = now(&w);
    CHECK(f.net_mg == 500);
    CHECK(f.gross_mg == 500);
    CHECK((f.flags & FRAME_UNCALIBRATED) != 0);
}

// A pour: 0 to 300 g over 10 s. At every 100 ms tick from 1 s on, the net
// is at least what the water weighed 200 ms before.
static void testTheFilterKeepsUpWithAPour(void)
{
    struct weigh w;
    weigh_init(&w, 400000);
    uint32_t k = 0;
    feed(&w, &k, 8, 0);
    const uint32_t start = k;
    int late = 0;
    for (uint32_t i = 0; i < 800; ++i, ++k)
    {
        const double grams = 300.0 * i / 800.0;
        weigh_sample(&w, (int32_t)(400.0 * grams), sampleMs(k));
        const uint32_t ms = sampleMs(k) - sampleMs(start);
        if (i % 8 == 7 && ms >= 1000)
        {
            const double before = 300.0 * (ms - 200) / 10000.0; // grams, 200 ms ago
            if (now(&w).net_mg < before * 1000.0 - 5)
            {
                ++late;
            }
        }
    }
    CHECK(late == 0);
}

// Settled: within 0.2 g of the newest for the last second. A 0.3 g change
// in the load clears it.
static void testSettledMeansSteadyForASecond(void)
{
    struct weigh w;
    weigh_init(&w, 400000);
    uint32_t k = 0;
    feed(&w, &k, 8, 0);
    feed(&w, &k, 40, 400 * 300); // 0.5 s of 300 g
    CHECK((now(&w).flags & FRAME_SETTLED) == 0);
    feed(&w, &k, 56, 400 * 300); // 1.2 s in all
    CHECK((now(&w).flags & FRAME_SETTLED) != 0);
    feed(&w, &k, 8, 400 * 300 + 120); // 300.3 g
    CHECK((now(&w).flags & FRAME_SETTLED) == 0);
}

// Notify on every 100 ms tick for two minutes of stillness, then on one
// tick in five; a 0.6 g change brings back every tick at once.
static void testItGoesIdleAndWakes(void)
{
    struct weigh w;
    weigh_init(&w, 400000);
    uint32_t k = 0;
    feed(&w, &k, 8, 0);
    int missed = 0;
    int dueIdle = 0;
    uint32_t tick = 0;
    for (; tick < 1300; ++tick) // 130 s
    {
        feed(&w, &k, 8, 400 * 300);
        const uint32_t ms = tick * 100;
        const bool due = weigh_due(&w, ms);
        if (ms < 120000 && !due)
        {
            ++missed;
        }
        if (ms >= 120000 && due)
        {
            ++dueIdle;
        }
    }
    CHECK(missed == 0);
    CHECK(dueIdle == 20);             // 10 s idle: one tick in five
    feed(&w, &k, 8, 400 * 300 + 240); // 300.6 g
    CHECK(weigh_due(&w, tick++ * 100));
    int quiet = 0;
    for (int i = 0; i < 20; ++i, ++tick)
    {
        feed(&w, &k, 8, 400 * 300 + 240);
        if (!weigh_due(&w, tick * 100))
        {
            ++quiet;
        }
    }
    CHECK(quiet == 0);
}

// A tare is news: it wakes an idle scale too.
static void testATareWakesItFromIdle(void)
{
    struct weigh w;
    weigh_init(&w, 400000);
    uint32_t k = 0;
    feed(&w, &k, 8, 0);
    uint32_t tick = 0;
    for (; tick < 1250; ++tick)
    {
        feed(&w, &k, 8, 400 * 300);
        (void)weigh_due(&w, tick * 100);
    }
    weigh_tare(&w);
    feed(&w, &k, 8, 400 * 300);
    CHECK(weigh_due(&w, tick * 100));
}

int main(void)
{
    testCountsBecomeMilligrams();
    testATareMovesTheNetAndNotTheGross();
    testNoOverflowAtTheChipsLimits();
    testOverTwoKilosIsOverTheRange();
    testCalibrationFindsTheFactor();
    testCalibrationCountsFromTheTare();
    testAReversedLoadCellStillWeighs();
    testABadCalibrationIsRefused();
    testUncalibratedSendsCountsWithAFlag();
    testTheFilterKeepsUpWithAPour();
    testSettledMeansSteadyForASecond();
    testItGoesIdleAndWakes();
    testATareWakesItFromIdle();
    return summary("weigh");
}
