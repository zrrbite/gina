/*
 * One brew: zero, dose, first water, clock.
 *
 * Readings are built at the real calibration (21728 counts/kg) on top of the
 * empty Gina's 26944 counts, so "15.4 g" here is what the scale would send.
 */

#include "check.hpp"
#include "gina/session.hpp"

#include <algorithm>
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

// Space: the coffee's in, brew.

static void testSpaceWithTheCoffeeAlreadyInZeroesAndWaitsForTheWater()
{
    // The first reading came with the coffee on: zeroed with it, the dose
    // can't be seen, so it would never lock.
    Session s;
    hold(s, 15.4, 0.0, 0.5);
    hold(s, 15.9, 0.6, 1.0); // a little drift since the zero: still not coffee
    CHECK(s.phase() == Phase::WaitingForDose);
    CHECK(s.brew() == gina::BrewStart::DoseUnknown);
    CHECK(s.phase() == Phase::Ready);
    CHECK(!s.dose().has_value());
    NEAR(s.net(), 0.0, 0.05); // zeroed now, drift and all
    hold(s, 15.9 + 3.0, 1.1, 1.2);
    CHECK(s.phase() == Phase::Brewing); // the first water starts the clock
    NEAR(s.water(), 3.0, 0.05);
}

static void testSpaceLocksTheCoffeeOnTheScaleAsItStands()
{
    // 17 g is outside 15-16 g, so it never locks by itself.
    Session s;
    hold(s, 0.0, 0.0, 0.5);
    hold(s, 17.0, 1.0, 4.0);
    CHECK(s.phase() == Phase::WaitingForDose);
    CHECK(s.brew() == gina::BrewStart::DoseLocked);
    CHECK(s.phase() == Phase::Ready);
    CHECK(s.dose() && std::fabs(*s.dose() - 17.0) < 0.05);
}

static void testSpaceAfterABrewStartsTheNextFromWhatIsOnTheScale()
{
    Session s = dosed();
    hold(s, 15.4 + 250.0, 4.0, 5.0);
    s.stop(60.0);
    CHECK(s.phase() == Phase::Done);
    hold(s, 300.0, 61.0, 62.0); // the next colleague's coffee, on top of whatever is there
    CHECK(s.brew() == gina::BrewStart::DoseUnknown);
    CHECK(s.phase() == Phase::Ready);
    CHECK(!s.dose().has_value());
    NEAR(s.net(), 0.0, 0.05);
    NEAR(s.elapsed(70.0), 0.0, 1e-9); // the last brew's clock is gone
}

static void testSpaceLeavesALockedDoseAndARunningClockAlone()
{
    Session s = dosed();
    CHECK(s.brew() == gina::BrewStart::NotNow);
    CHECK(s.phase() == Phase::Ready && s.dose() && std::fabs(*s.dose() - 15.4) < 0.05);
    hold(s, 15.4 + 50.0, 4.0, 5.0);
    CHECK(s.phase() == Phase::Brewing);
    CHECK(s.brew() == gina::BrewStart::NotNow);
    CHECK(s.phase() == Phase::Brewing);
    NEAR(s.water(), 50.0, 0.05);
}

static void testSpaceBeforeAnyReadingDoesNothing()
{
    Session s;
    CHECK(s.brew() == gina::BrewStart::NotNow);
    CHECK(s.phase() == Phase::WaitingForZero);
}

// Space forgotten: a pour starts the brew by itself.

// Water at 6 g/s from _from, on top of _onTop grams, every 0.1 s to _to.
static void pour(Session &_s, double _onTop, double _from, double _to)
{
    for (double t = _from + 0.1; t <= _to + 1e-9; t += 0.1)
    {
        _s.update(raw(_onTop + 6.0 * (t - _from)), t);
    }
}

static void testAForgottenSpaceWithTheCoffeeZeroedInStartsAtThePour()
{
    Session s;
    hold(s, 15.4, 0.0, 3.0); // zeroed with the coffee on
    pour(s, 15.4, 3.0, 6.3);
    CHECK(s.phase() == Phase::WaitingForDose); // 19.8 g: not sure yet
    s.update(raw(15.4 + 6.0 * 3.4), 6.4);      // 20.4 g: a pour
    CHECK(s.phase() == Phase::Brewing);
    CHECK(s.startedByPour());
    CHECK(!s.dose().has_value());
    NEAR(s.elapsed(6.4), 3.0, 1e-6); // from the first water over 2 g, at 3.4 s
    NEAR(s.water(), 20.4, 0.05);
}

