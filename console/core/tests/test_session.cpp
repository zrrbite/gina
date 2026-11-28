/*
 * One brew: zero, dose, first water, clock.
 *
 * Readings are built at the real calibration (21728 counts/kg) on top of the
 * empty Gina's 26944 counts, so "15.4 g" here is what the scale would send.
 */

#include "check.hpp"
#include "gina/session.hpp"

#include <cmath>

using gina::Phase;
using gina::Session;
using gina::SessionConfig;

static uint32_t raw(double _grams)
{
    return static_cast<uint32_t>(std::lround(26944 + _grams * 21.728));
}

// Feeds _grams every 0.1 s from _from to _to inclusive.
static void hold(Session &_s, double _grams, double _from, double _to)
{
    for (double t = _from; t <= _to + 1e-9; t += 0.1)
    {
        _s.update(raw(_grams), t);
    }
}

// A tared session with 15.4 g of coffee locked by t = 3.2.
static Session dosed(const SessionConfig &_c = SessionConfig())
{
    Session s(_c);
    hold(s, 0.0, 0.0, 0.5);
    hold(s, 15.4, 1.0, 3.2);
    return s;
}

static void testTheFirstReadingIsTheZero()
{
    Session s;
    CHECK(s.phase() == Phase::WaitingForZero);
    CHECK(!s.hasReading());
    s.update(raw(0), 0.0);
    CHECK(s.hasReading());
    CHECK(s.phase() == Phase::WaitingForDose);
    NEAR(s.net(), 0.0, 1e-9);
}

static void testTheDoseLocksOnceSteadyForTwoSeconds()
{
    Session s;
    hold(s, 0.0, 0.0, 0.5);
    hold(s, 15.4, 1.0, 2.9);
    CHECK(s.phase() == Phase::WaitingForDose); // 1.9 s steady: not yet
    hold(s, 15.4, 3.0, 3.1);
    CHECK(s.phase() == Phase::Ready);
    CHECK(s.dose().has_value());
    NEAR(*s.dose(), 15.4, 0.05);
}

static void testAStillChangingDoseDoesNotLock()
{
    Session s;
    s.update(raw(0), 0.0);
    for (int i = 0; i <= 40; ++i)
    {
        s.update(raw(10.0 + 0.1 * i), 1.0 + 0.1 * i); // still being added
    }
    CHECK(s.phase() == Phase::WaitingForDose);
}

static void testTooLittleToBeCoffeeDoesNotLock()
{
    Session s;
    s.update(raw(0), 0.0);
    hold(s, 1.0, 0.1, 5.0); // steady, but 1 g is not a dose
    CHECK(s.phase() == Phase::WaitingForDose);
}

static void testTheDoseRangeIsChecked()
{
    CHECK(dosed().doseInRange());
    Session s;
    hold(s, 0.0, 0.0, 0.5);
    hold(s, 17.2, 1.0, 3.2);
    s.lockDose(); // outside the range it only locks by hand
    CHECK(s.phase() == Phase::Ready);
    CHECK(!s.doseInRange());
}

static void testSomethingOutsideTheRangeDoesNotLockByItself()
{
    // The console tares at the first reading; whatever goes on next -- the
    // filter, the top, a test weight -- must not become the dose, or the next
    // thing added counts as water and starts the clock.
    Session s;
    hold(s, 0.0, 0.0, 0.5);
    hold(s, 42.0, 1.0, 5.0);
    CHECK(s.phase() == Phase::WaitingForDose);
    s.update(raw(60.0), 5.1);
    CHECK(s.phase() == Phase::WaitingForDose);
    NEAR(s.elapsed(10.0), 0.0, 1e-9);
}

static void testAFirstScoopDoesNotLockTheDose()
{
    // Coffee added in two scoops, with a pause: only the full dose locks, and
    // the second scoop doesn't start the clock.
    Session s;
    hold(s, 0.0, 0.0, 0.5);
    hold(s, 8.0, 1.0, 4.0);
    CHECK(s.phase() == Phase::WaitingForDose);
    hold(s, 15.4, 4.1, 6.2);
    CHECK(s.phase() == Phase::Ready);
    NEAR(*s.dose(), 15.4, 0.05);
    NEAR(s.elapsed(7.0), 0.0, 1e-9);
}

static void testLockingNothingIsRefused()
{
    // Enter with an empty scale must not lock a 0 g dose: after that, any
    // weight at all would start the clock.
    Session s;
    s.update(raw(0), 0.0);
    CHECK(!s.lockDose());
    CHECK(s.phase() == Phase::WaitingForDose);
    s.update(raw(5.0), 0.1);
    CHECK(s.phase() == Phase::WaitingForDose);
}

static void testWaterCountsFromTheDose()
{
    Session s = dosed();
    s.update(raw(15.4 + 1.0), 3.3);
    NEAR(s.water(), 1.0, 0.05);
    NEAR(s.net(), 16.4, 0.05);
}

