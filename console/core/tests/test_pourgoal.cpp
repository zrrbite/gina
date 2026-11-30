/*
 * The pour goal: all the water in by 1:45, give or take 5 s.
 */

#include "check.hpp"
#include "gina/pourgoal.hpp"

using gina::onTime;
using gina::PourTimer;

static void testTheMomentTheWaterIsAllIn()
{
    PourTimer t;
    CHECK(!t.update(30.0, 250.0, 2.0, 20.0));   // the bloom
    CHECK(!t.update(247.9, 250.0, 2.0, 100.0)); // a hair short of the tolerance
    CHECK(!t.update(248.0, 250.0, 2.0, 103.0)); // there, but it has to stay
    CHECK(!t.pouredAt().has_value());
    CHECK(!t.update(248.5, 250.0, 2.0, 104.0));
    CHECK(t.update(249.0, 250.0, 2.0, 104.5)); // still there 1.5 s on: in
    CHECK(t.pouredAt().has_value());
    NEAR(*t.pouredAt(), 103.0, 1e-9); // dated from when it got there
}

static void testItFiresOnce()
{
    PourTimer t;
    t.update(250.0, 250.0, 2.0, 103.0);
    CHECK(t.update(250.0, 250.0, 2.0, 105.0));
    CHECK(!t.update(251.0, 250.0, 2.0, 106.0));
    NEAR(*t.pouredAt(), 103.0, 1e-9); // the first moment, not the latest
}

static void testANewBrewStartsOver()
{
    PourTimer t;
    t.update(250.0, 250.0, 2.0, 103.0);
    t.update(250.0, 250.0, 2.0, 105.0);
    t.reset();
    CHECK(!t.pouredAt().has_value());
    CHECK(!t.update(250.0, 250.0, 2.0, 90.0));
    CHECK(t.update(250.0, 250.0, 2.0, 91.5));
    NEAR(*t.pouredAt(), 90.0, 1e-9);
}

// The brew of 2026-11-30: seven seconds in, with 55 g of water, the scale
// read 226, 2871, 1933 and 995 g over 0.7 s and was back at 57 g. That is not
// the water being in, and it must not spend the fireworks.
static void testASpikeIsNotTheWaterBeingIn()
{
    PourTimer t;
    CHECK(!t.update(54.7, 255.0, 2.0, 6.3));
    CHECK(!t.update(2855.7, 255.0, 2.0, 7.2));
    CHECK(!t.update(1917.5, 255.0, 2.0, 7.5));
    CHECK(!t.update(979.4, 255.0, 2.0, 7.6));
    CHECK(!t.update(41.3, 255.0, 2.0, 7.7)); // back down: forgotten
    CHECK(!t.update(41.3, 255.0, 2.0, 9.5));
    CHECK(!t.pouredAt().has_value());
    // The real thing, later, still counts.
    CHECK(!t.update(253.5, 255.0, 2.0, 104.0));
    CHECK(t.update(254.0, 255.0, 2.0, 105.6));
    NEAR(*t.pouredAt(), 104.0, 1e-9);
}

static void testOnTimeIsTheGoalGiveOrTakeTheMargin()
{
    CHECK(onTime(105.0, 105.0, 5.0));
    CHECK(onTime(100.0, 105.0, 5.0)); // the edges count
    CHECK(onTime(110.0, 105.0, 5.0));
    CHECK(!onTime(99.9, 105.0, 5.0)); // too fast is a miss too
    CHECK(!onTime(110.1, 105.0, 5.0));
    CHECK(!onTime(105.0, 0.0, 5.0)); // no goal, no fireworks
}

// The goals are set for the smallest size; a bigger brew gets as much more
// time as it has more water.
static void testABiggerBrewGetsMoreTime()
{
    NEAR(gina::goalForSize(105.0, 1.0), 105.0, 1e-9); // 1:45 for 250 g
    NEAR(gina::goalForSize(105.0, 1.5), 157.5, 1e-9); // 2:38 for 375 g
    NEAR(gina::goalForSize(105.0, 2.0), 210.0, 1e-9); // 3:30 for 500 g
    NEAR(gina::goalForSize(0.0, 2.0), 0.0, 1e-9);     // off stays off
}

int main()
{
    testABiggerBrewGetsMoreTime();
    testASpikeIsNotTheWaterBeingIn();
    testTheMomentTheWaterIsAllIn();
    testItFiresOnce();
    testANewBrewStartsOver();
    testOnTimeIsTheGoalGiveOrTakeTheMargin();
    return ginatest::summary("pourgoal");
}
