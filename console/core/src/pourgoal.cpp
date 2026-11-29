#include "gina/pourgoal.hpp"

#include <cmath>

namespace gina
{

void PourTimer::reset()
{
    pouredAt_.reset();
}

bool PourTimer::update(double _waterG, double _targetG, double _toleranceG, double _elapsed)
{
    if (pouredAt_ || _waterG < _targetG - _toleranceG - 1e-9)
    {
        return false;
    }
    pouredAt_ = _elapsed;
    return true;
}

std::optional<double> PourTimer::pouredAt() const
{
    return pouredAt_;
}

bool onTime(double _pouredAt, double _goalS, double _marginS)
{
    return _goalS > 0.0 && std::fabs(_pouredAt - _goalS) <= _marginS + 1e-9;
}

double goalForSize(double _goalS, double _factor)
{
    return _goalS > 0.0 ? _goalS * _factor : _goalS;
}

} // namespace gina
