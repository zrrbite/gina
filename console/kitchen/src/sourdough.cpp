#include "kitchen/sourdough.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace kitchen
{

namespace
{

int share(int _flourG, int _pct)
{
    return static_cast<int>(std::lround(_flourG * _pct / 100.0));
}

// The file's words for a step, lower case as the settings' are.
const char *fileWord(BakeStep _s)
{
    switch (_s)
    {
    case BakeStep::Preferment:
        return "preferment";
    case BakeStep::FirstStretch:
        return "first stretch";
    case BakeStep::CoilFold:
        return "coil fold";
    case BakeStep::ColdRetard:
        return "cold retard";
    }
    return "none";
}

// A whole number of at most _digits digits, nothing else.
std::optional<long long> wholeNumber(const std::string &_s, std::size_t _digits)
{
    if (_s.empty() || _s.size() > _digits ||
        !std::all_of(_s.begin(), _s.end(), [](char _c) { return _c >= '0' && _c <= '9'; }))
    {
        return std::nullopt;
    }
    return std::stoll(_s);
}

} // namespace

Amounts amounts(int _flourG, int _waterPct)
{
    return {share(_flourG, _waterPct), share(_flourG, SOURDOUGH_PCT), share(_flourG, SALT_PCT)};
}

std::vector<Part> amountsParts(int _flourG, int _waterPct)
{
    const Amounts a = amounts(_flourG, _waterPct);
    return {{std::to_string(_flourG), "flour"},
            {std::to_string(a.waterG), "water"},
            {std::to_string(a.sourdoughG), "sourdough"},
            {std::to_string(a.saltG), "salt"}};
}

std::string amountsLine(int _flourG, int _waterPct)
{
    return partsLine(amountsParts(_flourG, _waterPct));
}

int adjustFlour(int _g, int _dir)
{
    int g = _g;
    if (_dir > 0)
    {
        g = (_g / FLOUR_STEP_G + 1) * FLOUR_STEP_G;
    }
    else if (_dir < 0)
    {
        g = ((_g + FLOUR_STEP_G - 1) / FLOUR_STEP_G - 1) * FLOUR_STEP_G;
    }
    return std::clamp(g, FLOUR_MIN_G, FLOUR_MAX_G);
}

int adjustWater(int _pct, int _dir)
{
    return std::clamp(_pct + (_dir > 0 ? 1 : _dir < 0 ? -1 : 0), WATER_MIN_PCT, WATER_MAX_PCT);
}

std::optional<int> parseAmount(const std::string &_text, const std::string &_unit, int _min,
                               int _max)
{
    std::string digits = _text;
    if (!_unit.empty() && digits.size() > _unit.size() &&
        digits.compare(digits.size() - _unit.size(), _unit.size(), _unit) == 0)
    {
        digits.resize(digits.size() - _unit.size());
    }
    const std::optional<long long> n = wholeNumber(digits, 6);
    if (!n || *n < _min || *n > _max)
    {
        return std::nullopt;
    }
    return static_cast<int>(*n);
}

std::string stepName(BakeStep _s)
{
    switch (_s)
    {
    case BakeStep::Preferment:
        return "PREFERMENT";
    case BakeStep::FirstStretch:
        return "FIRST STRETCH";
    case BakeStep::CoilFold:
        return "COIL FOLD";
    case BakeStep::ColdRetard:
        return "COLD RETARD";
    }
    return "";
}

int stepMinutes(BakeStep _s)
{
    switch (_s)
    {
    case BakeStep::Preferment:
        return 20;
    case BakeStep::FirstStretch:
        return 30;
    case BakeStep::CoilFold:
        return 60;
    case BakeStep::ColdRetard:
        return 0;
    }
    return 0;
}

BakeStep stepAfter(BakeStep _s)
{
    switch (_s)
    {
    case BakeStep::Preferment:
        return BakeStep::FirstStretch;
    case BakeStep::FirstStretch:
    case BakeStep::CoilFold:
        return BakeStep::CoilFold;
    case BakeStep::ColdRetard:
        return BakeStep::ColdRetard;
    }
    return _s;
}

std::optional<BakeStep> bakeStepOf(const std::string &_title)
{
    if (_title == stepName(BakeStep::Preferment))
    {
        return BakeStep::Preferment;
    }
    if (_title == stepName(BakeStep::FirstStretch))
    {
        return BakeStep::FirstStretch;
    }
    const std::string fold = stepName(BakeStep::CoilFold) + " ";
    if (_title.rfind(fold, 0) == 0 && wholeNumber(_title.substr(fold.size()), 4))
    {
        return BakeStep::CoilFold;
    }
    return std::nullopt;
}

bool isBread(const std::string &_title)
{
    const std::string fold = "BREAD FOLD ";
    return bakeStepOf(_title) || _title == "BREAD PREFERMENT" || _title == "BREAD STRETCH" ||
           (_title.size() > fold.size() && _title.compare(0, fold.size(), fold) == 0);
}

std::optional<std::size_t> bakeTimer(const std::vector<Timer> &_timers)
{
    for (std::size_t i = 0; i < _timers.size(); ++i)
    {
        if (bakeStepOf(_timers[i].step))
        {
            return i;
        }
    }
    return std::nullopt;
}

std::string startStep(Bake &_b, BakeStep _step, double _now)
{
    _b.next = _step;
    _b.lastAt = _now;
    if (_step == BakeStep::CoilFold)
    {
        ++_b.folds;
        return stepName(_step) + " " + std::to_string(_b.folds);
    }
    return stepName(_step);
}

void stepEnded(Bake &_b, BakeStep _step, double _at)
{
    _b.next = stepAfter(_step);
    _b.lastAt = _at;
}

void stepRemoved(Bake &_b, BakeStep _step, double _now)
{
    if (_step == BakeStep::CoilFold)
    {
        _b.folds = std::max(0, _b.folds - 1);
    }
    _b.lastAt = _now;
}

void endBake(Bake &_b)
{
    _b.folds = 0;
    _b.next.reset();
    _b.lastAt = 0.0;
}

bool expireBake(Bake &_b, bool _running, double _now)
{
    if (!_b.next || _running || _now - _b.lastAt < BAKE_FORGOTTEN_S)
    {
        return false;
    }
    endBake(_b);
    return true;
}

std::string formatBake(const Bake &_b)
{
    std::ostringstream out;
    out << "flour = " << _b.flourG << "\n";
    out << "water = " << _b.waterPct << "\n";
    out << "folds = " << _b.folds << "\n";
    out << "next = " << (_b.next ? fileWord(*_b.next) : "none") << "\n";
    out << "last = " << std::llround(_b.lastAt) << "\n";
    return out.str();
}

Bake parseBake(const std::string &_text)
{
    Bake b;
    std::istringstream in(_text);
    std::string line;
    while (std::getline(in, line))
    {
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos)
        {
            continue;
        }
        const std::string key = trimmed(line.substr(0, eq));
        const std::string value = trimmed(line.substr(eq + 1));
        if (key == "flour")
        {
            b.flourG = parseAmount(value, "", FLOUR_MIN_G, FLOUR_MAX_G).value_or(b.flourG);
        }
        else if (key == "water")
        {
            b.waterPct = parseAmount(value, "", WATER_MIN_PCT, WATER_MAX_PCT).value_or(b.waterPct);
        }
        else if (key == "folds")
        {
            b.folds = static_cast<int>(wholeNumber(value, 4).value_or(b.folds));
        }
        else if (key == "next")
        {
            for (const BakeStep s :
                 {BakeStep::Preferment, BakeStep::FirstStretch, BakeStep::CoilFold})
            {
                if (value == fileWord(s))
                {
                    b.next = s;
                }
            }
        }
        else if (key == "last")
        {
            b.lastAt = static_cast<double>(wholeNumber(value, 12).value_or(0));
        }
    }
    return b;
}

} // namespace kitchen
