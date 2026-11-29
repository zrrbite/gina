#include "gina/recipe.hpp"

#include <cmath>

namespace gina
{

double waterFor(double _waterG, double _doseMinG, double _doseMaxG, std::optional<double> _doseG)
{
    if (!_doseG || _doseMinG <= 0.0 || _doseMaxG < _doseMinG)
    {
        return _waterG;
    }
    return std::round(_waterG * *_doseG / _doseMinG);
}

} // namespace gina
