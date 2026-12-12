#include "gina/recipe.hpp"

#include <algorithm>
#include <cmath>

namespace gina
{

BrewSize brewSize(int _index, double _waterG, double _doseMinG, double _doseMaxG)
{
    const int i = std::clamp(_index, 0, BREW_SIZES - 1);
    if (i >= WATER_SIZES)
    {
        return {_waterG, _doseMinG, _doseMaxG, true};
    }
    // 250, 375, 500 and 750 g from 250 g.
    static constexpr double FACTORS[WATER_SIZES] = {1.0, 1.5, 2.0, 3.0};
    const double f = FACTORS[i];
    return {_waterG * f, _doseMinG * f, _doseMaxG * f, false};
}

double brewWater(const BrewSize &_size, std::optional<double> _doseG)
{
    if (!_size.byRatio || !_doseG)
    {
        return _size.waterG;
    }
    return std::round(*_doseG * RATIO_WATER_G / RATIO_COFFEE_G);
}

} // namespace gina
