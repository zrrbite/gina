/*
 * What a tap anywhere does: always the obvious next thing.
 */

#include "check.hpp"
#include "gina/tap.hpp"

using gina::Phase;
using gina::TapAction;
using gina::tapAction;

static void testATapStartsANewBrew()
{
    CHECK(tapAction(Phase::Done, false, true, true, false) == TapAction::Tare);
    CHECK(tapAction(Phase::WaitingForDose, false, true, true, false) == TapAction::Tare);
    CHECK(tapAction(Phase::WaitingForZero, false, true, true, false) == TapAction::Tare);
}

static void testAStepWaitingForATapComesFirst()
{
    // "Open the valve" before the coffee goes in, and mid-brew.
    CHECK(tapAction(Phase::WaitingForDose, true, false, true, false) == TapAction::ConfirmStep);
    CHECK(tapAction(Phase::Brewing, true, false, true, false) == TapAction::ConfirmStep);
    CHECK(tapAction(Phase::Ready, true, false, true, false) == TapAction::ConfirmStep);
}

static void testWithCoffeeOnTheScaleATapLocksItForTheWater()
{
    // Coffee first, then a tap: water counts from here. Re-taring instead
    // would wipe the dose and leave the brew waiting for coffee that's in.
    CHECK(tapAction(Phase::WaitingForDose, false, true, true, true) == TapAction::LockDose);
    // A step waiting for a tap still comes first ("Open the valve").
    CHECK(tapAction(Phase::WaitingForDose, true, false, true, true) == TapAction::ConfirmStep);
    // After a brew, coffee grounds on the scale don't matter: a new brew.
    CHECK(tapAction(Phase::Done, false, true, true, true) == TapAction::Tare);
}

static void testAFreeBrewStopsOnATap()
{
    CHECK(tapAction(Phase::Brewing, false, true, true, false) == TapAction::Stop);
}

static void testAProfileMidPourIgnoresTaps()
{
    // Pours end on weight and waits on the clock; a stray tap must not stop it.
    CHECK(tapAction(Phase::Brewing, false, false, true, false) == TapAction::None);
}

static void testTheClockStartsOnATapOnlyWithoutAutoStart()
{
    CHECK(tapAction(Phase::Ready, false, true, false, false) == TapAction::Start);
    CHECK(tapAction(Phase::Ready, false, true, true, false) == TapAction::None);
}

// The footer: which key does what comes next.

static void testWithNothingWeighedYetSpaceIsForCoffeeAlreadyIn()
{
    CHECK(gina::keyHint(Phase::WaitingForDose, TapAction::Tare, "") ==
          "Coffee already in? Space brews");
}

static void testWithCoffeeOnTheScaleSpaceLocksIt()
{
    CHECK(gina::keyHint(Phase::WaitingForDose, TapAction::LockDose, "") ==
          "Space when the coffee is in");
}

static void testAfterABrewBothWaysToTheNextAreNamed()
{
    CHECK(gina::keyHint(Phase::Done, TapAction::Tare, "") ==
          "Next brew: Space if the coffee is in, Enter zeroes the scale first");
}

static void testAStepWaitingForEnterIsNamed()
{
    for (const Phase p : {Phase::WaitingForDose, Phase::Ready, Phase::Brewing})
    {
        CHECK(gina::keyHint(p, TapAction::ConfirmStep, "close the valve") ==
              "Enter when done: close the valve");
    }
}

static void testTheClockKeys()
{
    CHECK(gina::keyHint(Phase::Ready, TapAction::Start, "") ==
          "Space when you pour: it starts the clock");
    CHECK(gina::keyHint(Phase::Brewing, TapAction::Stop, "") ==
          "Enter when it has drained, to stop the clock");
}

static void testNoHintWhenNoKeyIsNeeded()
{
    // Waiting for the scale, for the water (auto-start), or a profile pouring.
    CHECK(gina::keyHint(Phase::WaitingForZero, TapAction::Tare, "").empty());
    CHECK(gina::keyHint(Phase::Ready, TapAction::None, "").empty());
    CHECK(gina::keyHint(Phase::Brewing, TapAction::None, "").empty());
}

// The quiet screen's cue: one key and one word, for the one thing to do now.
static bool cueIs(const gina::KeyCue &_c, const char *_key, const char *_what)
{
    return _c.key == _key && _c.what == _what;
}

static void testTheCueBeforeABrewIsSpace()
{
    CHECK(cueIs(gina::keyCue(Phase::WaitingForDose, TapAction::Tare), "Space", "brew"));
    CHECK(cueIs(gina::keyCue(Phase::WaitingForDose, TapAction::LockDose), "Space", "brew"));
    CHECK(cueIs(gina::keyCue(Phase::Done, TapAction::Tare), "Space", "brew"));
}

static void testTheCueDuringABrewIsEnter()
{
    CHECK(cueIs(gina::keyCue(Phase::Brewing, TapAction::Stop), "Enter", "stop"));
    CHECK(cueIs(gina::keyCue(Phase::Ready, TapAction::Start), "Space",
                "start")); // Space all the way in
    CHECK(cueIs(gina::keyCue(Phase::Brewing, TapAction::ConfirmStep), "Enter", "done"));
    CHECK(cueIs(gina::keyCue(Phase::Ready, TapAction::ConfirmStep), "Enter", "done"));
}

static void testNoCueWhenNoKeyIsNeeded()
{
    CHECK(gina::keyCue(Phase::WaitingForZero, TapAction::Tare).key.empty());
    CHECK(gina::keyCue(Phase::Ready, TapAction::None).key.empty()); // the pour starts it
    CHECK(gina::keyCue(Phase::Brewing, TapAction::None).key.empty());
}

int main()
{
    testATapStartsANewBrew();
    testAStepWaitingForATapComesFirst();
    testWithCoffeeOnTheScaleATapLocksItForTheWater();
    testAFreeBrewStopsOnATap();
    testAProfileMidPourIgnoresTaps();
    testTheClockStartsOnATapOnlyWithoutAutoStart();
    testWithNothingWeighedYetSpaceIsForCoffeeAlreadyIn();
    testWithCoffeeOnTheScaleSpaceLocksIt();
    testAfterABrewBothWaysToTheNextAreNamed();
    testAStepWaitingForEnterIsNamed();
    testTheClockKeys();
    testNoHintWhenNoKeyIsNeeded();
    testTheCueBeforeABrewIsSpace();
    testTheCueDuringABrewIsEnter();
    testNoCueWhenNoKeyIsNeeded();
    return ginatest::summary("tap");
}
