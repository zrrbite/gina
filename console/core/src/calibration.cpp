#include "gina/calibration.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>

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

bool editGrams(std::string &_text, char _key)
{
    if (_key == 0x7f || _key == '\b')
    {
        if (_text.empty())
        {
            return false;
        }
        _text.pop_back();
        return true;
    }
    const auto point = _text.find('.');
    if (_key == '.')
    {
        if (_text.empty() || point != std::string::npos)
        {
            return false;
        }
    }
    else if (_key < '0' || _key > '9')
    {
        return false;
    }
    else if (point != std::string::npos ? _text.size() - point > 1 : _text.size() >= 4)
    {
        return false; // one decimal, and four digits before it
    }
    const std::string next = _text + _key;
    if (std::atof(next.c_str()) > KNOWN_MAX_G)
    {
        return false;
    }
    _text = next;
    return true;
}

double typedGrams(const std::string &_text)
{
    const double g = std::atof(_text.c_str());
    return g >= KNOWN_MIN_G && g <= KNOWN_MAX_G ? g : 0.0;
}

double lastKnownWeight(const std::string &_checksCsv)
{
    // The last line with anything on it.
    auto end = _checksCsv.find_last_not_of("\r\n");
    if (end == std::string::npos)
    {
        return 0.0;
    }
    const auto start = _checksCsv.rfind('\n', end);
    const std::string row =
        _checksCsv.substr(start == std::string::npos ? 0 : start + 1,
                          end - (start == std::string::npos ? 0 : start + 1) + 1);
    const auto comma = row.find(',');
    if (comma == std::string::npos)
    {
        return 0.0;
    }
    const double g = std::atof(row.c_str() + comma + 1);
    return g > 0.0 ? g : 0.0;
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
