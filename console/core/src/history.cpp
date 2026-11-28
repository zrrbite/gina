#include "gina/history.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

namespace gina
{

std::string historyHeader()
{
    return "when,profile,dose_g,water_g,seconds\n";
}

std::string formatRecord(const BrewRecord &_r)
{
    std::string profile = _r.profile.empty() ? "free brew" : _r.profile;
    std::replace(profile.begin(), profile.end(), ',', ';');
    char numbers[64];
    std::snprintf(numbers, sizeof numbers, "%.1f,%.1f,%.0f", _r.doseG, _r.waterG,
                  std::floor(_r.seconds));
    return _r.when + "," + profile + "," + numbers + "\n";
}

int countBrews(const std::string &_csv)
{
    int n = 0;
    std::istringstream in(_csv);
    std::string line;
    while (std::getline(in, line))
    {
        if (line.find_first_not_of(" \t\r") == std::string::npos || line.rfind("when,", 0) == 0)
        {
            continue; // blank, or the header
        }
        ++n;
    }
    return n;
}

} // namespace gina
