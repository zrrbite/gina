/*
 * A waking tap wakes the screen and does nothing else.
 */

#include "check.hpp"
#include "gina/sleep.hpp"

using gina::SleepState;

static void testAwakeTapsAct()
{
    SleepState s;
    CHECK(!s.asleep());
    CHECK(s.admit(10.0));
}

static void testTheWakingTapIsSwallowed()
{
    SleepState s;
    s.sleep();
    CHECK(s.asleep());
    CHECK(!s.admit(100.0));
    CHECK(!s.asleep());
}

static void testADoubleTapOnADarkScreenPressesNothing()
{
    SleepState s;
    s.sleep();
    s.admit(100.0);
    CHECK(!s.admit(100.2)); // within WAKE_SWALLOW_S
    CHECK(s.admit(100.4));
}

static void testWeightWakesTooAndTheNextTapIsGuarded()
{
    SleepState s;
    s.sleep();
    s.wake(50.0);
    CHECK(!s.asleep());
    CHECK(!s.admit(50.1));
    CHECK(s.admit(51.0));
}

static void testATapOnTheSaverIsSwallowedToo()
{
    SleepState s;
    s.saver();
    CHECK(s.saving() && !s.asleep());
    CHECK(!s.admit(10.0)); // it only dismisses the saver
    CHECK(!s.saving());
    CHECK(s.admit(11.0));
}

static void testACupEndsTheSaver()
{
    SleepState s;
    s.saver();
    s.wake(20.0);
    CHECK(!s.saving());
}

static void testOffReplacesTheSaver()
{
    SleepState s;
    s.saver();
    s.sleep();
    CHECK(s.asleep() && !s.saving());
}

int main()
{
    testATapOnTheSaverIsSwallowedToo();
    testACupEndsTheSaver();
    testOffReplacesTheSaver();
    testAwakeTapsAct();
    testTheWakingTapIsSwallowed();
    testADoubleTapOnADarkScreenPressesNothing();
    testWeightWakesTooAndTheNextTapIsGuarded();
    return ginatest::summary("sleep");
}
