/*
 * What to expect of Gramma, asked of the simulation: prints the tables in
 * README.md. The same every run.
 */

#include "brew.hpp"
#include "world.hpp"

#include <cstdio>
#include <functional>
#include <string>

using namespace sim;

namespace
{

constexpr double SHORT_S = 0.42; // what Linux and Zephyr ask for by default
constexpr double LONG_S = 4.0;

double phoneNet(World &_w)
{
    return cb_see(_w.phone.get(), _w.now()).netG;
}

// Runs to _until, calling _each a hundred times a second.
void run(World &_w, double _until, const std::function<void(double)> &_each)
{
    double next = _w.now();
    while (_w.now() < _until)
    {
        _w.step();
        if (_w.now() >= next)
        {
            next += 0.01;
            _each(_w.now());
        }
    }
}

struct Spread
{
    double lo = 1e9, hi = -1e9, sum = 0.0, squares = 0.0;
    int n = 0;
    void add(double _x)
    {
        lo = std::min(lo, _x);
        hi = std::max(hi, _x);
        sum += _x;
        squares += _x * _x;
        ++n;
    }
    double sd() const
    {
        return std::sqrt(std::max(0.0, squares / n - (sum / n) * (sum / n)));
    }
};

void rest()
{
    std::printf("\nAt rest, 300 g for 10 minutes, cell not warming\n");
    for (const auto &[name, cell] :
         {std::pair{"CP 5-3P1", goodCell()}, {"hobby cell", hobbyCell()}})
    {
        World w(cell, LONG_S, 11);
        run(w, 20.0, [&](double) {});
        w.pi.tare();
        w.gramma.load(300.0);
        run(w, 25.0, [&](double) {});
        Spread s;
        const double first = w.pi.session().net();
        run(w, 85.0, [&](double) { s.add(w.pi.session().net()); });
        run(w, 625.0, [&](double) {});
        std::printf(
            "  %-10s one minute: rms %.3f g, from %.2f to %.2f; after 10 min moved %+.2f g\n", name,
            s.sd(), s.lo, s.hi, w.pi.session().net() - first);
    }
}

void warmth()
{
    std::printf("\nThe cell warms, nothing else changes (worst case of the datasheet)\n");
    for (const double c : {1.0, 3.0, 5.0, 10.0})
    {
        World w(goodCell(), LONG_S, 12);
        run(w, 5.0, [&](double) {});
        const double before = w.pi.session().net();
        w.gramma.warmer(c);
        run(w, 10.0, [&](double) {});
        std::printf("  %4.0f degrees: %+.2f g\n", c, w.pi.session().net() - before);
    }
}

void lateness()
{
    std::printf("\nHow far behind the water, pouring 5 g a second\n");
    World w(goodCell(), LONG_S, 13);
    w.gramma.load(600.0);
    run(w, 5.0, [&](double) {});
    Spread sent, pi, phone;
    run(w, 25.0,
        [&](double _t)
        {
            const double poured = 5.0 * (_t - 5.0);
            w.gramma.load(600.0 + poured);
            w.gramma.splash(SPLASH_G);
            if (_t > 8.0)
            {
                const auto &b = w.last->bytes;
                const auto mg = static_cast<int32_t>(b[9] | b[10] << 8 | b[11] << 16 |
                                                     static_cast<uint32_t>(b[12]) << 24);
                sent.add(poured - (mg * 1e-3 - 600.0));
                pi.add(poured - w.pi.session().net());
                phone.add(poured - phoneNet(w));
            }
        });
    for (const auto &[name, s] :
         {std::pair{"in her message", sent}, {"on the KitchenPi", pi}, {"on the phone", phone}})
    {
        std::printf("  %-17s %.1f g, %.2f s\n", name, s.sum / s.n, s.sum / s.n / 5.0);
    }
}

void gaps()
{
    std::printf("\nThe signal is blocked during the pour: how long until the weight moves again\n");
    std::printf("  blocked   KitchenPi 0.42 s / 4 s    phone 0.42 s / 4 s\n");
    for (const double block : {0.3, 0.6, 1.0, 3.0, 6.0})
    {
        double out[2][2] = {};
        int i = 0;
        for (const double timeout : {SHORT_S, LONG_S})
        {
            World w(goodCell(), timeout, 14);
            w.gramma.load(600.0);
            run(w, 10.0, [&](double) {});
            double still[2] = {10.0, 10.0}, last[2] = {}, longest[2] = {};
            run(w, 40.0,
                [&](double _t)
                {
                    w.gramma.load(600.0 + 5.0 * (_t - 10.0));
                    w.piRadio.blocked(_t >= 12.0 && _t < 12.0 + block);
                    w.phoneRadio.blocked(_t >= 12.0 && _t < 12.0 + block);
                    const double see[2] = {w.pi.session().net(), phoneNet(w)};
                    for (int k = 0; k < 2; ++k)
                    {
                        if (see[k] != last[k])
                        {
                            longest[k] = std::max(longest[k], _t - still[k]);
                            still[k] = _t;
                            last[k] = see[k];
                        }
                    }
                });
            out[0][i] = longest[0];
            out[1][i++] = longest[1];
        }
        std::printf("  %4.1f s    %4.1f s / %4.1f s           %4.1f s / %4.1f s\n", block,
                    out[0][0], out[0][1], out[1][0], out[1][1]);
    }
}

void poor()
{
    std::printf("\nA poor signal through a whole brew (20 brews each)\n");
    std::printf("  lost     disconnections a brew, KitchenPi: 0.42 s / 4 s\n");
    for (const double loss : {0.1, 0.3, 0.5, 0.7})
    {
        double n[2] = {};
        for (int i = 0; i < 2; ++i)
        {
            for (uint32_t seed = 0; seed < 20; ++seed)
            {
                Radio r(piLink(i == 0 ? SHORT_S : LONG_S), 100 + seed);
                r.loss(loss);
                r.until(150.0);
                n[i] += r.losses() / 20.0;
            }
        }
        std::printf("  %3.0f %%    %.1f / %.1f\n", loss * 100, n[0], n[1]);
    }
}

void brews()
{
    std::printf("\nA whole 250 g brew, %s\n", "both connected at once (first water 22.0 s)");
    struct Case
    {
        const char *name;
        Cell cell;
        double warmC; // by the end
        double tareAt;
    };
    for (const Case &c : {Case{"good cell", goodCell(), 0.0, 0.0},
                          Case{"good cell, 5 degrees warmer by the end", goodCell(), 5.0, 0.0},
                          Case{"hobby cell, 5 degrees warmer by the end", hobbyCell(), 5.0, 0.0},
                          Case{"good cell, a phone tares her at 60 s", goodCell(), 0.0, 60.0}})
    {
        World w(c.cell, LONG_S, 15);
        w.gramma.load(JUG_G);
        double piStart = 0.0, phoneStart = 0.0, apart = 0.0;
        bool zeroed = false, tared = false;
        run(w, 160.0,
            [&](double _t)
            {
                if (!zeroed && _t > 5.0) // the jug has stopped ringing
                {
                    zeroed = true;
                    w.pi.tare();
                    cb_tare(w.phone.get(), _t);
                }
                w.gramma.load(brewG(_t));
                w.gramma.splash(pouring(_t) ? SPLASH_G : 0.0);
                w.gramma.warmer(c.warmC * _t / 160.0);
                if (c.tareAt > 0.0 && _t > c.tareAt && !tared)
                {
                    tared = true;
                    w.gramma.tare();
                }
                const cb_look p = cb_see(w.phone.get(), _t);
                if (piStart == 0.0 && w.pi.session().phase() == gina::Phase::Brewing)
                {
                    piStart = _t;
                }
                if (phoneStart == 0.0 && p.phase == CB_BREWING)
                {
                    phoneStart = _t;
                }
                apart = std::max(apart, std::fabs(p.netG - w.pi.session().net()));
            });
        const cb_look p = cb_see(w.phone.get(), w.now());
        std::printf(
            "  %s\n    KitchenPi: coffee %.2f, water %.1f, clock from %.1f s, all in at %.1f"
            "\n    phone:     coffee %.2f, water %.1f, clock from %.1f s, all in at %.1f; "
            "never more than %.1f g apart\n",
            c.name, w.pi.session().dose().value_or(-1), w.pi.session().water(), piStart,
            w.pi.pour().pouredAt().value_or(-1), p.doseG, p.waterG, phoneStart, p.pouredS, apart);
    }
}

} // namespace

int main()
{
    std::printf("Truth in the brews: %.1f g of coffee, %.1f g of water, in %.1f s\n", COFFEE_G,
                WATER_G, LAST_WATER_S - FIRST_WATER_S);
    rest();
    warmth();
    lateness();
    gaps();
    poor();
    brews();
}
