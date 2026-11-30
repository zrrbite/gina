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

// A full battery never changes, so nothing is notified: after two minutes
// the read is all there is, and it is shown.
static void testAReadNothingContradictsIsShownInTheEnd()
{
    BatteryLevel b;
    b.read(100, 5.0);
    CHECK(b.percent(124.9) == -1);
    CHECK(b.percent(125.0) == 100);
}

// After a sleep the console reconnects and reads the level again. That read
// does not replace a measurement.
static void testAReadAfterReconnectingDoesNotReplaceAMeasurement()
{
    BatteryLevel b;
    b.read(100, 5.0);
    b.notified(81);
    b.read(100, 4000.0); // woke up, reconnected
    CHECK(b.percent(4001.0) == 81);
    CHECK(b.percent(5000.0) == 81);
    b.notified(80);
    CHECK(b.percent(5001.0) == 80);
}

int main()
{
    testNothingIsKnownAtFirst();
    testTheReadIsNotShownUntilSheHasHadTimeToMeasure();
    testAReadNothingContradictsIsShownInTheEnd();
    testAReadAfterReconnectingDoesNotReplaceAMeasurement();
    return ginatest::summary("battery");
}
