#include "gina/live.hpp"

#include <algorithm>
#include <cstdio>

namespace gina
{

namespace
{

const char *phaseWord(Phase _phase)
{
    switch (_phase)
    {
    case Phase::WaitingForZero:
        break;
    case Phase::WaitingForDose:
        return "coffee";
    case Phase::Ready:
        return "ready";
    case Phase::Brewing:
        return "brewing";
    case Phase::Done:
        return "done";
    }
    return "none";
}

const char *zoneWord(Zone _zone)
{
    return _zone == Zone::Under ? "under" : _zone == Zone::On ? "on" : "over";
}

void line(std::string &_out, const char *_key, const std::string &_value)
{
    if (!_value.empty())
    {
        std::string value = _value;
        std::replace(value.begin(), value.end(), '\n', ' '); // a line is a value
        _out += std::string(_key) + " " + value + "\n";
    }
}

void line(std::string &_out, const char *_key, double _value)
{
    char b[48];
    std::snprintf(b, sizeof b, "%.1f", _value);
    line(_out, _key, std::string(b));
}

} // namespace

std::string formatLive(const LiveBrew &_b)
{
    std::string out;
    line(out, "phase", std::string(phaseWord(_b.phase)));
    line(out, "netG", _b.netG);
    line(out, "waterG", _b.waterG);
    line(out, "targetG", _b.targetG);
    line(out, "doseMinG", _b.doseMinG);
    line(out, "doseMaxG", _b.doseMaxG);
    if (_b.doseG)
    {
        line(out, "doseG", *_b.doseG);
    }
    line(out, "elapsedS", _b.elapsedS);
    if (_b.pouredS)
    {
        line(out, "pouredS", *_b.pouredS);
    }
    if (_b.pour.on())
    {
        line(out, "pourFromS", _b.pour.fromS);
        line(out, "pourToS", _b.pour.toS);
    }
    line(out, "zone", std::string(zoneWord(_b.zone)));
    if (_b.battery >= 0)
    {
        line(out, "battery", std::to_string(_b.battery));
        if (_b.batteryLow)
        {
            line(out, "batteryLow", std::string("1"));
        }
        if (_b.batteryOld)
        {
            line(out, "batteryOld", std::string("1"));
        }
    }
    if (_b.abandoned)
    {
        line(out, "abandoned", std::string("1"));
    }
    if (!_b.profile.empty())
    {
        line(out, "profile", _b.profile);
        line(out, "step", std::to_string(_b.step));
        line(out, "steps", std::to_string(_b.steps));
        line(out, "now", _b.now);
        line(out, "then", _b.then);
    }
    return out;
}

} // namespace gina
