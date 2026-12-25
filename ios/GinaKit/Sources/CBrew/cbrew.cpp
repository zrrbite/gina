#include "cbrew.h"

#include "gina/battery.hpp"
#include "gina/decode.hpp"
#include "gina/deglitch.hpp"
#include "gina/history.hpp"
#include "gina/idle.hpp"
#include "gina/pourgoal.hpp"
#include "gina/profile.hpp"
#include "gina/recipe.hpp"
#include "gina/scales.hpp"
#include "gina/session.hpp"
#include "gina/settings.hpp"
#include "gina/zone.hpp"

#include <cstdio>
#include <optional>
#include <string>

using namespace gina;

struct cb_brew
{
    explicit cb_brew(double _now) : activity(_now) {}

    const ScaleModel *scale = &scaleModels().front(); // the Gina
    Session session;
    Deglitch deglitch;
    BatteryLevel battery;
    PourTimer pour;
    Activity activity;
    ProfileRunner runner;
    std::optional<BrewRecord> finished; // not handed over yet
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

double freeWater(const cb_brew &_b)
{
    return brewWater(sizeAt(_b.size), _b.session.dose());
}

// All of a brew's water; the target on the way there can be a step's.
double allWater(const cb_brew &_b)
{
    return _b.runner.profile() != nullptr ? _b.runner.profile()->waterG : freeWater(_b);
}

void give(const std::string &_text, char *_out, size_t _size)
{
    if (_size > 0)
    {
        std::snprintf(_out, _size, "%s", _text.c_str());
    }
}

const Profile *profileAt(int _index)
{
    const auto &all = builtinProfiles();
    return _index >= 0 && _index < static_cast<int>(all.size())
               ? &all[static_cast<std::size_t>(_index)]
               : nullptr;
}

void applyAmounts(cb_brew &_b)
{
    const BrewSize size = sizeAt(_b.size);
    const Profile *p = _b.runner.profile();
    SessionConfig c = _b.session.config();
    c.doseMinG = p != nullptr ? p->doseMinG : size.doseMinG;
    c.doseMaxG = p != nullptr ? p->doseMaxG : size.doseMaxG;
    c.autoStart = true;
    c.startThresholdG = defaults().startThresholdG;
    _b.session.setConfig(c);
}

// The recipe from its first step, and no water in yet.
void fromTheTop(cb_brew &_b)
{
    _b.runner.reset();
    _b.pour.reset();
}

// What the console's record() keeps. _seconds below 0: nobody marked the end.
void record(cb_brew &_b, double _seconds)
{
    const Settings &s = defaults();
    BrewRecord r;
    r.profile = _b.runner.profile() != nullptr ? _b.runner.profile()->name : "";
    r.doseG = _b.session.dose();
    r.waterG = _b.session.water();
    r.seconds = _seconds;
    r.pourS = _b.pour.pouredAt();
    if (r.pourS && s.pour.on())
    {
        r.onTime = onTime(*r.pourS, s.pour);
    }
    _b.finished = r;
}

void finish(cb_brew &_b, double _now)
{
    _b.session.stop(_now);
    record(_b, _b.session.elapsed(_now));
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
    applyAmounts(*_b);
}

int cb_profiles(void)
{
    return static_cast<int>(builtinProfiles().size());
}

void cb_profile_name(int _profile, char *_out, size_t _size)
{
    const Profile *p = profileAt(_profile);
    give(p != nullptr ? p->name : "", _out, _size);
}

int cb_steps(int _profile)
{
    const Profile *p = profileAt(_profile);
    return p != nullptr ? static_cast<int>(p->steps.size()) : 0;
}

void cb_step(int _profile, int _step, char *_out, size_t _size)
{
    const bool is = _step >= 0 && _step < cb_steps(_profile);
    give(is ? describe(profileAt(_profile)->steps[static_cast<std::size_t>(_step)]) : "", _out,
         _size);
}

void cb_choose_profile(cb_brew *_b, int _profile, double _now)
{
    _b->activity.input(_now);
    _b->runner = ProfileRunner(profileAt(_profile));
    applyAmounts(*_b);
}

void cb_confirm(cb_brew *_b, double _now)
{
    _b->activity.input(_now);
    _b->runner.confirm();
}

bool cb_scale(cb_brew *_b, const char *_weightUuid)
{
    const ScaleModel *m = scaleModelWith({_weightUuid});
    if (m == nullptr)
    {
        return false;
    }
    _b->scale = m;
    if (m->countsPerKg > 0)
    {
        _b->session.setCountsPerKg(m->countsPerKg);
    }
    return true;
}

bool cb_weight(cb_brew *_b, const uint8_t *_data, size_t _n, double _now)
{
    const auto reading = decodeScale(*_b->scale, _data, _n);
    if (!reading)
    {
        return false;
    }
    if (reading->kind == ScaleReading::Kind::Battery)
    {
        _b->battery.read(static_cast<int>(reading->value), _now);
        return true;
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
            if (before == Phase::Done)
            {
                _b->runner.reset(); // poured again, with nothing pressed: a new brew
            }
        }
        if (!brewing && before == Phase::Brewing)
        {
            fromTheTop(*_b); // it wasn't a pour, or there is more coffee to come
        }
        if (brewing)
        {
            _b->pour.update(_b->session.water(), allWater(*_b), defaults().toleranceG,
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
    fromTheTop(*_b);
    _b->session.tare();
}

void cb_coffee_in(cb_brew *_b, double _now)
{
    _b->activity.input(_now);
    const bool wasDone = _b->session.phase() == Phase::Done;
    if (_b->session.brew() == BrewStart::DoseUnknown && wasDone)
    {
        fromTheTop(*_b);
    }
}

void cb_stop(cb_brew *_b, double _now)
{
    _b->activity.input(_now);
    if (_b->session.phase() == Phase::Brewing)
    {
        finish(*_b, _now);
    }
}

cb_look cb_see(cb_brew *_b, double _now)
{
    Session &s = _b->session;
    const double quiet = _b->activity.quietFor(_now);
    if (s.hasReading() && (s.phase() == Phase::Ready || s.phase() == Phase::Brewing))
    {
        const bool running = s.phase() == Phase::Brewing;
        _b->runner.update(s.water(), s.elapsed(_now), running, defaults().toleranceG);
        if (running && _b->runner.done())
        {
            finish(*_b, _now);
        }
    }
    if (shouldAbandon(s.phase(), quiet))
    {
        const bool brewed = s.phase() == Phase::Brewing && _b->pour.pouredAt().has_value();
        s.abandon(_now);
        if (brewed)
        {
            record(*_b, -1.0); // all the water went in: it counts
        }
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
    look.netG = s.hasReading() ? s.net() : 0.0;
    look.doseG = s.dose().value_or(-1.0);
    look.waterG = s.hasReading() ? s.water() : 0.0;
    look.targetG = _b->runner.target(freeWater(*_b));
    look.doseMinG = s.config().doseMinG;
    look.doseMaxG = s.config().doseMaxG;
    look.step = static_cast<int>(_b->runner.index());
    look.waitsForTap = _b->runner.waitingForTap();
    look.elapsedS = s.elapsed(_now);
    look.pouredS = _b->pour.pouredAt().value_or(-1.0);
    if (pourIsTimed(_b->runner.profile()))
    {
        look.pourFromS = defaults().pour.fromS;
        look.pourToS = defaults().pour.toS;
    }
    const Zone zone = zoneFor(look.waterG, look.targetG, defaults().toleranceG);
    look.zone = zone == Zone::Under ? -1 : zone == Zone::On ? 0 : 1;
    look.battery = _b->battery.percent(_now);
    look.abandoned = s.abandoned();
    look.quietS = quiet;
    return look;
}

bool cb_take_record(cb_brew *_b, const char *_when, char *_out, size_t _size)
{
    if (!_b->finished)
    {
        return false;
    }
    _b->finished->when = _when;
    give(formatRecord(*_b->finished), _out, _size);
    _b->finished.reset();
    return true;
}

bool cb_read_record(const char *_line, cb_record *_out)
{
    const auto rows = parseHistory(_line);
    if (rows.size() != 1)
    {
        return false;
    }
    const BrewRecord &r = rows.front();
    *_out = cb_record{};
    give(r.when, _out->when, sizeof _out->when);
    give(r.profile, _out->profile, sizeof _out->profile);
    _out->doseG = r.doseG.value_or(-1.0);
    _out->waterG = r.waterG;
    _out->seconds = r.seconds;
    _out->pouredS = r.pourS.value_or(-1.0);
    _out->onTime = !r.onTime ? -1 : *r.onTime ? 1 : 0;
    return true;
}

void cb_header(char *_out, size_t _size)
{
    give(historyHeader(), _out, _size);
}

cb_stats cb_count(const char *_csv)
{
    const BrewStats s = brewStats(parseHistory(_csv), defaults().pour);
    return {s.brews, s.onTime, s.streak, s.bestStreak, s.closestS.value_or(-1.0)};
}
