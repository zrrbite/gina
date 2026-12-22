#include "kitchen/pizza.hpp"

#include "kitchen/sourdough.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <sstream>

namespace kitchen
{

namespace
{

// What a rising puts in, as shares of the flour in hundredths of a percent.
struct Leaven
{
    int sourdough = 0;
    int dryYeast = 0;
};

// Each rising has its own.
Leaven leavenOf(const Pizza &_p)
{
    switch (_p.rising)
    {
    case Rising::Sourdough:
        return {_p.sourdoughShare, 0};
    case Rising::DryYeast:
        return {0, _p.dryYeastShare};
    case Rising::Hybrid:
        return {_p.hybridSourdoughShare, _p.hybridDryYeastShare};
    }
    return {};
}

// The file's words for a rising, lower case as the settings' are.
const char *fileWord(Rising _r)
{
    switch (_r)
    {
    case Rising::Sourdough:
        return "sourdough";
    case Rising::DryYeast:
        return "dry yeast";
    case Rising::Hybrid:
        return "hybrid";
    }
    return "sourdough";
}

// The dry yeast's weight: to the hundredth of a gram under a gram ("0.39"),
// so the little a long rise takes never reads 0.0, and to the tenth from
// there ("1.1").
std::string yeastGrams(const PizzaAmounts &_a)
{
    if (_a.yeastCg < 100)
    {
        return std::string("0.") + (_a.yeastCg < 10 ? "0" : "") + std::to_string(_a.yeastCg);
    }
    return std::to_string(_a.yeastDg / 10) + "." + std::to_string(_a.yeastDg % 10);
}

// To the next multiple of _step that way.
int stepped(int _v, int _dir, int _step)
{
    if (_dir > 0)
    {
        return (_v / _step + 1) * _step;
    }
    if (_dir < 0)
    {
        return ((_v + _step - 1) / _step - 1) * _step;
    }
    return _v;
}

// The dry yeast's step: a hundredth of a percent at a time below
// PIZZA_DRY_YEAST_FINE_BELOW, to the next multiple of its step from there.
int yeastStepped(int _v, int _dir)
{
    if (_dir > 0)
    {
        return _v < PIZZA_DRY_YEAST_FINE_BELOW ? _v + 1 : stepped(_v, +1, PIZZA_DRY_YEAST_STEP);
    }
    return _v <= PIZZA_DRY_YEAST_FINE_BELOW ? _v - 1 : stepped(_v, -1, PIZZA_DRY_YEAST_STEP);
}

bool digits(const std::string &_s)
{
    return !_s.empty() &&
           std::all_of(_s.begin(), _s.end(), [](char _c) { return _c >= '0' && _c <= '9'; });
}

// A share as its percent, as the file has it: a whole number, or with one
// or two decimals ("20", "3.0", "0.06"). Empty unless it is that and from
// _min to _max, in hundredths of a percent.
std::optional<int> parseShare(const std::string &_text, int _min, int _max)
{
    const std::size_t dot = _text.find('.');
    const std::string whole = _text.substr(0, dot);
    const std::string part = dot == std::string::npos ? "" : _text.substr(dot + 1);
    if (!digits(whole) || whole.size() > 3 ||
        (dot != std::string::npos && (!digits(part) || part.size() > 2)))
    {
        return std::nullopt;
    }
    const int share = std::stoi(whole) * 100 + (part.empty()       ? 0
                                                : part.size() == 1 ? std::stoi(part) * 10
                                                                   : std::stoi(part));
    if (share < _min || share > _max)
    {
        return std::nullopt;
    }
    return share;
}

// What the rising puts in: the sourdough, the dry yeast, or both.
std::vector<Part> leavenParts(const Pizza &_p)
{
    const PizzaAmounts a = pizzaAmounts(_p);
    const Leaven leaven = leavenOf(_p);
    std::vector<Part> out;
    if (leaven.sourdough > 0)
    {
        out.push_back({std::to_string(a.sourdoughG), "sourdough"});
    }
    if (leaven.dryYeast > 0)
    {
        out.push_back({yeastGrams(a), "dry yeast"});
    }
    return out;
}

} // namespace

std::vector<PizzaLine> pizzaLines(const Pizza &_p)
{
    std::vector<PizzaLine> lines = {PizzaLine::Balls, PizzaLine::Weight, PizzaLine::Water,
                                    PizzaLine::Rising};
    if (_p.rising != Rising::DryYeast)
    {
        lines.push_back(PizzaLine::Sourdough);
    }
    if (_p.rising != Rising::Sourdough)
    {
        lines.push_back(PizzaLine::DryYeast);
    }
    lines.push_back(PizzaLine::Salt);
    return lines;
}

int sourdoughOf(const Pizza &_p)
{
    return leavenOf(_p).sourdough;
}

int dryYeastOf(const Pizza &_p)
{
    return leavenOf(_p).dryYeast;
}

std::string shareText(int _share, int _decimals)
{
    const int needed = _share % 100 == 0 ? 0 : _share % 10 == 0 ? 1 : 2;
    const int decimals = std::max(_decimals, needed);
    std::string out = std::to_string(_share / 100);
    const int part = _share % 100;
    if (decimals == 1)
    {
        out += "." + std::to_string(part / 10);
    }
    else if (decimals >= 2)
    {
        out += std::string(".") + (part < 10 ? "0" : "") + std::to_string(part);
    }
    return out;
}

int doughHydrationPct(const Pizza &_p)
{
    // Liquid sourdough: half of it flour, half water.
    const double own = sourdoughOf(_p) / 2.0;
    return static_cast<int>(std::lround((_p.waterPct * 100.0 + own) / (10000.0 + own) * 100.0));
}

int doughG(const Pizza &_p)
{
    return _p.balls * _p.ballG;
}

PizzaAmounts pizzaAmounts(const Pizza &_p)
{
    // The dough is the flour and everything that is a share of it: each part
    // is its share of the dough over all the shares together.
    const Leaven leaven = leavenOf(_p);
    const double water = _p.waterPct * 100.0;
    const double all = 10000.0 + water + leaven.sourdough + leaven.dryYeast + _p.saltShare;
    const double dough = doughG(_p);
    const auto part = [&](double _share)
    { return static_cast<int>(std::lround(dough * _share / all)); };
    PizzaAmounts a;
    a.flourG = part(10000.0);
    a.waterG = part(water);
    a.sourdoughG = part(leaven.sourdough);
    a.yeastDg = part(leaven.dryYeast * 10.0);
    a.yeastCg = part(leaven.dryYeast * 100.0);
    a.saltG = part(_p.saltShare);
    return a;
}

std::string risingAdds(const Pizza &_p)
{
    return partsLine(leavenParts(_p));
}

std::vector<Part> pizzaParts(const Pizza &_p)
{
    const PizzaAmounts a = pizzaAmounts(_p);
    std::vector<Part> out = {{std::to_string(a.flourG), "flour"},
                             {std::to_string(a.waterG), "water"}};
    for (const Part &part : leavenParts(_p))
    {
        out.push_back(part);
    }
    out.push_back({std::to_string(a.saltG), "salt"});
    return out;
}

std::string pizzaLine(const Pizza &_p)
{
    return partsLine(pizzaParts(_p));
}

std::string risingName(Rising _r)
{
    switch (_r)
    {
    case Rising::Sourdough:
        return "SOURDOUGH";
    case Rising::DryYeast:
        return "DRY YEAST";
    case Rising::Hybrid:
        return "HYBRID";
    }
    return "";
}

void adjustPizza(Pizza &_p, int _line, int _dir)
{
    const int dir = _dir > 0 ? 1 : _dir < 0 ? -1 : 0;
    const std::vector<PizzaLine> lines = pizzaLines(_p);
    if (dir == 0 || _line < 0 || _line >= static_cast<int>(lines.size()))
    {
        return;
    }
    const bool hybrid = _p.rising == Rising::Hybrid;
    switch (lines[static_cast<std::size_t>(_line)])
    {
    case PizzaLine::Balls:
        _p.balls = std::clamp(_p.balls + dir, PIZZA_BALLS_MIN, PIZZA_BALLS_MAX);
        break;
    case PizzaLine::Weight:
        _p.ballG = std::clamp(stepped(_p.ballG, dir, PIZZA_BALL_STEP_G), PIZZA_BALL_MIN_G,
                              PIZZA_BALL_MAX_G);
        break;
    case PizzaLine::Water:
        _p.waterPct = std::clamp(_p.waterPct + dir, PIZZA_WATER_MIN_PCT, PIZZA_WATER_MAX_PCT);
        break;
    case PizzaLine::Rising:
        // Three of them, round and round.
        _p.rising = static_cast<Rising>((static_cast<int>(_p.rising) + (dir > 0 ? 1 : 2)) % 3);
        break;
    case PizzaLine::Sourdough:
    {
        int &share = hybrid ? _p.hybridSourdoughShare : _p.sourdoughShare;
        share = std::clamp(stepped(share, dir, PIZZA_SOURDOUGH_STEP), PIZZA_SOURDOUGH_MIN,
                           PIZZA_SOURDOUGH_MAX);
        break;
    }
    case PizzaLine::DryYeast:
    {
        int &share = hybrid ? _p.hybridDryYeastShare : _p.dryYeastShare;
        share = std::clamp(yeastStepped(share, dir), PIZZA_DRY_YEAST_MIN, PIZZA_DRY_YEAST_MAX);
        break;
    }
    case PizzaLine::Salt:
        _p.saltShare =
            std::clamp(stepped(_p.saltShare, dir, PIZZA_SALT_STEP), PIZZA_SALT_MIN, PIZZA_SALT_MAX);
        break;
    }
}

std::string formatPizza(const Pizza &_p)
{
    std::ostringstream out;
    out << "balls = " << _p.balls << "\n";
    out << "weight = " << _p.ballG << "\n";
    out << "water = " << _p.waterPct << "\n";
    out << "rising = " << fileWord(_p.rising) << "\n";
    out << "salt = " << shareText(_p.saltShare, 1) << "\n";
    out << "sourdough = " << shareText(_p.sourdoughShare, 0) << "\n";
    out << "dry yeast = " << shareText(_p.dryYeastShare, 2) << "\n";
    out << "hybrid sourdough = " << shareText(_p.hybridSourdoughShare, 0) << "\n";
    out << "hybrid dry yeast = " << shareText(_p.hybridDryYeastShare, 2) << "\n";
    return out.str();
}

Pizza parsePizza(const std::string &_text)
{
    Pizza p;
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
        const auto sourdough = [&](int _was)
        { return parseShare(value, PIZZA_SOURDOUGH_MIN, PIZZA_SOURDOUGH_MAX).value_or(_was); };
        const auto dryYeast = [&](int _was)
        { return parseShare(value, PIZZA_DRY_YEAST_MIN, PIZZA_DRY_YEAST_MAX).value_or(_was); };
        if (key == "balls")
        {
            p.balls = parseAmount(value, "", PIZZA_BALLS_MIN, PIZZA_BALLS_MAX).value_or(p.balls);
        }
        else if (key == "weight")
        {
            p.ballG = parseAmount(value, "", PIZZA_BALL_MIN_G, PIZZA_BALL_MAX_G).value_or(p.ballG);
        }
        else if (key == "water")
        {
            p.waterPct = parseAmount(value, "", PIZZA_WATER_MIN_PCT, PIZZA_WATER_MAX_PCT)
                             .value_or(p.waterPct);
        }
        else if (key == "rising")
        {
            for (const Rising r : {Rising::Sourdough, Rising::DryYeast, Rising::Hybrid})
            {
                if (value == fileWord(r))
                {
                    p.rising = r;
                }
            }
        }
        else if (key == "salt")
        {
            p.saltShare = parseShare(value, PIZZA_SALT_MIN, PIZZA_SALT_MAX).value_or(p.saltShare);
        }
        else if (key == "sourdough")
        {
            p.sourdoughShare = sourdough(p.sourdoughShare);
        }
        else if (key == "dry yeast")
        {
            p.dryYeastShare = dryYeast(p.dryYeastShare);
        }
        else if (key == "hybrid sourdough")
        {
            p.hybridSourdoughShare = sourdough(p.hybridSourdoughShare);
        }
        else if (key == "hybrid dry yeast")
        {
            p.hybridDryYeastShare = dryYeast(p.hybridDryYeastShare);
        }
    }
    return p;
}

} // namespace kitchen
