#include "cbrew.h"

#include "gina/battery.hpp"
#include "gina/decode.hpp"
#include "gina/deglitch.hpp"
#include "gina/idle.hpp"
#include "gina/pourgoal.hpp"
#include "gina/recipe.hpp"
#include "gina/scales.hpp"
#include "gina/session.hpp"
#include "gina/settings.hpp"
#include "gina/zone.hpp"

using namespace gina;

struct cb_brew
{
    explicit cb_brew(double _now) : activity(_now) {}

    Session session;
    Deglitch deglitch;
    BatteryLevel battery;
    PourTimer pour;
    Activity activity;
    int size = 0;
};

namespace
{

// The console's own starting sizes and tolerance.
const Settings &defaults()
{
    static const Settings settings;
    return settings;
}

BrewSize sizeAt(int _index)
{
    const Settings &s = defaults();
    return brewSize(_index, s.waterG, s.doseMinG, s.doseMaxG);
}

double target(const cb_brew &_b)
{
    return brewWater(sizeAt(_b.size), _b.session.dose());
}

} // namespace

cb_brew *cb_new(double _now)
{
    auto *b = new cb_brew(_now);
    b->session.setCountsPerKg(DEFAULT_COUNTS_PER_KG);
    cb_choose(b, 0, _now);
    return b;
}

void cb_free(cb_brew *_b)
{
    delete _b;
}

int cb_sizes(void)
{
    return BREW_SIZES;
}

double cb_size_water(int _size)
{
    const BrewSize s = sizeAt(_size);
    return s.byRatio ? 0.0 : s.waterG;
}

void cb_choose(cb_brew *_b, int _size, double _now)
{
    _b->size = _size;
    _b->activity.input(_now);
    const BrewSize size = sizeAt(_size);
    SessionConfig c = _b->session.config();
    c.doseMinG = size.doseMinG;
    c.doseMaxG = size.doseMaxG;
    c.autoStart = true;
    c.startThresholdG = defaults().startThresholdG;
    _b->session.setConfig(c);
}

bool cb_weight(cb_brew *_b, const uint8_t *_data, size_t _n, double _now)
{
    const auto reading = decodeScale(scaleModels().front(), _data, _n);
    if (!reading)
    {
        return false;
    }
    if (const auto raw = _b->deglitch.push(reading->value))
    {
        const Phase before = _b->session.phase();
        _b->session.update(*raw, _now);
        _b->activity.weight(_b->session.net(), _now);
        const bool brewing = _b->session.phase() == Phase::Brewing;
        if (brewing && before != Phase::Brewing)
        {
            _b->pour.reset();
        }
        if (brewing)
        {
            _b->pour.update(_b->session.water(), target(*_b), defaults().toleranceG,
                            _b->session.elapsed(_now));
        }
    }
    return true;
}

bool cb_calibration(cb_brew *_b, const uint8_t *_data, size_t _n)
{
    const auto factor = _n == 4 ? decodeLe(_data, _n) : std::nullopt;
    if (!factor || *factor == 0)
    {
        return false;
    }
    _b->session.setCountsPerKg(*factor);
    return true;
}

void cb_battery(cb_brew *_b, int _percent, bool _read, double _now)
{
    if (_read)
    {
        _b->battery.read(_percent, _now);
    }
    else
    {
        _b->battery.notified(_percent);
    }
}

void cb_lost(cb_brew *_b)
{
    _b->deglitch.reset();
}

void cb_tare(cb_brew *_b, double _now)
{
    _b->activity.input(_now);
    _b->pour.reset();
    _b->session.tare();
}

void cb_coffee_in(cb_brew *_b, double _now)
{
    _b->activity.input(_now);
    if (_b->session.brew() == BrewStart::DoseUnknown)
    {
        _b->pour.reset();
    }
}

void cb_stop(cb_brew *_b, double _now)
{
    _b->activity.input(_now);
    _b->session.stop(_now);
}

cb_look cb_see(cb_brew *_b, double _now)
{
    Session &s = _b->session;
    const double quiet = _b->activity.quietFor(_now);
    if (shouldAbandon(s.phase(), quiet))
    {
        s.abandon(_now);
    }

    cb_look look{};
    switch (s.phase())
    {
    case Phase::WaitingForZero:
        look.phase = CB_NO_READING;
        break;
    case Phase::WaitingForDose:
        look.phase = CB_WEIGHING_COFFEE;
        break;
    case Phase::Ready:
        look.phase = CB_READY;
        break;
    case Phase::Brewing:
        look.phase = CB_BREWING;
        break;
    case Phase::Done:
        look.phase = CB_DONE;
        break;
    }
    const BrewSize size = sizeAt(_b->size);
    look.netG = s.hasReading() ? s.net() : 0.0;
    look.doseG = s.dose().value_or(-1.0);
    look.waterG = s.hasReading() ? s.water() : 0.0;
    look.targetG = target(*_b);
    look.doseMinG = size.doseMinG;
    look.doseMaxG = size.doseMaxG;
    look.elapsedS = s.elapsed(_now);
    look.pouredS = _b->pour.pouredAt().value_or(-1.0);
    const Zone zone = zoneFor(look.waterG, look.targetG, defaults().toleranceG);
    look.zone = zone == Zone::Under ? -1 : zone == Zone::On ? 0 : 1;
    look.battery = _b->battery.percent(_now);
    look.abandoned = s.abandoned();
    look.quietS = quiet;
    return look;
}
