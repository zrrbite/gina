/*
 * Which battery figure to believe.
 */

#include "check.hpp"
#include "gina/battery.hpp"

using gina::BatteryLevel;

static void testNothingIsKnownAtFirst()
{
    BatteryLevel b;
    CHECK(b.percent(0.0) == -1);
}

// Live, 2026-11-30: the read on connecting said 100 at 5.6 s and the Gina
// notified 74 at 64.5 s. So the read is not shown while a notification may
// still be on its way.
static void testTheReadIsNotShownUntilSheHasHadTimeToMeasure()
{
    BatteryLevel b;
    b.read(100, 5.6);
    CHECK(b.percent(6.0) == -1);
    CHECK(b.percent(60.0) == -1);
    b.notified(74);
    CHECK(b.percent(64.5) == 74);
}

// A full battery never changes, so nothing is notified: after three minutes
// the read is all there is, and it is shown.
static void testAReadNothingContradictsIsShownInTheEnd()
{
    BatteryLevel b;
    b.read(100, 5.0);
    CHECK(b.percent(184.9) == -1);
    CHECK(b.percent(185.0) == 100);
    CHECK(!b.isOld(185.0));
}

// 2026-12-10 and 11: 27 % was notified, she was let go of, and 11 hours later
// she answered 100 on connecting and notified 0 a minute after that.
static void testALevelFromAnEarlierConnectionIsOld()
{
    BatteryLevel b;
    b.read(100, 0.0);
    b.notified(27);
    CHECK(!b.isOld(60.0) && b.age(60.0) == 0.0);
    b.lost(100.0);
    CHECK(b.percent(200.0) == 27);
    CHECK(b.isOld(200.0) && b.age(200.0) == 100.0);
    const double morning = 100.0 + 11 * 3600.0;
    b.read(100, morning);
    CHECK(b.percent(morning + 59.0) == 27);
    CHECK(b.isOld(morning + 59.0) && b.age(morning + 59.0) == 11 * 3600.0 + 59.0);
    b.notified(0);
    CHECK(b.percent(morning + 60.0) == 0 && !b.isOld(morning + 60.0));
}

// The end of a connection isn't always seen; the next read tells of it.
static void testAReadAloneMakesTheLevelOld()
{
    BatteryLevel b;
    b.notified(81);
    b.read(100, 4000.0);
    CHECK(b.percent(4001.0) == 81 && b.isOld(4001.0));
    b.notified(80);
    CHECK(b.percent(4060.0) == 80 && !b.isOld(4060.0));
}

// Charged full in between: she has nothing to notify, and the read stands.
static void testChargedFullReplacesTheOldLevel()
{
    BatteryLevel b;
    b.notified(12);
    b.lost(10.0);
    b.read(100, 5000.0);
    CHECK(b.percent(5179.0) == 12 && b.isOld(5179.0));
    CHECK(b.percent(5180.0) == 100 && !b.isOld(5180.0));
    b.lost(6000.0);
    CHECK(b.percent(6001.0) == 100 && b.isOld(6001.0) && b.age(6001.0) == 1.0);
}

// Let go of before she had said: her 100 is not a level, however long ago.
static void testAReadCutShortNeverCounts()
{
    BatteryLevel b;
    b.read(100, 0.0);
    b.lost(30.0);
    CHECK(b.percent(1000.0) == -1 && !b.isOld(1000.0));
    b.notified(43);
    b.lost(1100.0);
    b.read(100, 2000.0);
    b.lost(2030.0);
    CHECK(b.percent(9000.0) == 43 && b.age(2100.0) == 1000.0);
}

// The bar in the title: so many cells of it lit, in proportion.
static void testTheBarLightsInProportion()
{
    CHECK(gina::batteryCells(100, 5) == 5);
    CHECK(gina::batteryCells(72, 5) == 4);
    CHECK(gina::batteryCells(50, 5) == 3);
    CHECK(gina::batteryCells(0, 5) == 0);
    CHECK(gina::batteryCells(72, 80) == 58);
}

// A bar that looks empty says "dead" and one that looks full says "charged":
// neither is shown until it is so.
static void testTheBarIsNeitherEmptyNorFullBeforeTheBatteryIs()
{
    CHECK(gina::batteryCells(1, 5) == 1);
    CHECK(gina::batteryCells(9, 5) == 1);
    CHECK(gina::batteryCells(99, 5) == 4);
    CHECK(gina::batteryCells(-1, 5) == 0);
    CHECK(gina::batteryCells(140, 5) == 5);
    CHECK(gina::batteryCells(50, 0) == 0);
}

static void testTheColourSaysHowMuchIsLeft()
{
    using gina::BatteryState;
    CHECK(gina::batteryState(100) == BatteryState::Good);
    CHECK(gina::batteryState(50) == BatteryState::Good);
    CHECK(gina::batteryState(49) == BatteryState::Medium);
    CHECK(gina::batteryState(20) == BatteryState::Medium);
    CHECK(gina::batteryState(19) == BatteryState::Low);
    CHECK(gina::batteryState(0) == BatteryState::Low);
    // The Gina's own red starts earlier.
    CHECK(gina::batteryState(30, gina::SCALE_LOW_UNDER) == BatteryState::Medium);
    CHECK(gina::batteryState(29, gina::SCALE_LOW_UNDER) == BatteryState::Low);
}

int main()
{
    testTheBarLightsInProportion();
    testTheBarIsNeitherEmptyNorFullBeforeTheBatteryIs();
    testTheColourSaysHowMuchIsLeft();
    testNothingIsKnownAtFirst();
    testTheReadIsNotShownUntilSheHasHadTimeToMeasure();
    testAReadNothingContradictsIsShownInTheEnd();
    testALevelFromAnEarlierConnectionIsOld();
    testAReadAloneMakesTheLevelOld();
    testChargedFullReplacesTheOldLevel();
    testAReadCutShortNeverCounts();
    return ginatest::summary("battery");
}
