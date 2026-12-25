#include "gina/history.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace gina
{

namespace
{

bool skippable(const std::string &_line)
{
    return _line.find_first_not_of(" \t\r") == std::string::npos || _line.rfind("when,", 0) == 0;
}

std::vector<std::string> fields(const std::string &_line)
{
    std::vector<std::string> out;
    std::string f;
    std::istringstream in(_line);
    while (std::getline(in, f, ','))
    {
        if (!f.empty() && f.back() == '\r')
        {
            f.pop_back();
        }
        out.push_back(f);
    }
    if (!_line.empty() && _line.back() == ',')
    {
        out.emplace_back(); // a trailing empty field
    }
    return out;
}

bool number(const std::string &_s, double &_out)
{
    if (_s.empty())
    {
        return false;
    }
    char *end = nullptr;
    _out = std::strtod(_s.c_str(), &end);
    return end != nullptr && *end == '\0';
}

} // namespace

std::string historyHeader()
{
    return "when,profile,dose_g,water_g,seconds,pour_s,on_time\n";
}

std::string formatRecord(const BrewRecord &_r)
{
    std::string profile = _r.profile.empty() ? "free brew" : _r.profile;
    std::replace(profile.begin(), profile.end(), ',', ';');
    std::string dose;
    if (_r.doseG)
    {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.1f", *_r.doseG);
        dose = buf;
    }
    char water[32];
    std::snprintf(water, sizeof water, "%.1f,", _r.waterG);
    std::string seconds;
    if (_r.seconds >= 0.0)
    {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.0f", std::floor(_r.seconds));
        seconds = buf;
    }
    std::string pour;
    if (_r.pourS)
    {
        char buf[32];
        std::snprintf(buf, sizeof buf, "%.0f", std::floor(*_r.pourS));
        pour = buf;
    }
    const std::string onTime = !_r.onTime ? "" : *_r.onTime ? "yes" : "no";
    return _r.when + "," + profile + "," + dose + "," + water + seconds + "," + pour + "," +
           onTime + "\n";
}

std::vector<BrewRecord> parseHistory(const std::string &_csv)
{
    std::vector<BrewRecord> out;
    std::istringstream in(_csv);
    std::string line;
    while (std::getline(in, line))
    {
        if (skippable(line))
        {
            continue;
        }
        const auto f = fields(line);
        BrewRecord r;
        double dose = 0.0;
        if (f.size() < 5 || !number(f[3], r.waterG))
        {
            continue;
        }
        if (number(f[2], dose))
        {
            r.doseG = dose;
        }
        else if (!f[2].empty())
        {
            continue; // not a number: not a row we wrote
        }
        if (!number(f[4], r.seconds))
        {
            if (!f[4].empty())
            {
                continue; // not a number: not a row we wrote
            }
            r.seconds = -1.0; // counted, but nobody marked its end
        }
        r.when = f[0];
        r.profile = f[1] == "free brew" ? "" : f[1];
        double pour = 0;
        if (f.size() > 5 && number(f[5], pour))
        {
            r.pourS = pour;
        }
        if (f.size() > 6 && (f[6] == "yes" || f[6] == "no"))
        {
            r.onTime = f[6] == "yes";
        }
        out.push_back(r);
    }
    return out;
}

BrewStats brewStats(const std::vector<BrewRecord> &_history, const PourWindow &_goal)
{
    const double aim = (_goal.fromS + _goal.toS) / 2.0;
    BrewStats s;
    int run = 0;
    for (const BrewRecord &r : _history)
    {
        ++s.brews;
        const bool hit = r.onTime.value_or(false);
        if (hit)
        {
            ++s.onTime;
            ++run;
            s.bestStreak = std::max(s.bestStreak, run);
        }
        else
        {
            run = 0;
        }
        if (r.pourS && _goal.on() &&
            (!s.closestS || std::fabs(*r.pourS - aim) < std::fabs(*s.closestS - aim)))
        {
            s.closestS = r.pourS;
        }
    }
    s.streak = run;
    return s;
}

int countBrews(const std::string &_csv)
{
    int n = 0;
    std::istringstream in(_csv);
    std::string line;
    while (std::getline(in, line))
    {
        if (!skippable(line))
        {
            ++n;
        }
    }
    return n;
}

} // namespace gina