static void testAForgottenSpaceKeepsACoffeeThatSatStill()
{
    // 17 g, outside 15-16 g: it never locked by itself.
    Session s;
    hold(s, 0.0, 0.0, 0.5);
    hold(s, 17.0, 0.6, 4.0);
    pour(s, 17.0, 4.0, 10.0);
    CHECK(s.phase() == Phase::Brewing);
    CHECK(s.startedByPour());
    CHECK(s.dose() && std::fabs(*s.dose() - 17.0) < 0.05);
    NEAR(s.water(), 36.0, 0.05);
}

static void testAfterABrewAPourStartsTheNext()
{
    Session s = dosed();
    hold(s, 15.4 + 250.0, 3.3, 5.0);
    s.stop(5.0);
    hold(s, 265.4 + 15.4, 5.1, 8.0); // the next coffee, on top
    pour(s, 280.8, 8.0, 14.0);
    CHECK(s.phase() == Phase::Brewing);
    CHECK(s.startedByPour());
    CHECK(!s.dose().has_value());
    NEAR(s.water(), 36.0, 0.05);      // from the coffee, not from the last brew
    NEAR(s.elapsed(14.0), 5.6, 1e-6); // from 8.4 s
    CHECK(!s.abandoned());
}

static void testWithAutoStartOffAPourStartsNothing()
{
    SessionConfig c;
    c.autoStart = false;
    Session s(c);
    hold(s, 15.4, 0.0, 3.0);
    pour(s, 15.4, 3.0, 10.0);
    CHECK(s.phase() == Phase::WaitingForDose);
}

static void testTheUsualAutoStartIsNotAPourStart()
{
    Session s = dosed();
    hold(s, 15.4 + 3.0, 3.3, 3.4);
    CHECK(s.phase() == Phase::Brewing);
    CHECK(!s.startedByPour());
}

// A hand on the scale, from the Pi's trace of 2026-12-19: on the timer list
// the weight crept up as a slow pour does, 0 to 20 g in four seconds, and
// was gone a second later. The clock ran on over an empty scale.
static double leaningHand(double _t)
{
    static const double AT[][2] = {{0.0, 0.0},  {0.5, 0.6},  {0.6, 3.1},  {0.8, 1.1},
                                   {1.3, 5.8},  {2.8, 8.2},  {3.1, 13.0}, {4.7, 15.5},
                                   {5.2, 20.6}, {6.5, 12.8}, {6.6, -0.2}, {1e9, -0.2}};
    std::size_t i = 0;
    while (AT[i + 1][0] <= _t)
    {
        ++i;
    }
    const double f = (_t - AT[i][0]) / (AT[i + 1][0] - AT[i][0]);
    return AT[i][1] + f * (AT[i + 1][1] - AT[i][1]);
}

static void feedHand(Session &_s, double _baseG, double _from, double _seconds)
{
    for (double t = 0.0; t <= _seconds + 1e-9; t += 0.1)
    {
        _s.update(raw(_baseG + leaningHand(t)), _from + t);
    }
}

static void testAHandOnTheScaleIsCalledOff()
{
    Session s;
    s.update(raw(0.0), 0.0);
    feedHand(s, 0.0, 0.1, 5.6);
    CHECK(s.phase() == Phase::Brewing); // so far it is just like a pour
    CHECK(s.startedByItself());
    Session back = s;
    for (double t = 5.8; t < 9.5; t += 0.1)
    {
        back.update(raw(leaningHand(t)), t);
    }
    CHECK(back.phase() == Phase::WaitingForDose);
    CHECK(back.calledOff());
    CHECK(!back.startedByItself());
    CHECK(!back.startedByPour());
    CHECK(!back.dose());
    NEAR(back.elapsed(20.0), 0.0, 1e-9);
    NEAR(back.net(), -0.2, 0.05); // the zero is the one before
}

