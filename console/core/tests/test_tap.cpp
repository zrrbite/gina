/*
 * What a tap anywhere does, and Space, and Enter: one action, always the
 * obvious next thing.
 */

#include "check.hpp"
#include "gina/tap.hpp"

using gina::Phase;
using gina::TapAction;
using gina::tapAction;

// Nothing weighed, or a brew just finished: the coffee is taken to be in.
// The scale zeroes with it on and the water counts from there. (t is the
// key for an empty scale.)
static void testWithNothingWeighedATapBrewsWithTheCoffeeAlreadyIn()
{
    CHECK(tapAction(Phase::Done, false, true, true, false) == TapAction::Brew);
    CHECK(tapAction(Phase::WaitingForDose, false, true, true, false) == TapAction::Brew);
    CHECK(tapAction(Phase::WaitingForZero, false, true, true, false) == TapAction::Tare);
}

// One key for everything means the press that starts a brew and the press
// that stops it are the same key: a second press right after the first
// must not end the brew.
static void testAStopRightAfterTheStartDoesNotCount()
{
    CHECK(!gina::stopCounts(0.0));
    CHECK(!gina::stopCounts(9.9));
    CHECK(gina::stopCounts(10.0));
    CHECK(gina::stopCounts(180.0));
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
    CHECK(tapAction(Phase::Done, false, true, true, true) == TapAction::Brew);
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
    CHECK(gina::keyHint(Phase::WaitingForDose, TapAction::Brew, "") ==
          "Coffee already in? Space brews");
}

static void testWithCoffeeOnTheScaleSpaceLocksIt()
{
    CHECK(gina::keyHint(Phase::WaitingForDose, TapAction::LockDose, "") ==
          "Space when the coffee is in");
}

static void testAfterABrewBothWaysToTheNextAreNamed()
{
    CHECK(gina::keyHint(Phase::Done, TapAction::Brew, "") ==
          "Next brew: Space if the coffee is in, t zeroes the scale first");
}

static void testAStepWaitingForTheKeyIsNamed()
{
    for (const Phase p : {Phase::WaitingForDose, Phase::Ready, Phase::Brewing})
    {
        CHECK(gina::keyHint(p, TapAction::ConfirmStep, "close the valve") ==
              "Space when done: close the valve");
    }
}

static void testTheClockKeys()
{
    CHECK(gina::keyHint(Phase::Ready, TapAction::Start, "") ==
          "Space when you pour: it starts the clock");
    CHECK(gina::keyHint(Phase::Brewing, TapAction::Stop, "") ==
          "Space when it has drained, to stop the clock");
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
    CHECK(cueIs(gina::keyCue(Phase::WaitingForDose, TapAction::Brew), "Space", "brew"));
    CHECK(cueIs(gina::keyCue(Phase::WaitingForDose, TapAction::LockDose), "Space", "brew"));
    CHECK(cueIs(gina::keyCue(Phase::Done, TapAction::Brew), "Space", "brew"));
}

// One name on the screen for the one key; Enter does the same.
static void testTheCueDuringABrewIsSpaceToo()
{
    CHECK(cueIs(gina::keyCue(Phase::Brewing, TapAction::Stop), "Space", "stop"));
    CHECK(cueIs(gina::keyCue(Phase::Ready, TapAction::Start), "Space",
                "start")); // Space all the way in
    CHECK(cueIs(gina::keyCue(Phase::Brewing, TapAction::ConfirmStep), "Space", "done"));
    CHECK(cueIs(gina::keyCue(Phase::Ready, TapAction::ConfirmStep), "Space", "done"));
}

static void testNoCueWhenNoKeyIsNeeded()
{
    CHECK(gina::keyCue(Phase::WaitingForZero, TapAction::Tare).key.empty());
    CHECK(gina::keyCue(Phase::Ready, TapAction::None).key.empty()); // the pour starts it
    CHECK(gina::keyCue(Phase::Brewing, TapAction::None).key.empty());
}

int main()
{
    testWithNothingWeighedATapBrewsWithTheCoffeeAlreadyIn();
    testAStopRightAfterTheStartDoesNotCount();
    testAStepWaitingForATapComesFirst();
    testWithCoffeeOnTheScaleATapLocksItForTheWater();
    testAFreeBrewStopsOnATap();
    testAProfileMidPourIgnoresTaps();
    testTheClockStartsOnATapOnlyWithoutAutoStart();
    testWithNothingWeighedYetSpaceIsForCoffeeAlreadyIn();
    testWithCoffeeOnTheScaleSpaceLocksIt();
    testAfterABrewBothWaysToTheNextAreNamed();
    testAStepWaitingForTheKeyIsNamed();
    testTheClockKeys();
    testNoHintWhenNoKeyIsNeeded();
    testTheCueBeforeABrewIsSpace();
    testTheCueDuringABrewIsSpaceToo();
    testNoCueWhenNoKeyIsNeeded();
    return ginatest::summary("tap");
}
