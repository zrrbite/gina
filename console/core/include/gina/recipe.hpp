#pragma once

/*
 * The recipe is a size: so much water for a range of coffee (250 g for
 * 15-16 g). People don't always land in the range, so the water follows the
 * coffee that actually went in.
 */

#include <optional>

namespace gina
{

// The water for a brew of the size _waterG, whose coffee range is _doseMinG to
// _doseMaxG, given the dose that was weighed. In the range it is the size's
// water. Outside it, the water stretches in proportion from the nearest edge
// of the range, to whole grams. A dose nobody weighed gets the size's water.
double waterFor(double _waterG, double _doseMinG, double _doseMaxG, std::optional<double> _doseG);

} // namespace gina