static void testAHandOverALockedDoseKeepsTheDose()
{
    Session s;
    s.update(raw(0.0), 0.0);
    for (double t = 0.1; t < 3.0; t += 0.1)
    {
        s.update(raw(15.4), t);
    }
    CHECK(s.phase() == Phase::Ready);
    // Pressed hard, past any spoonful, and let go.
    for (double t = 3.0; t < 5.0; t += 0.1)
    {
        s.update(raw(75.0), t);
    }
    CHECK(s.phase() == Phase::Brewing);
    for (double t = 5.0; t < 7.5; t += 0.1)
    {
        s.update(raw(15.4), t);
    }
    CHECK(s.phase() == Phase::Ready);
    CHECK(s.calledOff());
    NEAR(s.dose().value_or(0.0), 15.4, 0.05);
}

// The hand rested still at 20 g before it pressed: that was taken for the
// coffee (the Pi's brews.csv, 2026-12-23: 20.6 g, then -20.4 g of water).
static void testAnEmptyScaleIsNoBrew()
{
    Session s;
    s.update(raw(0.0), 0.0);
    double t = 0.1;
    for (; t < 3.0; t += 0.1)
    {
        s.update(raw(20.6), t);
    }
    for (double g = 20.6; g < 45.0; g += 0.8, t += 0.1)
    {
        s.update(raw(g), t);
    }
    CHECK(s.phase() == Phase::Brewing);
    NEAR(s.dose().value_or(0.0), 20.6, 0.1);
    for (int i = 0; i < 25; ++i, t += 0.1)
    {
        s.update(raw(0.1), t);
    }
    CHECK(s.phase() == Phase::WaitingForDose);
    CHECK(!s.dose());
}

static void testAFinishedBrewIsStillFinishedAfterAHand()
{
    Session s;
    s.update(raw(0.0), 0.0);
    s.start(1.0);
    s.update(raw(250.0), 100.0);
    s.stop(181.0);
    feedHand(s, 250.0, 200.0, 5.6);
    CHECK(s.phase() == Phase::Brewing);
    for (double t = 5.7; t < 9.5; t += 0.1)
    {
        s.update(raw(250.0 + leaningHand(t)), 200.0 + t);
    }
    CHECK(s.phase() == Phase::Done);
    NEAR(s.elapsed(300.0), 180.0, 1e-6); // its own time
    NEAR(s.water(), 249.8, 0.1);         // and its own zero
}

// What must not be called off: a real pour that pauses, the carafe lifted for
// a swirl, a clock started by hand, and a brew old enough to be one.
static void testARealBrewIsNotCalledOff()
{
    auto poured = []
    {
        Session s;
        s.update(raw(0.0), 0.0);
        for (double t = 0.1; t < 8.0; t += 0.1)
        {
            s.update(raw(6.0 * t), t);
        }
        return s;
    };
    auto hold = [](Session &_s, double _g, double _from)
    {
        for (double t = _from; t < _from + 5.0; t += 0.1)
        {
            _s.update(raw(_g), t);
        }
    };
    Session bloom = poured();
    CHECK(bloom.phase() == Phase::Brewing);
    hold(bloom, 47.0, 8.0);
    CHECK(bloom.phase() == Phase::Brewing);
    hold(bloom, -350.0, 13.0); // lifted
    CHECK(bloom.phase() == Phase::Brewing);
    Session old = poured();
    hold(old, 0.0, 90.0);
    CHECK(old.phase() == Phase::Brewing);
    Session byHand;
    byHand.update(raw(0.0), 0.0);
    byHand.start(1.0);
    hold(byHand, 0.0, 1.1);
    CHECK(byHand.phase() == Phase::Brewing);
    CHECK(!byHand.startedByItself());
}

