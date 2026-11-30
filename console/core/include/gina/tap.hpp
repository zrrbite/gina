#pragma once

/*
 * What a tap anywhere on the screen does, and Space, and Enter: one action,
 * the next thing. A colleague with no keyboard must be able to brew with
 * taps alone, and nobody should have to know which of two keys it is.
 */

#include "gina/session.hpp"

#include <string>

namespace gina
{

enum class TapAction
{
    None,
    Tare,        // zero the scale: nothing has been read from it yet
    Brew,        // the coffee is already in: zero with it on, water counts from here
    LockDose,    // the coffee is in: lock it as the dose, water counts from here
    ConfirmStep, // a profile step that ends on a tap: valve, stir, drained
    Start,       // start the clock (auto-start off)
    Stop         // stop a free brew's clock: it has no step to end it
};

// _coffeeOnScale: while dosing, the scale holds at least a minimal dose.
TapAction tapAction(Phase _phase, bool _waitingForTap, bool _freeBrew, bool _autoStart,
                    bool _coffeeOnScale);

// A free brew is stopped by the key that started it, so a stop this soon
// after the start is a second press of the start, not a stop.
constexpr double STOP_AFTER_S = 10.0;
bool stopCounts(double _brewingForS);

// The footer's line: which key does what comes next, or nothing when no key
// is needed. _enter is what the key does now (what a tap does); _step is the
// pending profile step, for ConfirmStep.
std::string keyHint(Phase _phase, TapAction _enter, const std::string &_step);

// The quiet screen's footer: the one key for what comes next, in a word
// ("Space", "stop"), or no key when none is needed. Always Space: one name
// for the one key, though Enter does the same.
struct KeyCue
{
    std::string key;
    std::string what;
};
KeyCue keyCue(Phase _phase, TapAction _enter);

} // namespace gina
