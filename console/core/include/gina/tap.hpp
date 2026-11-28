#pragma once

/*
 * What a tap anywhere on the screen does, before there are buttons. A
 * colleague with no keyboard must be able to brew with taps alone.
 */

#include "gina/session.hpp"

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

} // namespace gina
