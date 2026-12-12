#pragma once

/*
 * The sizes a free brew comes in, chosen before each brew. Four are amounts
 * of water: the `water` setting (250 g), half as much again, twice it and
 * three times it, each with the coffee it takes. A size's water is what was chosen whatever
 * the coffee weighs: more coffee (an updose, or 16 g in a wet filter weighing
 * 20 g) makes the brew stronger, not bigger. The last is RATIO, the other
 * way round: the water follows the coffee weighed, 125 g for every 7.5 g.
 */

#include <optional>

namespace gina
{

constexpr int WATER_SIZES = 4; // the amounts of water
constexpr int BREW_SIZES = 5;  // and RATIO after them
constexpr double RATIO_COFFEE_G = 7.5;
constexpr double RATIO_WATER_G = 125.0;

struct BrewSize
{
    double waterG;   // the water; for RATIO, until the coffee is weighed
    double doseMinG; // the coffee it takes; for RATIO, the first size's
    double doseMaxG;
    bool byRatio;
};

// Size _index (0 to BREW_SIZES - 1; off either end, the nearest) from the
// settings' first size: _waterG of water for _doseMinG to _doseMaxG of coffee.
BrewSize brewSize(int _index, double _waterG, double _doseMinG, double _doseMaxG);

// The water for a brew of _size, given the coffee weighed (_doseG): a size's
// own; RATIO's from the coffee, to whole grams, or its stand-in with none.
double brewWater(const BrewSize &_size, std::optional<double> _doseG);

} // namespace gina
