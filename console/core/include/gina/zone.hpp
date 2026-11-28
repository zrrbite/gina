#pragma once

/*
 * The colour of the brew screen: under, on or over the target.
 */

namespace gina
{

enum class Zone
{
    Under, // yellow: keep pouring
    On,    // green: within the tolerance either side of the target
    Over   // red: past it
};

Zone zoneFor(double _water, double _target, double _toleranceG);

} // namespace gina
