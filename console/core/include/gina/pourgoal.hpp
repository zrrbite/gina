#pragma once

/*
 * The owner's pour goal: all the water in within a window on the brew clock
 * (1:45-2:00), whatever the size of the brew. Hitting it earns fireworks.
 *
 * "All the water in" is the moment the water first reaches the brew's full
 * target (within the tolerance), whatever the profile's steps are -- and
 * stays there. The scale now and then reads kilos too much for most of a
 * second (2026-11-30: 2871 g, seven seconds into a brew), longer than the
 * deglitch filter covers, so one reading at the target proves nothing.
 */

#include <optional>

namespace gina
{

class PourTimer
{
public:
    // A new brew: nothing poured yet.
    void reset();

    // How long the water has to stay at the target before it counts.
    static constexpr double HOLD_S = 1.5;

    // Each reading while the clock runs. True once: when the water has been
    // at _targetG, within _toleranceG, for HOLD_S. The moment it counts from
    // is the one it got there.
    bool update(double _waterG, double _targetG, double _toleranceG, double _elapsed);

    // When the water was all in, on the brew clock.
    std::optional<double> pouredAt() const;

private:
    std::optional<double> pouredAt_;
    std::optional<double> reachedAt_; // at the target since, not yet held
};

// The window to have all the water in, on the brew clock. An end of 0 is off.
struct PourWindow
{
    double fromS = 0.0;
    double toS = 0.0;

    bool on() const
    {
        return toS > 0.0;
    }
};

// Where a pour stands against the window. By the seconds the clock shows: a
// pour done as it says 2:00 is on time for 1:45-2:00.
enum class Pace
{
    Early,
    OnTime,
    Late
};

Pace paceAt(double _elapsedS, const PourWindow &_goal);

// Whether the water was all in within the window; never without one.
bool onTime(double _pouredAt, const PourWindow &_goal);

// A goal on the brew clock, set for the smallest size, for a brew _factor
// times that size: as much more time as it has more water. Off stays off.
double goalForSize(double _goalS, double _factor);

} // namespace gina