// After the lock, until the water: more coffee is coffee. A spoonful more
// used to start the clock as water, which is why auto-start went off on the
// Pi. The clock still starts on the first 2 g, but weight that settles short
// of a pour (20 g) was coffee: the clock goes back to waiting, and the dose is
// what settled.
static void testCoffeeAddedAfterTheLockIsCoffee()
{
    Session s = dosed();
    hold(s, 15.4 + 3.0, 3.3, 6.0); // a spoonful more, then still
    CHECK(s.phase() == Phase::Ready);
    CHECK(s.dose() && std::fabs(*s.dose() - 18.4) < 0.05);
    NEAR(s.water(), 0.0, 0.05);
    NEAR(s.elapsed(6.0), 0.0, 1e-9);
    // Then the water starts the clock from its first 2 g, as ever.
    pour(s, 18.4, 6.0, 12.0);
    CHECK(s.phase() == Phase::Brewing);
    NEAR(s.elapsed(12.0), 5.6, 1e-6); // from 6.4 s
    NEAR(s.water(), 36.0, 0.05);
}

// Under the 2 g that starts the clock, the dose simply follows the coffee
// once it's still.
static void testALittleMoreCoffeeFollowsTheDose()
{
    Session s = dosed();
    hold(s, 15.4 + 1.0, 3.3, 6.0);
    CHECK(s.phase() == Phase::Ready);
    CHECK(s.dose() && std::fabs(*s.dose() - 16.4) < 0.05);
    NEAR(s.water(), 0.0, 0.05);
}

// A hand on the dripper, gone again: no brew.
static void testAKnockIsNotABrew()
{
    Session s = dosed();
    hold(s, 15.4 + 5.0, 3.3, 3.5);
    hold(s, 15.4, 3.6, 7.0);
    CHECK(s.phase() == Phase::Ready);
    CHECK(s.dose() && std::fabs(*s.dose() - 15.4) < 0.05);
    NEAR(s.elapsed(7.0), 0.0, 1e-9);
}

// Zeroed with the coffee in, there is no dose to follow: more coffee zeroes
// the scale again.
static void testMoreCoffeeWithTheCoffeeZeroedInZeroesAgain()
{
    Session s;
    hold(s, 15.4, 0.0, 0.5);
    CHECK(s.brew() == gina::BrewStart::DoseUnknown);
    hold(s, 15.4 + 3.0, 0.6, 4.0);
    CHECK(s.phase() == Phase::Ready);
    CHECK(!s.dose().has_value());
    NEAR(s.water(), 0.0, 0.05);
}

// A pour is water once it's 20 g past the coffee, and stays water through
// the bloom's wait, still as the scale is then.
static void testAPourIsWaterThroughTheBloom()
{
    Session s = dosed();
    pour(s, 15.4, 3.3, 8.3);         // 30 g of bloom
    hold(s, 15.4 + 30.0, 8.4, 40.0); // the wait
    CHECK(s.phase() == Phase::Brewing);
    NEAR(s.elapsed(40.0), 40.0 - 3.7, 1e-6); // from the first 2 g, at 3.7 s
    CHECK(s.dose() && std::fabs(*s.dose() - 15.4) < 0.05);
}

// A kettle tipped fast lands all at once, as far as the scale can tell: water
// all the same.
static void testAFastPourIsWaterToo()
{
    Session s = dosed();
    hold(s, 15.4 + 40.0, 3.3, 10.0);
    CHECK(s.phase() == Phase::Brewing);
    NEAR(s.elapsed(10.0), 6.7, 1e-6);
}

// With auto-start off the clock waits for Space; water poured before it is
// still water, not coffee.
static void testWithAutoStartOffWaterIsNotCoffee()
{
    SessionConfig c;
    c.autoStart = false;
    Session s = dosed(c);
    pour(s, 15.4, 3.3, 8.3);
    hold(s, 15.4 + 30.0, 8.4, 12.0);
    CHECK(s.phase() == Phase::Ready);
    CHECK(s.dose() && std::fabs(*s.dose() - 15.4) < 0.05);
    NEAR(s.water(), 30.0, 0.05);
}

// Back to the sizes, or asleep, before the water: the locked coffee is let
// go and weighed again, from the same zero.
static void testUnlockingGoesBackToWeighingTheCoffee()
{
    Session s = dosed();
    CHECK(s.phase() == Phase::Ready);
    CHECK(s.unlock());
    CHECK(s.phase() == Phase::WaitingForDose);
    CHECK(!s.dose().has_value());
    NEAR(s.net(), 15.4, 0.05); // the coffee is still coffee
    CHECK(!s.unlock());        // once is enough
    // Still on the scale and in range, it locks again by itself.
    hold(s, 15.4, 3.3, 5.6);
    CHECK(s.phase() == Phase::Ready);
}

