#include "gina/calibration.hpp"

#include <cmath>
#include <cstdio>

namespace gina
{

uint32_t factorFor(double _netCounts, double _knownG)
{
    if (_netCounts <= 0.0 || _knownG <= 0.0)
    {
        return 0;
    }
    return static_cast<uint32_t>(std::lround(_netCounts * 1000.0 / _knownG));
}

double errorPercent(double _measuredG, double _knownG)
{
    if (_knownG <= 0.0)
    {
        return 0.0;
    }
    return (_measuredG - _knownG) * 100.0 / _knownG;
}

std::string checksHeader()
{
    return "when,known_g,measured_g,counts_per_kg,error_pct,action\n";
}

std::string formatCheck(const CheckRecord &_r)
{
    char buf[96];
    std::snprintf(buf, sizeof buf, "%.1f,%.1f,%u,%.2f,", _r.knownG, _r.measuredG, _r.countsPerKg,
                  errorPercent(_r.measuredG, _r.knownG));
    return _r.when + "," + buf + _r.action + "\n";
}

} // namespace gina
