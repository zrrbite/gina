#pragma once

/*
 * Whether anybody is there: the rules behind the screen timeout and behind
 * ending a brew nobody finished (docs/superpowers/specs/
 * 2026-11-28-touch-console-design.md, "Sleep and wake", "Brews nobody
 * finishes").
 *
 * Activity is a tap, a key, a command, or the weight moving by
 * ACTIVITY_GRAMS or more. Time is passed in, never read.
 */

#include "gina/session.hpp"

namespace gina
{

// The owner's decision: a brew quiet this long has been abandoned.
constexpr double ABANDON_AFTER_S = 600.0;

// A weight change this big means someone is at the Gina.
constexpr double ACTIVITY_GRAMS = 2.0;

class Activity
{
public:
    // Quiet is counted from _now until the first activity.
    explicit Activity(double _now = 0.0);

    // A tap, key or command.
    void input(double _now);

    // A filtered net reading. Counts as activity, and returns true, when it is
    // ACTIVITY_GRAMS or more from the reading the last such change left
    // behind -- so slow drift doesn't keep the screen awake, and a cup does.
    bool weight(double _netG, double _now);

    // Seconds since the last activity.
    double quietFor(double _now) const;

private:
    double last_;
    bool hasRef_ = false;
    double refG_ = 0.0;
};

// An unfinished brew -- a locked dose waiting for water, or a running clock --
// quiet for ABANDON_AFTER_S.
bool shouldAbandon(Phase _phase, double _quietS);

// A recipe on the screen holds it this long after the last activity: long
// enough to weigh a dough out with floury hands, not so long that a screen
// left on a recipe is on all night.
constexpr double RECIPE_HOLD_S = 1200.0;

// What the screen should show after _quietS of quiet: the brew screen, the
// screensaver (after _saverAfterS; the Gina stays connected, so a cup wakes
// it), or nothing (after _sleepAfterS; off and disconnected). 0 or less turns
// a stage off. Never anything but On with a brew unfinished. _keepOn (a
// timer running, or one ended and not yet seen) holds the screen: it stays
// as it was left, the timer in its top bar, never Saver and never Off. From
// the saver's time on that is Held, not On: the saver's other job, letting
// go of the Gina, is still to do. _recipeUp (SOURDOUGH or PIZZA on the
// screen) holds it the same way, but only until RECIPE_HOLD_S of quiet.
enum class IdleStage
{
    On,
    Saver,
    Held,
    Off
};
IdleStage idleStage(Phase _phase, double _quietS, double _saverAfterS, double _sleepAfterS,
                    bool _keepOn = false, bool _recipeUp = false);

// The screen may sleep after _sleepAfterS of quiet (0 or less: never), but
// never with a brew unfinished: that ends by abandoning first, so a cup put on
// a sleeping Gina can never start somebody else's clock.
bool shouldSleep(Phase _phase, double _quietS, double _sleepAfterS);

} // namespace gina