static void testFirstWaterStartsTheClock()
{
    Session s = dosed();
    s.update(raw(15.4 + 1.0), 3.3);
    CHECK(s.phase() == Phase::Ready); // 1 g is under the 2 g threshold
    NEAR(s.elapsed(3.3), 0.0, 1e-9);
    s.update(raw(15.4 + 3.0), 4.0);
    CHECK(s.phase() == Phase::Brewing);
    NEAR(s.elapsed(10.0), 6.0, 1e-9);
}

static void testWithAutoStartOffWaterWaitsForStart()
{
    SessionConfig c;
    c.autoStart = false;
    Session s = dosed(c);
    s.update(raw(15.4 + 30.0), 4.0);
    CHECK(s.phase() == Phase::Ready);
    s.start(5.0);
    CHECK(s.phase() == Phase::Brewing);
    NEAR(s.elapsed(7.5), 2.5, 1e-9);
}

static void testStopFreezesTheClock()
{
    Session s = dosed();
    s.update(raw(15.4 + 3.0), 4.0);
    s.stop(64.0);
    CHECK(s.phase() == Phase::Done);
    NEAR(s.elapsed(100.0), 60.0, 1e-9);
}

static void testARunningBrewIsAbandonedWithItsTime()
{
    Session s = dosed();
    s.update(raw(15.4 + 100.0), 30.0);
    s.abandon(630.0);
    CHECK(s.phase() == Phase::Done);
    CHECK(s.abandoned());
    NEAR(s.elapsed(700.0), 600.0, 1e-9);
}

static void testALockedDoseWithNoWaterIsAbandonedToo()
{
    // Otherwise the next person's cup would count as water and start a clock.
    Session s = dosed();
    s.abandon(700.0);
    CHECK(s.phase() == Phase::Done && s.abandoned());
    s.update(raw(15.4 + 250.0), 701.0);
    CHECK(s.phase() == Phase::Done);
    NEAR(s.elapsed(800.0), 0.0, 1e-9);
}

static void testNothingToAbandonWhileDosing()
{
    Session s;
    hold(s, 0.0, 0.0, 0.5);
    s.abandon(700.0);
    CHECK(s.phase() == Phase::WaitingForDose && !s.abandoned());
}

static void testTareClearsAbandoned()
{
    Session s = dosed();
    s.abandon(700.0);
    s.tare();
    CHECK(!s.abandoned() && s.phase() == Phase::WaitingForDose);
}

static void testLockDoseLocksAtOnce()
{
    Session s;
    s.update(raw(0), 0.0);
    s.update(raw(9.0), 0.1);
    CHECK(s.lockDose());
    CHECK(s.phase() == Phase::Ready);
    NEAR(*s.dose(), 9.0, 0.05);
}

static void testTareStartsOverAtTheLatestReading()
{
    Session s = dosed();
    s.update(raw(15.4 + 100.0), 30.0);
    CHECK(s.phase() == Phase::Brewing);
    s.tare();
    CHECK(s.phase() == Phase::WaitingForDose);
    CHECK(!s.dose().has_value());
    NEAR(s.net(), 0.0, 1e-9);
    NEAR(s.elapsed(40.0), 0.0, 1e-9);
}

static void testALateCalibrationKeepsTheZero()
{
    // The factor is read from the Gina just after connecting, often after the
    // first readings. Halving it must double the grams, not move the zero.
    Session s;
    s.update(raw(0), 0.0);
    s.update(raw(10.0), 0.1);
    NEAR(s.net(), 10.0, 0.05);
    s.setCountsPerKg(21728 / 2);
    NEAR(s.net(), 20.0, 0.1);
}

static void testNetCountsAreTheRawDifferenceSinceTare()
{
    Session s;
    s.update(26944, 0.0);
    s.update(31474, 0.1);
    NEAR(s.netCounts(), 4530.0, 1e-9);
}

static void testWithoutADoseWaterIsTheNetWeight()
{
    Session s;
    s.update(raw(0), 0.0);
    s.update(raw(42.0), 0.1);
    NEAR(s.water(), 42.0, 0.05);
}

int main()
{
    testTheFirstReadingIsTheZero();
    testTheDoseLocksOnceSteadyForTwoSeconds();
    testAStillChangingDoseDoesNotLock();
    testTooLittleToBeCoffeeDoesNotLock();
    testTheDoseRangeIsChecked();
    testSomethingOutsideTheRangeDoesNotLockByItself();
    testAFirstScoopDoesNotLockTheDose();
    testLockingNothingIsRefused();
    testWaterCountsFromTheDose();
    testFirstWaterStartsTheClock();
    testWithAutoStartOffWaterWaitsForStart();
    testStopFreezesTheClock();
    testARunningBrewIsAbandonedWithItsTime();
    testALockedDoseWithNoWaterIsAbandonedToo();
    testNothingToAbandonWhileDosing();
    testTareClearsAbandoned();
    testLockDoseLocksAtOnce();
    testTareStartsOverAtTheLatestReading();
    testALateCalibrationKeepsTheZero();
    testWithoutADoseWaterIsTheNetWeight();
    testNetCountsAreTheRawDifferenceSinceTare();
    return ginatest::summary("session");
}
