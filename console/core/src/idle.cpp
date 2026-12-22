#include "gina/idle.hpp"

#include <cmath>

namespace gina
{

Activity::Activity(double _now) : last_(_now) {}

void Activity::input(double _now)
{
    last_ = _now;
}

bool Activity::weight(double _netG, double _now)
{
    if (!hasRef_)
    {
        hasRef_ = true;
        refG_ = _netG;
        return false;
    }
    if (std::fabs(_netG - refG_) < ACTIVITY_GRAMS - 1e-9)
    {
        return false;
    }
    refG_ = _netG;
    last_ = _now;
    return true;
}

double Activity::quietFor(double _now) const
{
    return _now > last_ ? _now - last_ : 0.0;
}

bool shouldAbandon(Phase _phase, double _quietS)
{
    return (_phase == Phase::Ready || _phase == Phase::Brewing) && _quietS >= ABANDON_AFTER_S;
}

IdleStage idleStage(Phase _phase, double _quietS, double _saverAfterS, double _sleepAfterS,
                    bool _keepOn, bool _recipeUp)
{
    if (_phase == Phase::Ready || _phase == Phase::Brewing)
    {
        return IdleStage::On;
    }
    const bool saverDue = _saverAfterS > 0.0 && _quietS >= _saverAfterS;
    // A recipe is read while the dough is weighed out: held, for a while.
    if (_keepOn || (_recipeUp && _quietS < RECIPE_HOLD_S))
    {
        return saverDue ? IdleStage::Held : IdleStage::On;
    }
    if (_sleepAfterS > 0.0 && _quietS >= _sleepAfterS)
    {
        return IdleStage::Off;
    }
    return saverDue ? IdleStage::Saver : IdleStage::On;
}

bool shouldSleep(Phase _phase, double _quietS, double _sleepAfterS)
{
    if (_sleepAfterS <= 0.0 || _phase == Phase::Ready || _phase == Phase::Brewing)
    {
        return false;
    }
    return _quietS >= _sleepAfterS;
}

} // namespace gina
