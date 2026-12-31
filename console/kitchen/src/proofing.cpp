#include "kitchen/proofing.hpp"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace kitchen
{

namespace
{

// The whole of _field as a temperature, or false.
bool degrees(const std::string &_field, double &_out)
{
    if (_field.empty())
    {
        return false;
    }
    char *end = nullptr;
    errno = 0;
    _out = std::strtod(_field.c_str(), &end);
    return errno == 0 && end == _field.c_str() + _field.size() && std::isfinite(_out) &&
           std::fabs(_out) <= 100.0;
}

// In tenths, as it is shown.
long tenths(double _celsius)
{
    return std::lround(_celsius * 10.0);
}

} // namespace

std::optional<Proofing> parseProofing(const std::string &_out)
{
    const std::string line = _out.substr(0, _out.find('\n'));
    std::vector<std::string> fields;
    for (std::size_t from = 0;;)
    {
        const std::size_t tab = line.find('\t', from);
        fields.push_back(line.substr(from, tab == std::string::npos ? tab : tab - from));
        if (tab == std::string::npos)
        {
            break;
        }
        from = tab + 1;
    }
    Proofing p;
    if (fields.size() != 4 || !degrees(fields[2], p.low) || !degrees(fields[3], p.high) ||
        p.low >= p.high)
    {
        return std::nullopt;
    }
    if (fields[0] == "ok")
    {
        p.state = Proofing::State::Ok;
        return degrees(fields[1], p.celsius) ? std::optional<Proofing>(p) : std::nullopt;
    }
    if (fields[1] != "-" || (fields[0] != "fault" && fields[0] != "silent"))
    {
        return std::nullopt;
    }
    p.state = fields[0] == "fault" ? Proofing::State::Fault : Proofing::State::Silent;
    return p;
}

std::string proofingText(const Proofing &_p)
{
    if (_p.state == Proofing::State::Fault)
    {
        return "proof sensor fault";
    }
    if (_p.state == Proofing::State::Silent)
    {
        return "proof silent";
    }
    const long t = tenths(_p.celsius);
    char number[32];
    std::snprintf(number, sizeof number, "%s%ld.%ld", t < 0 ? "-" : "", std::labs(t) / 10,
                  std::labs(t) % 10);
    const char *word = t < tenths(_p.low) ? " cold" : t > tenths(_p.high) ? " warm" : "";
    return std::string("proof ") + number + "\xC2\xB0" + word; // °
}

bool proofingCold(const Proofing &_p)
{
    return _p.state == Proofing::State::Ok && tenths(_p.celsius) < tenths(_p.low);
}

bool proofingWarm(const Proofing &_p)
{
    return _p.state == Proofing::State::Ok && tenths(_p.celsius) > tenths(_p.high);
}

bool ColdWatch::cold(double _now, const Proofing &_p, bool _baking)
{
    return out(_now, _p, _baking, proofingCold(_p));
}

bool ColdWatch::warm(double _now, const Proofing &_p, bool _baking)
{
    return out(_now, _p, _baking, proofingWarm(_p));
}

bool ColdWatch::out(double _now, const Proofing &_p, bool _baking, bool _out)
{
    if (!on(_now, _baking))
    {
        *this = ColdWatch();
        return false;
    }
    if (_p.state != Proofing::State::Ok)
    {
        return false; // it says nothing of the box
    }
    if (_now - last_ > GAP_S)
    {
        coldSince_.reset();
        rightSince_.reset();
    }
    last_ = _now;
    if (!_out)
    {
        coldSince_.reset();
        rightSince_ = rightSince_.value_or(_now);
        // Around the limit it goes to and fro: that is one time, not many.
        told_ = told_ && _now - *rightSince_ < COLD_S;
        return false;
    }
    rightSince_.reset();
    coldSince_ = coldSince_.value_or(_now);
    if (told_ || _now - *coldSince_ < COLD_S)
    {
        return false;
    }
    told_ = true;
    return true;
}

void ColdWatch::rang(double _now)
{
    rangAt_ = _now;
}

bool ColdWatch::on(double _now, bool _baking) const
{
    return _baking || (rangAt_ && _now - *rangAt_ < RANG_S);
}

bool NearWatch::near(const Proofing &_p, bool _on)
{
    if (!_on)
    {
        told_ = false;
        return false;
    }
    if (_p.state != Proofing::State::Ok || tenths(_p.high) <= tenths(NEAR_C))
    {
        return false;
    }
    const long t = tenths(_p.celsius);
    if (t <= tenths(NEAR_C - AGAIN_C))
    {
        told_ = false;
    }
    if (told_ || t < tenths(NEAR_C))
    {
        return false;
    }
    told_ = true;
    return true;
}

void SilentWatch::heard(double _now)
{
    if (!heardAt_ || _now - *heardAt_ > GAP_S)
    {
        backSince_ = _now;
    }
    heardAt_ = _now;
    // One that comes and goes is one time, not many.
    told_ = told_ && _now - backSince_ < SILENT_S;
}

bool SilentWatch::silent(double _now, bool _on)
{
    if (!_on)
    {
        onSince_.reset();
        told_ = false;
        return false;
    }
    onSince_ = onSince_.value_or(_now);
    const double last = std::max(*onSince_, heardAt_.value_or(*onSince_));
    if (told_ || _now - last < SILENT_S)
    {
        return false;
    }
    told_ = true;
    return true;
}

bool proofingWrong(const Proofing &_p)
{
    return _p.state != Proofing::State::Ok || tenths(_p.celsius) < tenths(_p.low) ||
           tenths(_p.celsius) > tenths(_p.high);
}

} // namespace kitchen
