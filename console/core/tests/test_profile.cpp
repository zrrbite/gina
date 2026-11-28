/*
 * The starter profiles, and walking through one.
 */

#include "check.hpp"
#include "gina/profile.hpp"

#include <string>

using gina::Action;
using gina::Profile;
using gina::ProfileRunner;
using gina::Step;

static void testTheStarterSetIsTheFourFromTheDoc()
{
    const auto &all = gina::builtinProfiles();
    CHECK(all.size() == 4);
    CHECK(all[0].name == "Pour-over");
    CHECK(all[1].name == "Full immersion");
    for (const Profile &p : all)
    {
        // The one recipe: 15-16 g to 250 g, and the last pour is the water.
        CHECK(p.doseMinG == 15.0 && p.doseMaxG == 16.0 && p.waterG == 250.0);
        double lastPour = 0;
        for (const Step &s : p.steps)
        {
            if (s.action == Action::Pour)
            {
                CHECK(s.toG > lastPour); // pours only ever go up
                lastPour = s.toG;
            }
        }
        CHECK(lastPour == p.waterG);
        CHECK(p.steps.back().action == Action::Drawdown);
    }
}

static void testProfilesAreFoundByNumberOrName()
{
    CHECK(gina::findProfile("2") == &gina::builtinProfiles()[1]);
    CHECK(gina::findProfile("full") == &gina::builtinProfiles()[1]);
    CHECK(gina::findProfile("HYBRID: P") == &gina::builtinProfiles()[3]);
    CHECK(gina::findProfile("9") == nullptr);
    CHECK(gina::findProfile("espresso") == nullptr);
    CHECK(gina::findProfile("") == nullptr);
}

static void testStepsDescribeThemselves()
{
    Step pour;
    pour.action = Action::Pour;
    pour.toG = 150;
    pour.byS = 75;
    CHECK(gina::describe(pour) == "Pour to 150 g by 1:15");
    pour.byS = -1;
    pour.toG = 30;
    pour.label = "bloom";
    CHECK(gina::describe(pour) == "Pour to 30 g: bloom");

    Step valve;
    valve.action = Action::Valve;
    valve.closedPct = 100;
    CHECK(gina::describe(valve) == "Close the valve");
    valve.closedPct = 0;
    CHECK(gina::describe(valve) == "Open the valve");
    valve.closedPct = 70;
    CHECK(gina::describe(valve) == "Set the valve to 70 % closed");

    Step wait;
    wait.action = Action::Wait;
    wait.untilS = 40;
    CHECK(gina::describe(wait) == "Wait until 0:40");
}

static void testClockLabels()
{
    CHECK(gina::clockLabel(75) == "1:15");
    CHECK(gina::clockLabel(0) == "0:00");
    CHECK(gina::clockLabel(-3) == "0:00");
    CHECK(gina::clockLabel(600.9) == "10:00");
}

static void testAPourOverWalksThrough()
{
    ProfileRunner r(gina::findProfile("Pour-over"));
    CHECK(r.waitingForTap()); // open the valve
    r.update(0, 0, false, 2.0);
    CHECK(r.index() == 0);
    CHECK(r.confirm());
    r.update(10, 1, true, 2.0);
    CHECK(r.index() == 1); // bloom, to 30 g
    r.update(28.5, 5, true, 2.0);
    CHECK(r.index() == 2); // within 2 g: the wait until 0:40
    r.update(30, 39, true, 2.0);
    CHECK(r.index() == 2);
    r.update(30, 40, true, 2.0);
    CHECK(r.index() == 3); // to 150 g
    r.update(150, 70, true, 2.0);
    r.update(249, 115, true, 2.0);
    CHECK(r.index() == 5); // the drawdown
    CHECK(r.waitingForTap());
    CHECK(!r.done());
    CHECK(r.confirm());
    CHECK(r.done());
}

static void testWaitsHoldWhileTheClockIsStopped()
{
    ProfileRunner r(gina::findProfile("Pour-over"));
    r.confirm();
    r.update(30, 0, true, 2.0);
    CHECK(r.index() == 2);
    r.update(30, 100, false, 2.0);
    CHECK(r.index() == 2);
}

static void testConfirmOnlyCompletesTapSteps()
{
    ProfileRunner r(gina::findProfile("Pour-over"));
    r.confirm();
    CHECK(r.index() == 1);
    CHECK(!r.confirm()); // a pour ends on weight, not a tap
    CHECK(r.index() == 1);
}

static void testAConfirmCatchesUpWithThePour()
{
    // Water poured before the valve step was confirmed still counts.
    ProfileRunner r(gina::findProfile("Full immersion"));
    r.update(250, 10, true, 2.0);
    CHECK(r.index() == 0);
    r.confirm();
    r.update(250, 10, true, 2.0);
    CHECK(r.index() == 2); // straight past the pour to the stir
}

static void testTheTargetFollowsThePours()
{
    ProfileRunner r(gina::findProfile("Pour-over"));
    NEAR(r.target(250), 30, 1e-9); // valve: the first pour ahead
    r.confirm();
    NEAR(r.target(250), 30, 1e-9); // the bloom itself
    r.update(30, 5, true, 2.0);
    NEAR(r.target(250), 30, 1e-9); // waiting: the pour just made
    r.update(30, 40, true, 2.0);
    NEAR(r.target(250), 150, 1e-9);
}

static void testAFreeBrewNeverEndsByItself()
{
    ProfileRunner r;
    r.update(250, 300, true, 2.0);
    CHECK(!r.done());
    CHECK(!r.waitingForTap());
    CHECK(!r.confirm());
    NEAR(r.target(250), 250, 1e-9);
}

static void testResetGoesBackToTheFirstStep()
{
    ProfileRunner r(gina::findProfile("Pour-over"));
    r.confirm();
    r.update(30, 5, true, 2.0);
    r.reset();
    CHECK(r.index() == 0);
}

int main()
{
    testTheStarterSetIsTheFourFromTheDoc();
    testProfilesAreFoundByNumberOrName();
    testStepsDescribeThemselves();
    testClockLabels();
    testAPourOverWalksThrough();
    testWaitsHoldWhileTheClockIsStopped();
    testConfirmOnlyCompletesTapSteps();
    testAConfirmCatchesUpWithThePour();
    testTheTargetFollowsThePours();
    testAFreeBrewNeverEndsByItself();
    testResetGoesBackToTheFirstStep();
    return ginatest::summary("profile");
}
