/*
 * Will the design work? A thousand Grammas, each with parts as far off as
 * their datasheets allow, brewing in front of the KitchenPi's own code. Then
 * the heat, the midpoint, the battery and the stop screws. Prints the tables
 * in README.md; the same every run, in well under a minute.
 */

#include "brew.hpp"
#include "heat.hpp"
#include "world.hpp"

#include <algorithm>
#include <cstdio>
#include <thread>
#include <vector>

using namespace sim;

namespace
{

constexpr int GRAMMAS = 1000;
constexpr double BREW_S = 145.0;

// The jug's heat over one brew: [0] nothing before it, [1] a brew that began
// 5 minutes earlier, whose heat is still on its way down to the cell.
struct Warmth
{
    std::vector<double> cell, thermistor; // above the start of this brew, each 0.1 s
    double flowW = 0.0;                   // how much the flow through the cell changes
};
Warmth warmth(double _contact, double _headStartS)
{
    Heat h(_contact);
    Warmth out;
    const double hot = FIRST_WATER_S + 8.0;
    const auto steps = [](double _s) { return std::lround(_s / Heat::DT); };
    for (long i = 0; i < steps(_headStartS); ++i)
    {
        h.step(jugC(static_cast<double>(i) * Heat::DT - hot));
    }
    const double cell = h.cell(), felt = h.middle(), flow = h.flowW();
    for (long i = 0; i < steps(BREW_S + 1.0); ++i)
    {
        const double t = static_cast<double>(i) * Heat::DT;
        h.step(_headStartS > 0.0 ? jugC(t + _headStartS - hot) : jugC(t - hot));
        if (i % 5 == 0)
        {
            out.cell.push_back(h.cell() - cell);
            out.thermistor.push_back(h.middle() - felt);
            out.flowW = std::max(out.flowW, std::fabs(h.flowW() - flow));
        }
    }
    return out;
}

struct Result
{
    double dose = 0.0, water = 0.0, worst = 0.0; // grams off; worst: at any still moment
    bool finished = false;
};

// One Gramma, calibrated with 500 g, weighs one brew.
Result brew(uint32_t _seed, double _headStartS, bool _corrects)
{
    std::mt19937 rng(_seed);
    const Unit u = anyUnit(rng, _corrects);
    const Warmth w = warmth(std::uniform_real_distribution<double>(0.5, 2.0)(rng), _headStartS);

    Gramma g(u.cell, _seed + 1, u.board);
    g.calibrate(500.0);
    KitchenPi pi;
    std::vector<Reading> came;
    const double start = g.now() + 5.0;
    double frame = g.now(), t = 0.0;
    bool zeroed = false;
    Result r;
    while ((t = g.now() - start) < BREW_S)
    {
        const double at = std::max(t, 0.0);
        const auto i = static_cast<std::size_t>(at * 10.0);
        g.load(brewG(at));
        g.splash(pouring(at) ? SPLASH_G : 0.0);
        g.warmer(w.cell[i]);
        g.thermistor(w.thermistor[i]);
        if (const auto m = g.step())
        {
            came.push_back(*m);
        }
        if (g.now() < frame)
        {
            continue;
        }
        frame += KitchenPi::FRAME_S;
        pi.frame(g.now(), came);
        came.clear();
        if (!zeroed && t > 0.0)
        {
            zeroed = true;
            pi.tare();
        }
        // Still: nothing has landed for 3 seconds.
        if (t > FIRST_WATER_S && pi.session().phase() == gina::Phase::Brewing &&
            brewG(t) == brewG(t - 3.0))
        {
            const double off = pi.session().water() - (brewG(t) - JUG_G - COFFEE_G);
            r.worst = std::max(r.worst, std::fabs(off));
        }
    }
    r.finished = pi.session().dose().has_value() && pi.pour().pouredAt().has_value();
    r.dose = pi.session().dose().value_or(0.0) - COFFEE_G;
    r.water = pi.session().water() - WATER_G;
    return r;
}

double at(std::vector<double> _v, double _share)
{
    for (double &x : _v)
    {
        x = std::fabs(x);
    }
    std::sort(_v.begin(), _v.end());
    return _v[static_cast<std::size_t>(_share * static_cast<double>(_v.size() - 1))];
}

void thousand()
{
    std::printf("\n%d Grammas, each calibrated with 500 g, one 250 g brew each\n", GRAMMAS);
    std::printf(
        "  grams off:                        coffee       water at the end      worst, still\n"
        "                                    95 %%  worst   95 %%  worst  <=0.1   95 %%  worst"
        "   finished\n");
    struct Case
    {
        const char *name;
        double headStartS;
        bool corrects;
    };
    for (const Case &c :
         {Case{"first brew, no correction", 0.0, false}, Case{"first brew, corrected", 0.0, true},
          Case{"5 min after the last, none", 300.0, false},
          Case{"5 min after the last, corrected", 300.0, true}})
    {
        std::vector<Result> all(GRAMMAS);
        std::vector<std::thread> crew;
        const unsigned hands = std::max(1u, std::thread::hardware_concurrency());
        for (unsigned k = 0; k < hands; ++k)
        {
            crew.emplace_back(
                [&, k]
                {
                    for (std::size_t i = k; i < all.size(); i += hands)
                    {
                        all[i] =
                            brew(static_cast<uint32_t>(7919 * (i + 1)), c.headStartS, c.corrects);
                    }
                });
        }
        for (std::thread &t : crew)
        {
            t.join();
        }
        std::vector<double> dose, water, worst;
        int finished = 0, good = 0;
        for (const Result &r : all)
        {
            dose.push_back(r.dose);
            water.push_back(r.water);
            worst.push_back(r.worst);
            finished += r.finished;
            good += std::fabs(r.water) <= 0.1;
        }
        std::printf("  %-32s  %.2f  %.2f    %.2f  %.2f  %5d   %.2f  %.2f   %d\n", c.name,
                    at(dose, 0.95), at(dose, 1.0), at(water, 0.95), at(water, 1.0), good,
                    at(worst, 0.95), at(worst, 1.0), finished);
    }
}

void heat()
{
    std::printf("\nA jug of hot coffee is left on her: degrees warmer, and grams at the "
                "datasheet's worst\n");
    std::printf("  after    plate   cell   drift   corrected, thermistor mid-cell / at the "
                "cable's end   W through the cell\n");
    Heat h;
    const double g = Gramma::driftGPerC(goodCell());
    for (long i = 0; i <= std::lround(1800 / Heat::DT); ++i)
    {
        const double t = static_cast<double>(i) * Heat::DT;
        h.step(jugC(t));
        for (const double m : {2.0, 5.0, 10.0, 20.0, 30.0})
        {
            if (i == std::lround(m * 60.0 / Heat::DT))
            {
                std::printf("  %2.0f min   %5.1f   %4.1f   %.2f g   %.2f g / %.2f g   %22.1f\n", m,
                            h.plate(), h.cell(), g * h.cell(), g * (h.cell() - 0.8 * h.middle()),
                            g * (h.cell() - 0.8 * h.end()), h.flowW());
            }
        }
    }
    const double first = warmth(1.0, 0.0).flowW, second = warmth(1.0, 300.0).flowW;
    std::printf("  uneven warmth isn't in this. During a brew the flow changes %.1f W, or %.1f W "
                "in a second brew:\n  0.1 g is lost if a watt shifts the cell by more than %.2f g, "
                "or %.2f g\n",
                first, second, 0.1 / first, 0.1 / second);
}

void range()
{
    std::printf("\nHow far up 0.1 g goes, calibrated at one weight, for a cell as bent as its "
                "datasheet allows\n");
    for (const double cal : {500.0, 2000.0})
    {
        std::printf("  at %4.0f g:", cal);
        const auto bow = [](double _g)
        {
            const double on = _g + Gramma::PLATFORM_KG * 1e3;
            const double none = Gramma::PLATFORM_KG * 1e3;
            const auto f = [](double _x) { return 4.0 * 0.023 / 100.0 * _x * (1 - _x / 5000.0); };
            return f(on) - f(none);
        };
        for (const double w : {250.0, 500.0, 1000.0, 2000.0, 4000.0})
        {
            std::printf("   %.0f g: %.2f", w, std::fabs(bow(w) - bow(cal) * w / cal));
        }
        std::printf("\n");
    }
}

void midpoint()
{
    std::printf("\nThe cell's midpoint, by where its extra 59 ohm sits (409 in, 350 out)\n");
    for (const double top : {0.0, 0.25, 0.5, 0.75, 1.0})
    {
        const double v = 3.3 * (175.0 + 59.0 * (1.0 - top)) / 409.0;
        std::printf("  %3.0f %% on the plus side: %.2f V, %s\n", 100.0 * top, v,
                    v < 1.5 || v > 1.8 ? "outside: fit R14 or R15"
                    : v > 1.75         ? "at the edge: fit R14 or R15"
                                       : "fine");
    }
}

void battery()
{
    // mA from the battery: the cell on 3.3 V, the ADS1232 (typical, highest),
    // the radio with two connections (guess).
    const double cell = 3300.0 / 409.0;
    const double usual = cell + 1.4 + 1.5, high = cell + 2.5 + 3.0;
    std::printf("\nThe battery: 1000 mAh, 85 %% of it used. Awake %.0f to %.0f mA\n", usual, high);
    for (const double times : {2.0, 5.0, 10.0})
    {
        // A 4 minute brew, 5 until the phone lets go, 10 until she sleeps.
        const auto days = [&](double _mA, double _sleepMA)
        { return 850.0 / (times * 19.0 / 60.0 * _mA + 24.0 * _sleepMA); };
        std::printf("  used %2.0f times a day: %.0f to %.0f days\n", times, days(high, 0.05),
                    days(usual, 0.01));
    }
    std::printf("  never let go: %.1f to %.1f days\n", 850.0 / high / 24.0, 850.0 / usual / 24.0);
}

void stops()
{
    // The case's own figures: 1.2 mm, and 0.19 left at 5 kg on the worst corner
    // for a cell that bends 0.5 mm. The rest of the 1.01 mm goes with it.
    std::printf("\nThe stop screws, set to 1.2 mm, 5 kg on the worst corner\n");
    for (const double bend : {0.3, 0.4, 0.5, 0.6, 0.7})
    {
        const double low = 1.2 - 1.01 - (bend - 0.5), high = 1.2 - 1.01 * bend / 0.5;
        std::printf("  the cell bends %.1f mm: %+.2f to %+.2f mm left%s\n", bend,
                    std::min(low, high), std::max(low, high),
                    std::min(low, high) < 0.0 ? ", touches" : "");
    }
}

} // namespace

int main()
{
    thousand();
    heat();
    range();
    midpoint();
    battery();
    stops();
}
