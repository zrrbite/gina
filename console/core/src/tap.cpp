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
        return _coffeeOnScale ? TapAction::LockDose : TapAction::Tare;
    case Phase::WaitingForZero:
    case Phase::Done:
        return TapAction::Tare;
    case Phase::Ready:
        return _autoStart ? TapAction::None : TapAction::Start;
    case Phase::Brewing:
        return _freeBrew ? TapAction::Stop : TapAction::None;
    }
    return TapAction::None;
}

std::string keyHint(Phase _phase, TapAction _enter, const std::string &_step)
{
    switch (_enter)
    {
    case TapAction::ConfirmStep:
        return "Enter when done: " + _step;
    case TapAction::LockDose:
        return "Space when the coffee is in";
    case TapAction::Tare:
        if (_phase == Phase::WaitingForDose)
        {
            return "Coffee already in? Space brews";
        }
        if (_phase == Phase::Done)
        {
            return "Next brew: Space if the coffee is in, Enter zeroes the scale first";
        }
        break; // nothing read yet
    case TapAction::Start:
        return "Space when you pour: it starts the clock";
    case TapAction::Stop:
        return "Enter when it has drained, to stop the clock";
    case TapAction::None:
        break;
    }
    return std::string();
}

KeyCue keyCue(Phase _phase, TapAction _enter)
{
    switch (_enter)
    {
    case TapAction::ConfirmStep:
        return {"Enter", "done"};
    case TapAction::LockDose:
        return {"Space", "brew"};
    case TapAction::Tare:
        // Space brews whether the coffee is in yet or not: it locks it, or it
        // zeroes with it on. Nothing to do before the scale has spoken.
        if (_phase == Phase::WaitingForDose || _phase == Phase::Done)
        {
            return {"Space", "brew"};
        }
        break;
    case TapAction::Start:
        return {"Space", "start"}; // Enter does it too
    case TapAction::Stop:
        return {"Enter", "stop"};
    case TapAction::None:
        break;
    }
    return {};
}

} // namespace gina
