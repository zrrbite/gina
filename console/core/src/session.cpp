#include "gina/session.hpp"

#include "gina/decode.hpp"

#include <algorithm>
#include <cmath>

namespace gina
{

namespace
{
constexpr double EPS = 1e-9;
} // namespace

namespace
{
PourConfig pourConfig(const SessionConfig &_c)
{
    PourConfig p;
    p.startG = _c.startThresholdG;
    p.pourG = _c.pourG;
    p.steadyBandG = _c.steadyBandG;
    p.steadySeconds = _c.steadySeconds;
    return p;
}
} // namespace

Session::Session(const SessionConfig &_config)
    : config_(_config), countsPerKg_(DEFAULT_COUNTS_PER_KG), pourWatch_(pourConfig(_config))
{
}

void Session::setConfig(const SessionConfig &_config)
{
    config_ = _config;
    pourWatch_ = PourDetector(pourConfig(_config));
    if (hasReading_)
    {
        pourWatch_.reset(lastTime_, net(), lastRaw_); // from here, with the new settings
    }
}

const SessionConfig &Session::config() const
{
    return config_;
}

void Session::setCountsPerKg(uint32_t _countsPerKg)
{
    if (_countsPerKg > 0)
    {
        countsPerKg_ = _countsPerKg;
    }
}

uint32_t Session::countsPerKg() const
{
    return countsPerKg_;
}

double Session::grams(uint32_t _raw) const
{
    return countsToGrams(static_cast<double>(_raw) - static_cast<double>(zeroRaw_), countsPerKg_);
}

void Session::update(uint32_t _raw, double _now)
{
    lastRaw_ = _raw;
    lastTime_ = _now;
    hasReading_ = true;
    if (weighing_)
    {
        // SCALE: the weight, and nothing made of it. The first reading is
        // still the zero.
        if (phase_ == Phase::WaitingForZero)
        {
            zeroRaw_ = _raw;
            phase_ = Phase::WaitingForDose;
        }
        return;
    }

    switch (phase_)
    {
    case Phase::WaitingForZero:
        zeroRaw_ = _raw;
        recent_.clear();
        phase_ = Phase::WaitingForDose;
        pourWatch_.reset(_now, 0.0, _raw);
        break;

    case Phase::WaitingForDose:
    {
        // Only a dose in range locks by itself. Anything else steady -- the
        // filter put on after the tare, a first scoop, a test weight -- would
        // become the dose, and whatever followed it would count as water and
        // start the clock. Outside the range, the dose locks only by hand.
        const double n = net();
        const bool still = steady(_now);
        const bool inRange = n >= config_.doseMinG - EPS && n <= config_.doseMaxG + EPS;
        if (still && inRange && n >= config_.minDoseG)
        {
            dose_ = n;
            recent_.clear();
            phase_ = Phase::Ready;
        }
        if (phase_ == Phase::WaitingForDose)
        {
            watchForPour(_now, _raw);
        }
        break;
    }

    case Phase::Ready:
        if (config_.autoStart && water() > config_.startThresholdG)
        {
            // The first water, or more coffee: the clock starts now, and
            // goes back to waiting if the weight settles short of a pour.
            remember();
            startTime_ = _now;
            phase_ = Phase::Brewing;
            unsure_ = true;
            recent_.clear();
            steady(_now);
        }
        else if (steady(_now) && std::fabs(water()) > config_.steadyBandG + EPS &&
                 std::fabs(water()) <= config_.startThresholdG + EPS)
        {
            relock(); // a little more coffee, still now
        }
        break;

    case Phase::Brewing:
        if (unsure_ && water() > config_.pourG)
        {
            unsure_ = false; // past any spoonful: a pour
            recent_.clear();
        }
        else if (unsure_ && steady(_now))
        {
            // Still, short of a pour: it was coffee, or a hand on the
            // dripper. Back to waiting for the water.
            relock();
            startTime_ = 0.0;
            unsure_ = false;
            before_.reset();
            phase_ = Phase::Ready;
        }
        else if (!unsure_ && before_)
        {
            wentBack(_now);
        }
        break;

    case Phase::Done:
        watchForPour(_now, _raw);
        break;
    }
}

void Session::remember()
{
    before_ = Before{phase_, zeroRaw_, dose_, startTime_, stopTime_, abandoned_, startedByPour_};
    calledOff_ = false;
}

// A clock that started by itself, and the weight still again where it rose
// from: a hand, and it's gone. The brew is called off. So it is over an empty
// scale when what was taken for the coffee is gone too; not when that was
// heavier than coffee, for a carafe lifted to swirl it leaves the same zero.
void Session::wentBack(double _now)
{
    if (_now - startTime_ > config_.callOffS)
    {
        before_.reset(); // a brew by now
        return;
    }
    if (!steady(_now))
    {
        return;
    }
    const bool level = std::fabs(water()) <= config_.startThresholdG + EPS;
    const bool empty =
        dose_ && *dose_ <= config_.coffeeMaxG && std::fabs(net()) <= config_.startThresholdG + EPS;
    if (!level && !empty)
    {
        return;
    }
    phase_ = before_->phase;
    zeroRaw_ = before_->zeroRaw;
    dose_ = before_->dose;
    startTime_ = before_->startTime;
    stopTime_ = before_->stopTime;
    abandoned_ = before_->abandoned;
    startedByPour_ = before_->startedByPour;
    if (empty && phase_ == Phase::Ready)
    {
        dose_.reset(); // the locked coffee was taken off again
        phase_ = Phase::WaitingForDose;
    }
    before_.reset();
    calledOff_ = true;
    recent_.clear();
    pourWatch_.reset(_now, net(), lastRaw_);
}

// Keeps the reading for the window: whether the weight has stayed within
// steadyBandG for the last steadySeconds. One reading at or before the
// window's start is kept, so the window is known to span the whole period.
bool Session::steady(double _now)
{
    recent_.emplace_back(_now, net());
    const double windowStart = _now - config_.steadySeconds;
    while (recent_.size() > 1 && recent_[1].first <= windowStart + EPS)
    {
        recent_.pop_front();
    }
    if (recent_.front().first > windowStart + EPS)
    {
        return false;
    }
    const auto [lo, hi] =
        std::minmax_element(recent_.begin(), recent_.end(),
                            [](const auto &_a, const auto &_b) { return _a.second < _b.second; });
    return hi->second - lo->second <= config_.steadyBandG + EPS;
}

// What sits still on the scale now is the coffee: the dose, or, with the
// coffee zeroed in, the zero. Not when it went down past the threshold:
// something was taken off, and the coffee can't have been.
void Session::relock()
{
    recent_.clear();
    if (water() < -config_.startThresholdG - EPS)
    {
        return;
    }
    if (!dose_)
    {
        zeroRaw_ = lastRaw_;
    }
    else if (net() >= config_.minDoseG - EPS)
    {
        dose_ = net();
    }
}

// Space forgotten: water going in starts the brew by itself, from its first
// gram. Coffee that sat still before the pour is the dose; if the scale was
// zeroed with the coffee on, or this is the next brew after one, it zeroes at
// the level the pour rose from, with no dose.
void Session::watchForPour(double _now, uint32_t _raw)
{
    const auto p = pourWatch_.update(_now, net(), _raw);
    if (!p || !config_.autoStart)
    {
        return;
    }
    remember();
    if (phase_ == Phase::WaitingForDose && p->levelG >= config_.minDoseG)
    {
        dose_ = p->levelG;
    }
    else
    {
        zeroRaw_ = p->levelRaw;
        dose_.reset();
    }
    recent_.clear();
    abandoned_ = false;
    unsure_ = false;
    startTime_ = p->t;
    stopTime_ = 0.0;
    startedByPour_ = true;
    phase_ = Phase::Brewing;
}

void Session::tare()
{
    before_.reset();
    abandoned_ = false;
    unsure_ = false;
    startedByPour_ = false;
    dose_.reset();
    recent_.clear();
    startTime_ = 0.0;
    stopTime_ = 0.0;
    if (!hasReading_)
    {
        phase_ = Phase::WaitingForZero;
        return;
    }
    zeroRaw_ = lastRaw_;
    pourWatch_.reset(lastTime_, 0.0, lastRaw_);
    phase_ = Phase::WaitingForDose;
}

bool Session::lockDose()
{
    // An empty scale is not a dose: lock 0 g and any weight at all starts the
    // clock. Nor is anything on SCALE.
    if (hasReading_ && !weighing_ && phase_ == Phase::WaitingForDose && net() >= config_.minDoseG)
    {
        dose_ = net();
        recent_.clear();
        phase_ = Phase::Ready;
        return true;
    }
    return false;
}

BrewStart Session::brew()
{
    if (!hasReading_ || weighing_)
    {
        return BrewStart::NotNow; // on SCALE the weight is no brew's
    }
    switch (phase_)
    {
    case Phase::WaitingForDose:
        if (lockDose())
        {
            return BrewStart::DoseLocked;
        }
        break; // nothing weighed: the coffee went on before the zero
    case Phase::Done:
        break; // the next brew, from whatever is on the scale now
    case Phase::WaitingForZero:
    case Phase::Ready:
    case Phase::Brewing:
        return BrewStart::NotNow;
    }
    tare();
    phase_ = Phase::Ready; // no dose: the water counts from this zero
    return BrewStart::DoseUnknown;
}

bool Session::unlock()
{
    if (phase_ != Phase::Ready)
    {
        return false;
    }
    dose_.reset();
    recent_.clear();
    startTime_ = stopTime_ = 0.0;
    abandoned_ = false;
    pourWatch_.reset(lastTime_, net(), lastRaw_);
    phase_ = Phase::WaitingForDose;
    return true;
}

void Session::start(double _now)
{
    if (phase_ == Phase::WaitingForDose || phase_ == Phase::Ready)
    {
        startTime_ = _now;
        startedByPour_ = false;
        unsure_ = false;
        before_.reset();
        weighing_ = false; // a brew asked for by hand: SCALE is over
        phase_ = Phase::Brewing;
    }
}

void Session::stop(double _now)
{
    if (phase_ == Phase::Brewing)
    {
        stopTime_ = _now;
        unsure_ = false;
        before_.reset();
        phase_ = Phase::Done;
        pourWatch_.reset(_now, net(), lastRaw_); // the next brew may start with a pour
    }
}

void Session::abandon(double _now)
{
    if (phase_ == Phase::Brewing)
    {
        stop(_now);
        abandoned_ = true;
    }
    else if (phase_ == Phase::Ready)
    {
        startTime_ = stopTime_ = 0.0; // no clock ever ran
        phase_ = Phase::Done;
        abandoned_ = true;
        pourWatch_.reset(_now, net(), lastRaw_);
    }
}

bool Session::abandoned() const
{
    return abandoned_;
}

bool Session::startedByPour() const
{
    return startedByPour_;
}

bool Session::startedByItself() const
{
    return phase_ == Phase::Brewing && before_.has_value();
}

bool Session::calledOff() const
{
    return calledOff_;
}

bool Session::weigh()
{
    if (phase_ == Phase::Brewing)
    {
        return false;
    }
    weighing_ = true;
    dose_.reset();
    recent_.clear();
    startTime_ = 0.0;
    stopTime_ = 0.0;
    abandoned_ = false;
    unsure_ = false;
    startedByPour_ = false;
    if (phase_ != Phase::WaitingForZero)
    {
        phase_ = Phase::WaitingForDose;
    }
    return true;
}

void Session::stopWeighing(double _now)
{
    weighing_ = false;
    recent_.clear();
    if (hasReading_)
    {
        pourWatch_.reset(_now, net(), lastRaw_);
    }
}

bool Session::weighing() const
{
    return weighing_;
}

Phase Session::phase() const
{
    return phase_;
}

bool Session::hasReading() const
{
    return hasReading_;
}

double Session::netCounts() const
{
    return hasReading_ ? static_cast<double>(lastRaw_) - static_cast<double>(zeroRaw_) : 0.0;
}

double Session::net() const
{
    return hasReading_ ? grams(lastRaw_) : 0.0;
}

std::optional<double> Session::dose() const
{
    return dose_;
}

bool Session::doseInRange() const
{
    return dose_ && *dose_ >= config_.doseMinG - EPS && *dose_ <= config_.doseMaxG + EPS;
}

double Session::water() const
{
    return net() - dose_.value_or(0.0);
}

double Session::elapsed(double _now) const
{
    switch (phase_)
    {
    case Phase::Brewing:
        return std::max(0.0, _now - startTime_);
    case Phase::Done:
        return std::max(0.0, stopTime_ - startTime_);
    default:
        return 0.0;
    }
}

} // namespace gina
