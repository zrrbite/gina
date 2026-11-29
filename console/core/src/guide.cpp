#include "gina/guide.hpp"

#include "gina/profile.hpp"

#include <cstdio>

namespace gina
{

namespace
{

std::string grams(double _g)
{
    char buf[32];
    std::snprintf(buf, sizeof buf, "%g", _g);
    return buf;
}

std::string range(double _min, double _max)
{
    return grams(_min) + "-" + grams(_max) + " g";
}

} // namespace

std::vector<std::string> prepCards(double _doseMinG, double _doseMaxG)
{
    return {
        "Boil the water. A full kettle is plenty.",
        "Weigh " + range(_doseMinG, _doseMaxG) + " of coffee beans. Yes, on a scale.",
        "Grind the beans. Medium, like coarse sand.",
        "Put a paper filter in the Gina.",
        "Rinse the filter with hot water, then empty the cup.",
    };
}

std::string guideLine(Phase _phase, double _water, double _target, double _elapsed, Zone _zone,
                      double _doseMinG, double _doseMaxG, bool _autoStart)
{
    switch (_phase)
    {
    case Phase::WaitingForZero:
        break;
    case Phase::WaitingForDose:
        return "Add the ground coffee: " + range(_doseMinG, _doseMaxG) +
               ". The bar shrinks as you go.";
    case Phase::Ready:
        return _autoStart ? "Pour slowly. The clock starts by itself."
                          : "Press Space, then start pouring.";
    case Phase::Brewing:
    {
        if (_zone != Zone::Under)
        {
            return "Stop pouring! Press Enter when it has stopped dripping.";
        }
        const double bloom = _target * BLOOM_SHARE;
        if (_water < bloom - 2.0)
        {
            return "Pour gently to " + grams(bloom) + " g, just to wet the coffee.";
        }
        if (_elapsed < BLOOM_UNTIL_S && _water < bloom + 25.0)
        {
            return "Now wait. Let it bubble until " + clockLabel(BLOOM_UNTIL_S) + ".";
        }
        return "Pour slowly in circles, up to " + grams(_target) + " g.";
    }
    case Phase::Done:
        return "Done. Enjoy your coffee!";
    }
    return std::string();
}

} // namespace gina
