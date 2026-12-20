#include "kitchen/weather.hpp"

#include "kitchen/music.hpp"

#include <cerrno>
#include <cmath>
#include <cstdlib>

namespace kitchen
{

namespace
{

// The whole of _field as a number, or false.
bool number(const std::string &_field, double &_out)
{
    if (_field.empty())
    {
        return false;
    }
    char *end = nullptr;
    errno = 0;
    _out = std::strtod(_field.c_str(), &end);
    return errno == 0 && end == _field.c_str() + _field.size();
}

} // namespace

std::optional<Weather> parseWeather(const std::string &_out)
{
    const std::string line = _out.substr(0, _out.find('\n'));
    const std::size_t a = line.find('\t');
    const std::size_t b = a == std::string::npos ? a : line.find('\t', a + 1);
    if (b == std::string::npos || line.find('\t', b + 1) != std::string::npos)
    {
        return std::nullopt;
    }
    double celsius = 0.0;
    double code = 0.0;
    double day = 0.0;
    if (!number(line.substr(0, a), celsius) || !number(line.substr(a + 1, b - a - 1), code) ||
        !number(line.substr(b + 1), day))
    {
        return std::nullopt;
    }
    if (!std::isfinite(celsius) || std::fabs(celsius) > 70.0 || code != std::floor(code) ||
        code < 0.0 || code > 1000.0 || (day != 0.0 && day != 1.0))
    {
        return std::nullopt;
    }
    return Weather{celsius, static_cast<int>(code), day == 1.0};
}

std::string weatherPlace(const std::string &_out)
{
    const std::size_t nl = _out.find('\n');
    if (nl == std::string::npos)
    {
        return "";
    }
    std::string line = _out.substr(nl + 1, _out.find('\n', nl + 1) - nl - 1);
    for (char &c : line)
    {
        const auto u = static_cast<unsigned char>(c);
        if (u < 0x20 || u == 0x7f)
        {
            c = ' '; // a tab would throw the screen's columns out
        }
    }
    return plainText(line);
}

std::string weatherWords(int _code, bool _day)
{
    switch (_code)
    {
    case 0:
        return _day ? "sunny" : "clear";
    case 1:
        return _day ? "mostly sunny" : "mostly clear";
    case 2:
        return "partly cloudy";
    case 3:
        return "overcast";
    case 45:
        return "fog";
    case 48:
        return "freezing fog";
    case 51:
        return "light drizzle";
    case 53:
    case 55:
        return "drizzle";
    case 56:
    case 57:
        return "freezing drizzle";
    case 61:
        return "light rain";
    case 63:
        return "rain";
    case 65:
        return "heavy rain";
    case 66:
    case 67:
        return "freezing rain";
    case 71:
        return "light snow";
    case 73:
        return "snow";
    case 75:
        return "heavy snow";
    case 77:
        return "snow grains";
    case 80:
    case 81:
        return "showers";
    case 82:
        return "heavy showers";
    case 85:
    case 86:
        return "snow showers";
    case 95:
        return "thunder";
    case 96:
    case 99:
        return "thunder and hail";
    default:
        return "";
    }
}

std::string weatherText(const Weather &_w)
{
    // Half away from zero, and a whole number: -0.4 is 0, never -0.
    const long degrees = std::lround(_w.celsius);
    std::string out = std::to_string(degrees) + "\xC2\xB0"; // °
    const std::string words = weatherWords(_w.code, _w.day);
    if (!words.empty())
    {
        out += " \xC2\xB7 " + words; // ·
    }
    return out;
}

bool WeatherSchedule::due(double _now) const
{
    return !asking_ && _now >= next_;
}

void WeatherSchedule::asked(double _now)
{
    asking_ = true;
    next_ = _now + EVERY_S;
}

void WeatherSchedule::answered(double _now, bool _ok)
{
    asking_ = false;
    if (_ok)
    {
        have_ = true;
        at_ = _now;
        next_ = _now + EVERY_S;
    }
    else
    {
        next_ = _now + RETRY_S;
    }
}

bool WeatherSchedule::fresh(double _now) const
{
    return have_ && _now - at_ < FRESH_S;
}

void WeatherSchedule::reset()
{
    asking_ = false;
    next_ = 0.0;
    have_ = false;
}

} // namespace kitchen
