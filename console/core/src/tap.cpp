#include "gina/tap.hpp"

namespace gina
{

TapAction tapAction(Phase _phase, bool _waitingForTap, bool _freeBrew, bool _autoStart,
                    bool _coffeeOnScale)
{
    if (_waitingForTap)
    {
        return TapAction::ConfirmStep;
    }
    switch (_phase)
    {
    case Phase::WaitingForDose:
        return _coffeeOnScale ? TapAction::LockDose : TapAction::Brew;
    case Phase::Done:
        return TapAction::Brew;
    case Phase::WaitingForZero:
        return TapAction::Tare;
    case Phase::Ready:
        return _autoStart ? TapAction::None : TapAction::Start;
    case Phase::Brewing:
        return _freeBrew ? TapAction::Stop : TapAction::None;
    }
    return TapAction::None;
}

bool stopCounts(double _brewingForS)
{
    return _brewingForS >= STOP_AFTER_S - 1e-9;
}

std::string keyHint(Phase _phase, TapAction _enter, const std::string &_step)
{
    switch (_enter)
    {
    case TapAction::ConfirmStep:
        return "Space when done: " + _step;
    case TapAction::LockDose:
        return "Space when the coffee is in";
    case TapAction::Brew:
        return _phase == Phase::Done
                   ? "Next brew: Space if the coffee is in, t zeroes the scale first"
                   : "Coffee already in? Space brews";
    case TapAction::Tare:
        break; // nothing read yet
    case TapAction::Start:
        return "Space when you pour: it starts the clock";
    case TapAction::Stop:
        return "Space when it has drained, to stop the clock";
    case TapAction::None:
        break;
    }
    return std::string();
}

KeyCue keyCue(Phase _phase, TapAction _enter)
{
    (void)_phase; // the action says it all now
    switch (_enter)
    {
    case TapAction::ConfirmStep:
        return {"Space", "done"};
    case TapAction::LockDose:
        return {"Space", "brew"};
    case TapAction::Brew:
        // Space brews whether the coffee is in yet or not: it locks it, or it
        // zeroes with it on.
        return {"Space", "brew"};
    case TapAction::Tare:
        break; // nothing to do before the scale has spoken
    case TapAction::Start:
        return {"Space", "start"};
    case TapAction::Stop:
        return {"Space", "stop"};
    case TapAction::None:
        break;
    }
    return {};
}

} // namespace gina
