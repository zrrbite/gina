#pragma once

/*
 * The guide ("Wife" mode): the whole routine in plain sentences, for someone
 * who doesn't make coffee. First the cards before the scale matters (boil,
 * weigh the beans, grind, filter, rinse), then one line on the brew screen
 * saying what to do at each moment of the brew.
 */

#include "gina/session.hpp"
#include "gina/zone.hpp"

#include <string>
#include <vector>

namespace gina
{

// The cards before the brew, in order, for a dose of _doseMinG to _doseMaxG.
std::vector<std::string> prepCards(double _doseMinG, double _doseMaxG);

// The first pour, to wet the coffee: a fifth of the water, then a wait.
constexpr double BLOOM_SHARE = 0.2;
constexpr double BLOOM_UNTIL_S = 45.0;

// What to do now, on the brew screen. _autoStart: the clock starts by itself.
std::string guideLine(Phase _phase, double _water, double _target, double _elapsed, Zone _zone,
                      double _doseMinG, double _doseMaxG, bool _autoStart);

} // namespace gina
