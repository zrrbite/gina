/*
 * The World in a browser: page/index.html calls these, and draws both screens
 * itself. The console's own render() needs bullet-ble, which is private, and
 * the page is not.
 */

#include "brew.hpp"
#include "world.hpp"

#include <emscripten.h>
#include <memory>

using namespace sim;

namespace
{

std::unique_ptr<World> world;
double timeoutS = 0.42;
bool byItself = false; // the brew of brew.hpp, from bySince on
double bySince = 0.0;
double jug = JUG_G, coffee = 0.0, water = 0.0, extra = 0.0, flow = 0.0;
double warmTo = 0.0, warm = 0.0;
Unit unit;

double onIt()
{
    return jug + coffee + water + extra;
}

} // namespace

extern "C"
{

    // 0 the typical one, 1 a hobby cell, 2 any one off the pile, calibrated.
    EMSCRIPTEN_KEEPALIVE void w_new(int _which, double _timeoutS, int _seed)
    {
        timeoutS = _timeoutS;
        byItself = false;
        jug = JUG_G;
        coffee = water = extra = flow = warm = 0.0;
        std::mt19937 rng(static_cast<uint32_t>(_seed));
        unit = _which == 2 ? anyUnit(rng, true) : Unit{_which == 1 ? hobbyCell() : goodCell(), {}};
        world =
            std::make_unique<World>(unit.cell, timeoutS, static_cast<uint32_t>(_seed), unit.board);
        if (_which == 2)
        {
            world->gramma.calibrate(500.0);
        }
    }

    EMSCRIPTEN_KEEPALIVE void w_brew(int _on)
    {
        byItself = _on != 0;
        bySince = world->now();
        flow = 0.0;
    }

    // What is on the platform: 0 the jug, 1 the coffee, 2 the water, 3 a weight.
    EMSCRIPTEN_KEEPALIVE void w_put(int _what, double _g)
    {
        (_what == 0 ? jug : _what == 1 ? coffee : _what == 2 ? water : extra) = _g;
    }
    EMSCRIPTEN_KEEPALIVE void w_flow(double _gPerS)
    {
        flow = _gPerS;
    }
    EMSCRIPTEN_KEEPALIVE void w_warm(double _c)
    {
        warmTo = _c;
    }
    EMSCRIPTEN_KEEPALIVE void w_signal(double _loss, int _blocked)
    {
        world->piRadio.loss(_loss);
        world->phoneRadio.loss(_loss);
        world->piRadio.blocked(_blocked != 0);
        world->phoneRadio.blocked(_blocked != 0);
    }
    EMSCRIPTEN_KEEPALIVE void w_timeout(double _s)
    {
        timeoutS = _s;
        world->piRadio.timeout(_s);
        world->phoneRadio.timeout(_s);
    }

    EMSCRIPTEN_KEEPALIVE void w_run(double _s)
    {
        const double end = world->now() + _s;
        while (world->now() < end)
        {
            const double t = world->now() - bySince;
            bool falling = flow > 0.0;
            if (byItself)
            {
                const double rest = brewG(t) - JUG_G;
                coffee = std::min(rest, COFFEE_G);
                water = rest - coffee;
                falling = pouring(t);
            }
            else
            {
                water += flow * Gramma::DT;
            }
            warm += (warmTo - warm) * Gramma::DT / 5.0; // the slider, not physics
            world->gramma.load(onIt());
            world->gramma.splash(falling ? SPLASH_G : 0.0);
            world->gramma.warmer(warm);
            world->gramma.thermistor(warm);
            world->step();
        }
    }

    EMSCRIPTEN_KEEPALIVE void w_press(int _what)
    {
        const double t = world->now();
        cb_brew *b = world->phone.get();
        switch (_what)
        {
        case 0:
            world->pi.space(t);
            break;
        case 1:
            world->pi.tare();
            break;
        case 2:
            cb_coffee_in(b, t);
            break;
        case 3:
            cb_tare(b, t);
            break;
        case 4:
            cb_stop(b, t);
            break;
        case 5: // the phone, paired, tares Gramma herself
            world->gramma.tare();
            break;
        }
    }

    EMSCRIPTEN_KEEPALIVE double w_get(int _i)
    {
        const cb_look p = cb_see(world->phone.get(), world->now());
        const double t = world->now() - bySince;
        switch (_i)
        {
        case 0:
            return world->now();
        case 1:
            return onIt();
        case 2:
            return coffee;
        case 3:
            return water;
        case 4:
            return byItself ? (pouring(t) ? (brewG(t + 0.1) - brewG(t)) * 10.0 : 0.0) : flow;
        case 5:
            return world->pi.session().net();
        case 6:
            return world->piRadio.up();
        case 7:
            return world->phoneRadio.up();
        case 8:
            return world->piRadio.losses() + world->phoneRadio.losses();
        case 9:
            return byItself ? t : -1.0;
        case 10:
            return p.phase;
        case 11:
            return p.netG;
        case 12:
            return p.doseG;
        case 13:
            return p.waterG;
        case 14:
            return p.targetG;
        case 15:
            return p.elapsedS;
        case 16:
            return p.pouredS;
        case 17:
            return p.zone;
        case 18:
            return p.doseMinG;
        case 19:
            return p.doseMaxG;
        case 20:
            return p.pourFromS;
        case 21:
            return p.pourToS;
        case 22:
            return static_cast<int>(world->pi.session().phase());
        case 23:
            return world->pi.session().water();
        case 24:
            return world->pi.session().dose().value_or(-1.0);
        case 25:
            return world->pi.session().elapsed(world->now());
        case 26:
            return world->pi.target();
        case 27:
            return world->pi.pour().pouredAt().value_or(-1.0);
        case 28:
            return unit.cell.mvPerV;
        case 29:
            return unit.board.noise;
        case 30:
            return unit.cell.zeroPctPer10C;
        default: // 100...112: the bytes of her last message
            return world->last ? world->last->bytes[static_cast<std::size_t>(_i - 100)] : -1.0;
        }
    }
}
