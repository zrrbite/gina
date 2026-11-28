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
    CHECK(tapAction(Phase::Done, false, true, true) == TapAction::Tare);
    CHECK(tapAction(Phase::WaitingForDose, false, true, true) == TapAction::Tare);
    CHECK(tapAction(Phase::WaitingForZero, false, true, true) == TapAction::Tare);
}

static void testAStepWaitingForATapComesFirst()
{
    // "Open the valve" before the coffee goes in, and mid-brew.
    CHECK(tapAction(Phase::WaitingForDose, true, false, true) == TapAction::ConfirmStep);
    CHECK(tapAction(Phase::Brewing, true, false, true) == TapAction::ConfirmStep);
    CHECK(tapAction(Phase::Ready, true, false, true) == TapAction::ConfirmStep);
}

static void testAFreeBrewStopsOnATap()
{
    CHECK(tapAction(Phase::Brewing, false, true, true) == TapAction::Stop);
}

static void testAProfileMidPourIgnoresTaps()
{
    // Pours end on weight and waits on the clock; a stray tap must not stop it.
    CHECK(tapAction(Phase::Brewing, false, false, true) == TapAction::None);
}

static void testTheClockStartsOnATapOnlyWithoutAutoStart()
{
    CHECK(tapAction(Phase::Ready, false, true, false) == TapAction::Start);
    CHECK(tapAction(Phase::Ready, false, true, true) == TapAction::None);
}

int main()
{
    testATapStartsANewBrew();
    testAStepWaitingForATapComesFirst();
    testAFreeBrewStopsOnATap();
    testAProfileMidPourIgnoresTaps();
    testTheClockStartsOnATapOnlyWithoutAutoStart();
    return ginatest::summary("tap");
}
