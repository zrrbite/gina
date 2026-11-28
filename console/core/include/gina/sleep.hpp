#pragma once

/*
 * The screen's sleep state, and the rule that a waking tap does nothing else.
 */

namespace gina
{

// Taps this soon after waking are swallowed too, so a double tap on a dark
// screen doesn't press whatever is under the finger.
constexpr double WAKE_SWALLOW_S = 0.3;

class SleepState
{
public:
    // Off: dark and disconnected.
    bool asleep() const;
    // The screensaver: not asleep, but not the brew screen either.
    bool saving() const;

    void sleep();
    void saver();

    // Woken by something other than a tap: the weight moving.
    void wake(double _now);

    // A tap or key at _now. Returns whether to act on it: false when it woke
    // the screen, or came within WAKE_SWALLOW_S of waking.
    bool admit(double _now);

private:
    bool asleep_ = false;
    bool saving_ = false;
    double wokeAt_ = -1e9;
};

} // namespace gina
