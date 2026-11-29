#pragma once

/*
 * The owner's pour goal: all the water in by a time on the brew clock (1:45),
 * give or take a margin (5 s). Hitting it earns fireworks.
 *
 * "All the water in" is the moment the water first reaches the brew's full
 * target (within the tolerance), whatever the profile's steps are.
 */

#include <optional>

namespace gina
{

class PourTimer
{
public:
    // A new brew: nothing poured yet.
    void reset();

    // Each reading while the clock runs. True once: at the reading where the
    // water first reaches _targetG within _toleranceG.
    bool update(double _waterG, double _targetG, double _toleranceG, double _elapsed);

    // When the water was all in, on the brew clock.
    std::optional<double> pouredAt() const;

private:
    std::optional<double> pouredAt_;
};

// Whether _pouredAt is within _marginS of _goalS. A goal of 0 or less is off.
bool onTime(double _pouredAt, double _goalS, double _marginS);

// A goal on the brew clock, set for the smallest size, for a brew _factor
// times that size: as much more time as it has more water. Off stays off.
double goalForSize(double _goalS, double _factor);

} // namespace gina
