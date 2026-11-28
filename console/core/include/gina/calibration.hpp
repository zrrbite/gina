#pragma once

/*
 * Checking the scale against a known weight, and recalibrating from it.
 *
 * The factor is the Gina's counts per kilogram (0x91341523 holds hers). A
 * local factor is kept in the console's settings; the Gina is never written.
 * Every check is logged, so drift shows over time:
 *
 *   when,known_g,measured_g,counts_per_kg,error_pct,action
 *   2026-11-28 17:20,209.0,208.5,21728,-0.24,check
 */

#include <cstdint>
#include <string>

namespace gina
{

// Above this the console suggests recalibrating: about 1 g at 250 g.
constexpr double RECALIBRATE_ABOVE_PCT = 0.5;

// The factor that makes _netCounts read as _knownG, rounded; 0 when either is
// too small to say anything.
uint32_t factorFor(double _netCounts, double _knownG);

// How far a reading is off, in percent of the known weight (negative: light).
double errorPercent(double _measuredG, double _knownG);

struct CheckRecord
{
    std::string when;
    double knownG = 0.0;
    double measuredG = 0.0;
    uint32_t countsPerKg = 0; // in use when measured
    std::string action;       // "check", or "calibrate"
};

std::string checksHeader();
std::string formatCheck(const CheckRecord &_r);

} // namespace gina
