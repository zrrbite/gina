#include "kitchen/inbox.hpp"

#include "kitchen/sourdough.hpp"

#include <cmath>
#include <sstream>

namespace kitchen
{

namespace
{
constexpr int LONGEST_S = 24 * 3600;
// The phone's clock and the Pi's are both set by the network.
constexpr double CLOCKS_APART_S = 30.0;
constexpr double SAME_END_S = 1.5;
} // namespace

std::optional<PhoneRequest> parsePhoneRequest(const std::string &_text, double _now)
{
    const std::string line = _text.substr(0, _text.find('\n'));
    std::istringstream in(line);
    std::string kind;
    PhoneRequest r;
    long long ends = 0;
    in >> kind;
    if (kind == "start")
    {
        r.kind = PhoneRequest::Start;
    }
    else if (kind == "stop")
    {
        r.kind = PhoneRequest::Stop;
    }
    else if (kind == "mute")
    {
        r.kind = PhoneRequest::Mute;
    }
    else if (kind == "unmute")
    {
        r.kind = PhoneRequest::Unmute;
    }
    else
    {
        return std::nullopt;
    }
    if (r.kind == PhoneRequest::Start &&
        (!(in >> r.lengthS) || r.lengthS < 60 || r.lengthS > LONGEST_S))
    {
        return std::nullopt;
    }
    std::string title;
    if (!(in >> ends) || !std::getline(in >> std::ws, title))
    {
        return std::nullopt;
    }
    r.endsAt = static_cast<double>(ends);
    r.title = timerTitle(title);
    const bool runs = r.kind == PhoneRequest::Start || r.kind == PhoneRequest::Stop;
    if (r.title.empty() || r.title != title || (runs && bakeStepOf(r.title)))
    {
        return std::nullopt;
    }
    if (r.endsAt <= _now || r.endsAt > _now + LONGEST_S + CLOCKS_APART_S ||
        (r.kind == PhoneRequest::Start && r.endsAt > _now + r.lengthS + CLOCKS_APART_S))
    {
        return std::nullopt;
    }
    return r;
}

std::optional<std::size_t> timerMeant(const std::vector<Timer> &_timers, const PhoneRequest &_r)
{
    for (std::size_t i = 0; i < _timers.size(); ++i)
    {
        if (_timers[i].step == _r.title && std::abs(_timers[i].endsAt - _r.endsAt) < SAME_END_S)
        {
            return i;
        }
    }
    return std::nullopt;
}

} // namespace kitchen
