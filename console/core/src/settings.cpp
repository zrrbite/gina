#include "gina/settings.hpp"

#include "gina/profile.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <sstream>
#include <utility>

namespace gina
{

namespace
{

// The themes in the order the settings screen's arrows go through them, as
// the file spells them.
constexpr std::pair<Theme, const char *> THEMES[] = {
    {Theme::Seasonal, "seasonal"},
    {Theme::Christmas, "christmas"},
    {Theme::NewYear, "new-year"},
    {Theme::None, "none"},
};

std::string trim(const std::string &_s)
{
    const auto b = _s.find_first_not_of(" \t\r");
    if (b == std::string::npos)
    {
        return std::string();
    }
    const auto e = _s.find_last_not_of(" \t\r");
    return _s.substr(b, e - b + 1);
}

std::string lower(std::string _s)
{
    std::transform(_s.begin(), _s.end(), _s.begin(),
                   [](unsigned char _c) { return static_cast<char>(std::tolower(_c)); });
    return _s;
}

bool parseNumber(const std::string &_text, double &_out)
{
    const std::string t = trim(_text);
    if (t.empty())
    {
        return false;
    }
    char *end = nullptr;
    const double v = std::strtod(t.c_str(), &end);
    if (end == nullptr || *end != '\0' || !std::isfinite(v))
    {
        return false;
    }
    _out = v;
    return true;
}

std::string number(double _v)
{
    std::ostringstream os;
    os << _v;
    return os.str();
}

// A brew-clock time, "m:ss" or plain seconds, more than 0 and at most an hour.
bool parseClock(const std::string &_text, double &_out)
{
    const std::string v = trim(_text);
    double secs = 0;
    double m = 0;
    double sec = 0;
    const auto colon = v.find(':');
    const bool parsed =
        colon == std::string::npos
            ? parseNumber(v, secs)
            : (parseNumber(v.substr(0, colon), m) && parseNumber(v.substr(colon + 1), sec) &&
               m >= 0 && m == std::floor(m) && sec >= 0 && sec < 60);
    if (!parsed)
    {
        return false;
    }
    if (colon != std::string::npos)
    {
        secs = m * 60 + sec;
    }
    if (secs <= 0 || secs > 3600)
    {
        return false;
    }
    _out = secs;
    return true;
}

// How long a pour goal given as one time runs from it.
constexpr double POUR_WINDOW_S = 15.0;

// Two of them, "m:ss-m:ss", the second later than the first.
bool parseWindow(const std::string &_text, double &_from, double &_to)
{
    const auto dash = _text.find('-');
    return dash != std::string::npos && parseClock(_text.substr(0, dash), _from) &&
           parseClock(_text.substr(dash + 1), _to) && _from < _to;
}

std::string clockText(double _s)
{
    const long t = static_cast<long>(std::lround(_s));
    char buf[16];
    std::snprintf(buf, sizeof buf, "%ld:%02ld", t / 60, t % 60);
    return buf;
}

// One key, no cross-checks between keys. setSetting adds the dose-min/max
// check; parseSettings defers it to the end, so a file can raise both.
bool setOne(Settings &_s, const std::string &_key, const std::string &_value, std::string &_error)
{
    const std::string v = trim(_value);
    const std::string lv = lower(v);

    if (_key == "scale" || _key == "scale-name")
    {
        // Any text: an address, an identifier, a name. "none" clears it.
        (_key == "scale" ? _s.scale : _s.scaleName) = lv == "none" ? std::string() : v;
        return true;
    }

    if (_key == "ntfy")
    {
        // In a URL and in curl's arguments, so nothing but what ntfy allows.
        if (lv == "none" || v.empty())
        {
            _s.ntfy.clear();
            return true;
        }
        const bool ok =
            v.size() <= 64 && std::all_of(v.begin(), v.end(),
                                          [](char _c) {
                                              return std::isalnum(static_cast<unsigned char>(_c)) ||
                                                     _c == '-' || _c == '_';
                                          });
        if (!ok)
        {
            _error = "a topic is letters, digits, - and _, up to 64";
            return false;
        }
        _s.ntfy = v;
        return true;
    }

    if (_key == "sonos")
    {
        // Names as the Sonos app gives them, any letters; a line of the file,
        // so nothing that ends one.
        if (lv == "none" || v.empty())
        {
            _s.sonos.clear();
            return true;
        }
        const auto control = [](char _c)
        {
            const auto u = static_cast<unsigned char>(_c);
            return u < 0x20 || u == 0x7f;
        };
        const bool ok = v.size() <= 128 && std::none_of(v.begin(), v.end(), control);
        if (!ok)
        {
            _error = "speakers by name, a comma between, or all; up to 128";
            return false;
        }
        _s.sonos = lv == "all" ? "all" : v;
        return true;
    }

    if (_key == "weather")
    {
        // A town in any letters, or lat,lon; a line of the file, so nothing
        // that ends one.
        if (lv == "none" || v.empty())
        {
            _s.weather.clear();
            return true;
        }
        const auto control = [](char _c)
        {
            const auto u = static_cast<unsigned char>(_c);
            return u < 0x20 || u == 0x7f;
        };
        if (v.size() > 64 || std::any_of(v.begin(), v.end(), control))
        {
            _error = "a town, or lat,lon; up to 64";
            return false;
        }
        _s.weather = v;
        return true;
    }

    if (_key == "proofing")
    {
        if (lv == "none" || v.empty())
        {
            _s.proofing.clear();
            return true;
        }
        // A name or an address, and maybe a port; tools/proofing.py makes
        // the rest of the URL.
        const std::size_t colon = v.find(':');
        const std::string host = v.substr(0, colon);
        const std::string port = colon == std::string::npos ? "8081" : v.substr(colon + 1);
        const auto inName = [](char _c)
        { return std::isalnum(static_cast<unsigned char>(_c)) || _c == '.' || _c == '-'; };
        const auto digit = [](char _c) { return _c >= '0' && _c <= '9'; };
        const bool ok = v.size() <= 64 && !host.empty() && host[0] != '-' && host[0] != '.' &&
                        std::all_of(host.begin(), host.end(), inName) && !port.empty() &&
                        port.size() <= 5 && std::all_of(port.begin(), port.end(), digit) &&
                        std::atoi(port.c_str()) > 0 && std::atoi(port.c_str()) < 65536;
        if (!ok)
        {
            _error = "a computer's name or address, and :port if it isn't 8081; up to 64";
            return false;
        }
        _s.proofing = v;
        return true;
    }

    if (_key == "voice")
    {
        if (lv != "da" && lv != "dk" && lv != "en")
        {
            _error = "da (or dk) or en";
            return false;
        }
        _s.voice = lv == "en" ? "en" : "da"; // dk as a timer says it
        return true;
    }

    if (_key == "theme")
    {
        for (const auto &[t, name] : THEMES)
        {
            if (lv == name)
            {
                _s.theme = t;
                return true;
            }
        }
        _error = "theme is seasonal, christmas, new-year or none";
        return false;
    }

    if (_key == "saver") // before the theme: seasonal, or always the clock
    {
        if (lv == "seasonal" || lv == "clock")
        {
            _s.theme = lv == "seasonal" ? Theme::Seasonal : Theme::None;
            return true;
        }
        _error = "saver is seasonal or clock";
        return false;
    }

    if (_key == "guide")
    {
        if (lv == "on" || lv == "yes" || lv == "true")
        {
            _s.guide = true;
            return true;
        }
        if (lv == "off" || lv == "no" || lv == "false")
        {
            _s.guide = false;
            return true;
        }
        _error = "guide is on or off";
        return false;
    }

    if (_key == "saver-disconnect")
    {
        if (lv == "on" || lv == "yes" || lv == "true")
        {
            _s.saverDisconnect = true;
            return true;
        }
        if (lv == "off" || lv == "no" || lv == "false")
        {
            _s.saverDisconnect = false;
            return true;
        }
        _error = "saver-disconnect is on or off";
        return false;
    }

    if (_key == "auto-start")
    {
        if (lv == "on" || lv == "yes" || lv == "true")
        {
            _s.autoStart = true;
            return true;
        }
        if (lv == "off" || lv == "no" || lv == "false")
        {
            _s.autoStart = false;
            return true;
        }
        _error = "auto-start is on or off";
        return false;
    }

    struct Grams
    {
        const char *key;
        double Settings::*field;
        double lo;
        double hi;
    };
    static const Grams GRAMS[] = {
        {"start-threshold", &Settings::startThresholdG, 0.1, 50.0},
        {"dose-min", &Settings::doseMinG, 0.1, 100.0},
        {"dose-max", &Settings::doseMaxG, 0.1, 100.0},
        {"water", &Settings::waterG, 1.0, 2000.0},
        {"tolerance", &Settings::toleranceG, 0.0, 50.0},
        {"saver-after", &Settings::saverAfterMin, 0.0, 240.0},
        {"sleep-after", &Settings::sleepAfterMin, 0.0, 240.0},
    };
    for (const Grams &g : GRAMS)
    {
        if (_key == g.key)
        {
            double x = 0;
            if (!parseNumber(v, x) || x < g.lo || x > g.hi)
            {
                const char *unit = _key == "sleep-after" || _key == "saver-after" ? " is minutes, "
                                                                                  : " is grams, ";
                _error = _key + unit + number(g.lo) + " to " + number(g.hi);
                return false;
            }
            _s.*g.field = x;
            return true;
        }
    }

    if (_key == "calibration")
    {
        if (lv == "device" || lv.empty())
        {
            _s.countsPerKg = 0;
            return true;
        }
        double x = 0;
        if (!parseNumber(v, x) || x < 1000 || x > 1000000 || x != std::floor(x))
        {
            _error = "calibration is device, or counts per kg (the Gina's own is about 21728)";
            return false;
        }
        _s.countsPerKg = static_cast<uint32_t>(x);
        return true;
    }

    if (_key == "pour-goal")
    {
        if (lv == "off" || lv == "0")
        {
            _s.pour = {};
            return true;
        }
        double from = 0;
        double to = 0;
        if (parseWindow(v, from, to))
        {
            _s.pour = {from, to};
            return true;
        }
        if (parseClock(v, from))
        {
            _s.pour = {from, from + POUR_WINDOW_S};
            return true;
        }
        _error = "pour-goal is a window like 1:45-2:00, or off";
        return false;
    }

    if (_key == "finish-goal")
    {
        if (lv == "off")
        {
            _s.finishFromS = _s.finishToS = 0.0;
            return true;
        }
        double from = 0;
        double to = 0;
        if (parseWindow(v, from, to))
        {
            _s.finishFromS = from;
            _s.finishToS = to;
            return true;
        }
        _error = "finish-goal is a window like 3:00-3:15, or off";
        return false;
    }

    if (_key == "backlight")
    {
        if (lv == "auto" || lv == "none" || (!v.empty() && v[0] == '/'))
        {
            _s.backlight = (lv == "auto" || lv == "none") ? lv : v;
            return true;
        }
        _error = "backlight is auto, none, or a path under /sys/class/backlight";
        return false;
    }

    if (_key == "profile")
    {
        if (lv == "none" || lv.empty())
        {
            _s.profile.clear();
            return true;
        }
        const Profile *p = findProfile(v);
        if (p == nullptr)
        {
            _error = "no profile called " + v;
            return false;
        }
        _s.profile = p->name;
        return true;
    }

    _error = "no setting called " + _key;
    return false;
}

bool doseOrderOk(const Settings &_s, std::string &_error)
{
    if (_s.doseMinG >= _s.doseMaxG)
    {
        _error = "dose-min must be below dose-max";
        return false;
    }
    return true;
}

} // namespace

Theme nextTheme(Theme _t, int _step)
{
    constexpr int N = static_cast<int>(std::size(THEMES));
    int i = 0;
    while (i < N && THEMES[i].first != _t)
    {
        ++i;
    }
    return THEMES[((i + _step) % N + N) % N].first;
}

const std::vector<std::string> &settingKeys()
{
    static const std::vector<std::string> keys = {
        "auto-start",  "start-threshold", "dose-min",   "dose-max",    "water",
        "tolerance",   "calibration",     "profile",    "saver-after", "saver-disconnect",
        "sleep-after", "backlight",       "pour-goal",  "finish-goal", "guide",
        "theme",       "scale",           "scale-name", "ntfy",        "sonos",
        "voice",       "weather",         "proofing",
    };
    return keys;
}

std::string settingValue(const Settings &_s, const std::string &_key)
{
    if (_key == "auto-start")
    {
        return _s.autoStart ? "on" : "off";
    }
    if (_key == "start-threshold")
    {
        return number(_s.startThresholdG);
    }
    if (_key == "dose-min")
    {
        return number(_s.doseMinG);
    }
    if (_key == "dose-max")
    {
        return number(_s.doseMaxG);
    }
    if (_key == "water")
    {
        return number(_s.waterG);
    }
    if (_key == "tolerance")
    {
        return number(_s.toleranceG);
    }
    if (_key == "calibration")
    {
        return _s.countsPerKg == 0 ? "device" : std::to_string(_s.countsPerKg);
    }
    if (_key == "profile")
    {
        return _s.profile.empty() ? "none" : _s.profile;
    }
    if (_key == "saver-after")
    {
        return number(_s.saverAfterMin);
    }
    if (_key == "saver-disconnect")
    {
        return _s.saverDisconnect ? "on" : "off";
    }
    if (_key == "guide")
    {
        return _s.guide ? "on" : "off";
    }
    if (_key == "scale")
    {
        return _s.scale.empty() ? "none" : _s.scale;
    }
    if (_key == "scale-name")
    {
        return _s.scaleName.empty() ? "none" : _s.scaleName;
    }
    if (_key == "ntfy")
    {
        return _s.ntfy.empty() ? "none" : _s.ntfy;
    }
    if (_key == "sonos")
    {
        return _s.sonos.empty() ? "none" : _s.sonos;
    }
    if (_key == "voice")
    {
        return _s.voice;
    }
    if (_key == "weather")
    {
        return _s.weather.empty() ? "none" : _s.weather;
    }
    if (_key == "proofing")
    {
        return _s.proofing.empty() ? "none" : _s.proofing;
    }
    if (_key == "theme")
    {
        for (const auto &[t, name] : THEMES)
        {
            if (t == _s.theme)
            {
                return name;
            }
        }
    }
    if (_key == "sleep-after")
    {
        return number(_s.sleepAfterMin);
    }
    if (_key == "pour-goal")
    {
        if (!_s.pour.on())
        {
            return "off";
        }
        return clockText(_s.pour.fromS) + "-" + clockText(_s.pour.toS);
    }
    if (_key == "finish-goal")
    {
        if (_s.finishFromS <= 0.0 && _s.finishToS <= 0.0)
        {
            return "off";
        }
        return clockText(_s.finishFromS) + "-" + clockText(_s.finishToS);
    }
    if (_key == "backlight")
    {
        return _s.backlight;
    }
    return std::string();
}

bool setSetting(Settings &_s, const std::string &_key, const std::string &_value,
                std::string &_error)
{
    Settings next = _s;
    if (!setOne(next, trim(lower(_key)), _value, _error) || !doseOrderOk(next, _error))
    {
        return false;
    }
    _s = next;
    return true;
}

std::string formatSettings(const Settings &_s)
{
    std::string out = "# gina-console settings. Change them here or with /set <key> <value>.\n";
    for (const std::string &k : settingKeys())
    {
        out += k + " = " + settingValue(_s, k) + "\n";
    }
    return out;
}

Settings parseSettings(const std::string &_text, std::vector<std::string> *_errors)
{
    Settings s;
    std::istringstream in(_text);
    std::string line;
    int n = 0;
    while (std::getline(in, line))
    {
        ++n;
        const auto hash = line.find('#');
        if (hash != std::string::npos)
        {
            line.erase(hash);
        }
        if (trim(line).empty())
        {
            continue;
        }
        const auto eq = line.find('=');
        std::string error;
        if (eq == std::string::npos)
        {
            error = "expected key = value";
        }
        else
        {
            const std::string key = lower(trim(line.substr(0, eq)));
            if (key == "pour-margin") // from before the goal was a window
            {
                continue;
            }
            Settings next = s;
            if (setOne(next, key, line.substr(eq + 1), error))
            {
                s = next;
                continue;
            }
        }
        if (_errors != nullptr)
        {
            _errors->push_back("line " + std::to_string(n) + ": " + error);
        }
    }
    std::string error;
    if (!doseOrderOk(s, error))
    {
        const Settings d;
        s.doseMinG = d.doseMinG;
        s.doseMaxG = d.doseMaxG;
        if (_errors != nullptr)
        {
            _errors->push_back(error + "; using " + number(d.doseMinG) + "-" + number(d.doseMaxG));
        }
    }
    return s;
}

} // namespace gina
