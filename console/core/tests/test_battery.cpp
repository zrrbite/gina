/*
 * Which battery figure to believe.
 */

#include "check.hpp"
#include "gina/battery.hpp"

using gina::BatteryLevel;

static void testNothingIsKnownAtFirst()
{
    BatteryLevel b;
    CHECK(b.percent() == -1);
}

static void testTheFirstReadIsAllThereIsToShow()
{
    BatteryLevel b;
    b.read(100);
    CHECK(b.percent() == 100);
}

static void testANotificationIsTheMeasurement()
{
    BatteryLevel b;
    b.read(100);
    b.notified(97);
    CHECK(b.percent() == 97);
}

// After a sleep the console reconnects and reads the level again. The Gina
// answers 100 until she has measured (2026-11-29: 100 % on the screen after
// a wake-up, at about 80 %), so a read does not replace a measurement.
static void testAReadAfterReconnectingDoesNotReplaceAMeasurement()
{
    BatteryLevel b;
    b.read(100);
    b.notified(81);
    b.read(100); // woke up, reconnected
    CHECK(b.percent() == 81);
    b.notified(80);
    CHECK(b.percent() == 80);
}

int main()
{
    testNothingIsKnownAtFirst();
    testTheFirstReadIsAllThereIsToShow();
    testANotificationIsTheMeasurement();
    testAReadAfterReconnectingDoesNotReplaceAMeasurement();
    return ginatest::summary("battery");
}