// Zeroed with the coffee in, there is no dose to let go: it starts again
// from that zero.
static void testUnlockingWithTheCoffeeZeroedIn()
{
    Session s;
    hold(s, 15.4, 0.0, 0.5);
    s.tare();
    CHECK(s.brew() == gina::BrewStart::DoseUnknown);
    CHECK(s.phase() == Phase::Ready);
    CHECK(s.unlock());
    CHECK(s.phase() == Phase::WaitingForDose);
    NEAR(s.net(), 0.0, 0.05);
}

// Once the water is in, it is a brew: nothing to let go.
static void testUnlockingLeavesABrewAlone()
{
    Session s = dosed();
    hold(s, 15.4 + 10.0, 3.3, 4.0);
    CHECK(s.phase() == Phase::Brewing);
    CHECK(!s.unlock());
    CHECK(s.phase() == Phase::Brewing);
    s.stop(5.0);
    CHECK(!s.unlock());
    CHECK(s.phase() == Phase::Done);
    Session fresh;
    CHECK(!fresh.unlock());
}

// SCALE (docs/superpowers/specs/2026-12-21-scale-mode-design.md): while
// weighing, the readings move the weight and nothing else.

// 15.4 g, held still: a dose by every rule, but not on SCALE.
static void testWeighingLocksNoDose()
{
    Session s;
    hold(s, 0.0, 0.0, 0.5);
    CHECK(s.weigh());
    hold(s, 15.4, 1.0, 5.0);
    CHECK(s.phase() == Phase::WaitingForDose);
    CHECK(!s.dose().has_value());
    NEAR(s.net(), 15.4, 0.05);
}

// Water poured into a bowl, at a kettle's pace: no clock, ever.
static void testWeighingStartsNoBrew()
{
    Session s;
    hold(s, 0.0, 0.0, 0.5);
    CHECK(s.weigh());
    bool brewed = false;
    for (double t = 0.6; t <= 33.6 + 1e-9; t += 0.1)
    {
        s.update(raw(std::min(300.0, 10.0 * (t - 0.6))), t);
        brewed = brewed || s.phase() == Phase::Brewing;
    }
    CHECK(!brewed);
    CHECK(!s.startedByPour());
    NEAR(s.net(), 300.0, 0.1);
}

// Coffee locked before SCALE opened is let go; the weight stays.
static void testWeighLetsGoOfALockedDose()
{
    Session s = dosed();
    CHECK(s.phase() == Phase::Ready);
    CHECK(s.weigh());
    CHECK(s.weighing());
    CHECK(s.phase() == Phase::WaitingForDose);
    CHECK(!s.dose().has_value());
    NEAR(s.net(), 15.4, 0.05);
}

// So is a finished brew: its carafe is just a weight now.
static void testWeighLetsGoOfAFinishedBrew()
{
    Session s = dosed();
    hold(s, 15.4 + 250.0, 3.3, 5.0);
    s.stop(5.0);
    CHECK(s.phase() == Phase::Done);
    CHECK(s.weigh());
    CHECK(s.phase() == Phase::WaitingForDose);
    CHECK(!s.dose().has_value());
    NEAR(s.net(), 265.4, 0.05);
}

// A brew under way isn't SCALE's to end.
static void testWeighIsRefusedInABrew()
{
    Session s = dosed();
    hold(s, 15.4 + 40.0, 3.3, 4.0);
    CHECK(s.phase() == Phase::Brewing);
    CHECK(!s.weigh());
    CHECK(s.phase() == Phase::Brewing);
    CHECK(!s.weighing());
}

static void testTareZeroesWhileWeighing()
{
    Session s;
    hold(s, 0.0, 0.0, 0.5);
    CHECK(s.weigh());
    hold(s, 250.0, 1.0, 2.0);
    s.tare();
    hold(s, 250.0, 2.1, 3.0);
    NEAR(s.net(), 0.0, 0.05);
    CHECK(s.weighing());
}

static void testTheFirstReadingIsTheZeroWhileWeighing()
{
    Session s;
    CHECK(s.weigh());
    CHECK(s.phase() == Phase::WaitingForZero);
    s.update(raw(100.0), 0.0);
    NEAR(s.net(), 0.0, 0.05);
    CHECK(s.phase() == Phase::WaitingForDose);
}

