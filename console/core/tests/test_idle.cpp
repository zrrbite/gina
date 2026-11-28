/*
 * Who's there: activity, and when to sleep or give up on a brew.
 */

#include "check.hpp"
#include "gina/idle.hpp"

using gina::Activity;
using gina::Phase;

static void testQuietCountsFromTheStart()
{
    Activity a(100.0);
    NEAR(a.quietFor(160.0), 60.0, 1e-9);
}

static void testInputResetsTheQuiet()
{
    Activity a(0.0);
    a.input(50.0);
    NEAR(a.quietFor(80.0), 30.0, 1e-9);
}

static void testACupOnTheGinaIsActivity()
{
    Activity a(0.0);
    CHECK(!a.weight(0.0, 1.0)); // the first reading only sets the reference
    CHECK(a.weight(209.0, 10.0));
    NEAR(a.quietFor(15.0), 5.0, 1e-9);
}

static void testNoiseAndSlowDriftAreNot()
{
    Activity a(0.0);
    a.weight(0.0, 1.0);
    CHECK(!a.weight(0.3, 2.0));
    CHECK(!a.weight(-0.4, 3.0));
    CHECK(!a.weight(1.9, 4.0));
    NEAR(a.quietFor(4.0), 4.0, 1e-9);
    // ...but drift that adds up to 2 g from the reference does count.
    CHECK(a.weight(2.0, 5.0));
}

static void testTheReferenceMovesWithEachChange()
{
    Activity a(0.0);
    a.weight(0.0, 1.0);
    CHECK(a.weight(15.4, 2.0));
    CHECK(!a.weight(16.0, 3.0)); // 0.6 g from 15.4, not from 0
}

static void testAnUnfinishedBrewIsAbandonedAfterTenQuietMinutes()
{
    CHECK(!gina::shouldAbandon(Phase::Brewing, 599.0));
    CHECK(gina::shouldAbandon(Phase::Brewing, 600.0));
    CHECK(gina::shouldAbandon(Phase::Ready, 600.0)); // a locked dose, no water
    CHECK(!gina::shouldAbandon(Phase::WaitingForDose, 10000.0));
    CHECK(!gina::shouldAbandon(Phase::Done, 10000.0));
}

static void testTheScreenSleepsWhenNothingIsUnfinished()
{
    CHECK(gina::shouldSleep(Phase::Done, 300.0, 300.0));
    CHECK(gina::shouldSleep(Phase::WaitingForDose, 300.0, 300.0));
    CHECK(!gina::shouldSleep(Phase::Done, 299.0, 300.0));
    CHECK(!gina::shouldSleep(Phase::Brewing, 10000.0, 300.0)); // never mid-brew
    CHECK(!gina::shouldSleep(Phase::Ready, 10000.0, 300.0));   // abandon first
    CHECK(!gina::shouldSleep(Phase::Done, 10000.0, 0.0));      // 0: never
}

int main()
{
    testQuietCountsFromTheStart();
    testInputResetsTheQuiet();
    testACupOnTheGinaIsActivity();
    testNoiseAndSlowDriftAreNot();
    testTheReferenceMovesWithEachChange();
    testAnUnfinishedBrewIsAbandonedAfterTenQuietMinutes();
    testTheScreenSleepsWhenNothingIsUnfinished();
    return ginatest::summary("idle");
}
