#pragma once

/*
 * The recipe is a ratio, shown as sizes: the size's water for the least
 * coffee in its range (250 g for 15 g, 16.67 to 1; Martin's "7.5 g to
 * 125 g"). The water follows the coffee that actually went in, by that ratio.
 */

#include <optional>

namespace gina
{

// The water for a brew of the size _waterG, whose coffee range is _doseMinG to
// _doseMaxG, given the dose that was weighed: the dose times the ratio
// (_waterG to _doseMinG), to whole grams. A dose nobody weighed gets the
// size's water.
double waterFor(double _waterG, double _doseMinG, double _doseMaxG, std::optional<double> _doseG);

} // namespace gina