// Out of SCALE, a pour is a brew again, rising from what was weighed.
static void testAfterWeighingAPourStartsTheBrew()
{
    Session s;
    hold(s, 0.0, 0.0, 0.5);
    CHECK(s.weigh());
    hold(s, 300.0, 1.0, 4.0);
    s.stopWeighing(4.0);
    CHECK(!s.weighing());
    hold(s, 300.0, 4.1, 7.0);
    CHECK(s.phase() != Phase::Brewing);
    pour(s, 300.0, 7.0, 17.0);
    CHECK(s.phase() == Phase::Brewing);
    CHECK(s.startedByPour());
}

// /start on SCALE is a brew asked for: the weighing ends.
static void testStartingByHandEndsTheWeighing()
{
    Session s;
    hold(s, 0.0, 0.0, 0.5);
    CHECK(s.weigh());
    s.start(2.0);
    CHECK(s.phase() == Phase::Brewing);
    CHECK(!s.weighing());
}

// Coffee's next step, should it be asked for while SCALE is up (a tap that
// lands under the help does), makes nothing of the weight either: no dose,
// and no zero of its own.
static void testWeighingRefusesCoffeesNextStep()
{
    Session s;
    hold(s, 0.0, 0.0, 0.5);
    CHECK(s.weigh());
    hold(s, 15.4, 1.0, 4.0);
    CHECK(s.brew() == gina::BrewStart::NotNow);
    CHECK(!s.lockDose());
    CHECK(s.phase() == Phase::WaitingForDose);
    CHECK(!s.dose().has_value());
    NEAR(s.net(), 15.4, 0.05);
    // With nothing weighed, brew() would zero the scale and wait for water.
    s.tare();
    hold(s, 15.4, 4.1, 5.0);
    NEAR(s.net(), 0.0, 0.05);
    CHECK(s.brew() == gina::BrewStart::NotNow);
    CHECK(s.phase() == Phase::WaitingForDose);
    CHECK(s.weighing());
}

int main()
{
    testWeighingRefusesCoffeesNextStep();
    testWeighingLocksNoDose();
    testWeighingStartsNoBrew();
    testWeighLetsGoOfALockedDose();
    testWeighLetsGoOfAFinishedBrew();
    testWeighIsRefusedInABrew();
    testTareZeroesWhileWeighing();
    testTheFirstReadingIsTheZeroWhileWeighing();
    testAfterWeighingAPourStartsTheBrew();
    testStartingByHandEndsTheWeighing();
    testUnlockingGoesBackToWeighingTheCoffee();
    testUnlockingWithTheCoffeeZeroedIn();
    testUnlockingLeavesABrewAlone();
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
    testSpaceWithTheCoffeeAlreadyInZeroesAndWaitsForTheWater();
    testSpaceLocksTheCoffeeOnTheScaleAsItStands();
    testSpaceAfterABrewStartsTheNextFromWhatIsOnTheScale();
    testSpaceLeavesALockedDoseAndARunningClockAlone();
    testSpaceBeforeAnyReadingDoesNothing();
    testAForgottenSpaceWithTheCoffeeZeroedInStartsAtThePour();
    testAForgottenSpaceKeepsACoffeeThatSatStill();
    testAHandOnTheScaleIsCalledOff();
    testAHandOverALockedDoseKeepsTheDose();
    testAnEmptyScaleIsNoBrew();
    testAFinishedBrewIsStillFinishedAfterAHand();
    testARealBrewIsNotCalledOff();
    testAfterABrewAPourStartsTheNext();
    testWithAutoStartOffAPourStartsNothing();
    testTheUsualAutoStartIsNotAPourStart();
    testCoffeeAddedAfterTheLockIsCoffee();
    testALittleMoreCoffeeFollowsTheDose();
    testAKnockIsNotABrew();
    testMoreCoffeeWithTheCoffeeZeroedInZeroesAgain();
    testAPourIsWaterThroughTheBloom();
    testAFastPourIsWaterToo();
    testWithAutoStartOffWaterIsNotCoffee();
    return ginatest::summary("session");
}
