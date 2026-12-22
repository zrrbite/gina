#include "kitchen/pizza.hpp"

#include "kitchen/sourdough.hpp"

#include <algorithm>
#include <cmath>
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

Leaven leavenOf(Rising _r)
{
    switch (_r)
    {
    case Rising::Sourdough:
        return {PIZZA_SOURDOUGH, 0};
    case Rising::DryYeast:
        return {0, PIZZA_DRY_YEAST};
    case Rising::Hybrid:
        return {PIZZA_HYBRID_SOURDOUGH, PIZZA_HYBRID_DRY_YEAST};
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

// Tenths of a gram, as "1.1".
std::string tenthsOfAGram(int _dg)
{
    return std::to_string(_dg / 10) + "." + std::to_string(_dg % 10);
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

} // namespace

int doughG(const Pizza &_p)
{
    return _p.balls * _p.ballG;
}

PizzaAmounts pizzaAmounts(const Pizza &_p)
{
    // The dough is the flour and everything that is a share of it: each part
    // is its share of the dough over all the shares together.
    const Leaven leaven = leavenOf(_p.rising);
    const double water = _p.waterPct * 100.0;
    const double all = 10000.0 + water + leaven.sourdough + leaven.dryYeast + PIZZA_SALT;
    const double dough = doughG(_p);
    const auto part = [&](double _share)
    { return static_cast<int>(std::lround(dough * _share / all)); };
    PizzaAmounts a;
    a.flourG = part(10000.0);
    a.waterG = part(water);
    a.sourdoughG = part(leaven.sourdough);
    a.yeastDg = part(leaven.dryYeast * 10.0);
    a.saltG = part(PIZZA_SALT);
    return a;
}

namespace
{

// What the rising puts in: the sourdough, the dry yeast, or both.
std::vector<Part> leavenParts(const Pizza &_p)
{
    const PizzaAmounts a = pizzaAmounts(_p);
    const Leaven leaven = leavenOf(_p.rising);
    std::vector<Part> out;
    if (leaven.sourdough > 0)
    {
        out.push_back({std::to_string(a.sourdoughG), "sourdough"});
    }
    if (leaven.dryYeast > 0)
    {
        out.push_back({tenthsOfAGram(a.yeastDg), "dry yeast"});
    }
    return out;
}

} // namespace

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
    if (dir == 0)
    {
        return;
    }
    switch (_line)
    {
    case 0:
        _p.balls = std::clamp(_p.balls + dir, PIZZA_BALLS_MIN, PIZZA_BALLS_MAX);
        break;
    case 1:
        _p.ballG = std::clamp(stepped(_p.ballG, dir, PIZZA_BALL_STEP_G), PIZZA_BALL_MIN_G,
                              PIZZA_BALL_MAX_G);
        break;
    case 2:
        _p.waterPct = std::clamp(_p.waterPct + dir, PIZZA_WATER_MIN_PCT, PIZZA_WATER_MAX_PCT);
        break;
    case 3:
        // Three of them, round and round.
        _p.rising = static_cast<Rising>((static_cast<int>(_p.rising) + (dir > 0 ? 1 : 2)) % 3);
        break;
    default:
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
    }
    return p;
}

} // namespace kitchen
