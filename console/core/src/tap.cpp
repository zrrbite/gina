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

} // namespace gina
