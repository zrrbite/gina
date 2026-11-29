#pragma once

/*
 * What a tap anywhere on the screen does, before there are buttons. A
 * colleague with no keyboard must be able to brew with taps alone.
 */

#include "gina/session.hpp"

#include <string>

namespace gina
{

enum class TapAction
{
    None,
    Tare,        // start a new brew: zero the scale, add the coffee next
    LockDose,    // the coffee is in: lock it as the dose, water counts from here
    ConfirmStep, // a profile step that ends on a tap: valve, stir, drained
    Start,       // start the clock (auto-start off)
    Stop         // stop a free brew's clock: it has no step to end it
};

// _coffeeOnScale: while dosing, the scale holds at least a minimal dose.
TapAction tapAction(Phase _phase, bool _waitingForTap, bool _freeBrew, bool _autoStart,
                    bool _coffeeOnScale);

// The footer's line: which key does what comes next, or nothing when no key
// is needed. _enter is what Enter does now (what a tap does); _step is the
// pending profile step, for ConfirmStep.
std::string keyHint(Phase _phase, TapAction _enter, const std::string &_step);

// The quiet screen's footer: the one key for what comes next, in a word
// ("Enter", "stop"), or no key when none is needed.
struct KeyCue
{
    std::string key;
    std::string what;
};
KeyCue keyCue(Phase _phase, TapAction _enter);

} // namespace gina
