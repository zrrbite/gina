#pragma once

/*
 * A key held down, on a terminal.
 *
 * A terminal says when a key goes down and never when it comes up; a key
 * kept down arrives as the same press over and over, after the keyboard's
 * wait before repeating. So "held" is: pressed, and the presses haven't
 * stopped coming. One press alone counts for FIRST_S, long enough to reach
 * the first repeat; after that the key is up REPEAT_S after the last one.
 */

namespace gina
{

class HeldKey
{
public:
    // Longer than a keyboard waits before repeating: 0.25 s on the Pi's
    // console, about 0.4 s on a Mac as it comes.
    static constexpr double FIRST_S = 0.8;
    // Longer than the gap between repeats, about 0.09 s on both.
    static constexpr double REPEAT_S = 0.3;

    // The key arrived at _t: a press, or a repeat of one.
    void press(double _t);
    // Something else was pressed: it is up.
    void release();
    bool held(double _now) const;

private:
    double until_ = -1.0; // held up to here; < 0: not pressed
};

} // namespace gina
