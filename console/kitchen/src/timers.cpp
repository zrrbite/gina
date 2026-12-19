#include "kitchen/timers.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <sstream>

namespace kitchen
{

const std::vector<TimerStep> &timerSteps()
{
    static const std::vector<TimerStep> STEPS = {
        {"AUTOLYSE", 45}, {"FOLD", 45},         {"BULK", 360},   {"BENCH REST", 20},
        {"PROOF", 60},    {"COLD RETARD", 720}, {"LEVAIN", 300},
    };
    return STEPS;
}

static void sortSoonestFirst(std::vector<Timer> &_t)
{
    std::stable_sort(_t.begin(), _t.end(),
                     [](const Timer &_a, const Timer &_b) { return _a.endsAt < _b.endsAt; });
}

TimerStart Timers::start(const std::string &_step, int _lengthS, double _now)
{
    if (timers_.size() >= MAX)
    {
        return TimerStart::Full;
    }
    timers_.push_back({_step, _lengthS, _now + _lengthS});
    sortSoonestFirst(timers_);
    return TimerStart::Started;
}

bool Timers::stop(std::size_t _i)
{
    if (_i >= timers_.size())
    {
        return false;
    }
    timers_.erase(timers_.begin() + static_cast<std::ptrdiff_t>(_i));
    return true;
}

std::vector<Timer> Timers::due(double _now)
{
    std::vector<Timer> out;
    while (!timers_.empty() && timers_.front().endsAt <= _now)
    {
        out.push_back(timers_.front());
        timers_.erase(timers_.begin());
    }
    return out;
}

void Timers::set(std::vector<Timer> _timers)
{
    sortSoonestFirst(_timers);
    if (_timers.size() > MAX)
    {
        _timers.resize(MAX);
    }
    timers_ = std::move(_timers);
}

std::size_t timerListSize(std::size_t _running, std::size_t _recents)
{
    return _running + 1 + _recents + timerSteps().size();
}

TimerSlot timerSlot(std::size_t _index, std::size_t _running, std::size_t _recents)
{
    if (_index < _running)
    {
        return {TimerSlot::Running, _index};
    }
    if (_index == _running)
    {
        return {TimerSlot::New, 0};
    }
    if (_index <= _running + _recents)
    {
        return {TimerSlot::Recent, _index - _running - 1};
    }
    const std::size_t last = timerSteps().size() - 1;
    return {TimerSlot::Step, std::min(_index - _running - 1 - _recents, last)};
}

std::string formatLeft(double _s)
{
    const long s = _s <= 0.0 ? 0 : static_cast<long>(std::ceil(_s));
    char buf[32];
    if (s >= 3600)
    {
        std::snprintf(buf, sizeof buf, "%ld:%02ld:%02ld", s / 3600, (s / 60) % 60, s % 60);
    }
    else
    {
        std::snprintf(buf, sizeof buf, "%ld:%02ld", s / 60, s % 60);
    }
    return buf;
}

std::string formatLength(int _minutes)
{
    const int h = _minutes / 60;
    const int m = _minutes % 60;
    if (h == 0)
    {
        return std::to_string(m) + " min";
    }
    if (m == 0)
    {
        return std::to_string(h) + " h";
    }
    return std::to_string(h) + " h " + std::to_string(m) + " min";
}

int adjustMinutes(int _minutes, int _dir)
{
    // The size of the step depends on the side the press goes to: 10 up is
    // 15, 10 down is 9.
    const int at = _dir > 0 ? _minutes : _minutes - 1;
    const int step = at < 10 ? 1 : at < 60 ? 5 : 15;
    const int m = _minutes + (_dir > 0 ? step : _dir < 0 ? -step : 0);
    return std::clamp(m, 1, 24 * 60);
}

// Characters, not bytes: "·" is one on the screen and two in UTF-8.
static int width(const std::string &_s)
{
    int w = 0;
    for (const unsigned char c : _s)
    {
        if ((c & 0xC0) != 0x80)
        {
            ++w;
        }
    }
    return w;
}

std::string timerBar(const std::vector<Timer> &_timers, double _now, int _width)
{
    std::vector<Timer> t = _timers;
    sortSoonestFirst(t);
    std::string out;
    for (const Timer &x : t)
    {
        const std::string one = x.step + " " + formatLeft(x.endsAt - _now);
        const std::string next = out.empty() ? one : out + " · " + one;
        if (width(next) > _width)
        {
            break;
        }
        out = next;
    }
    return out;
}

std::string timerTitle(const std::string &_text)
{
    std::string out;
    for (const char ch : _text)
    {
        const unsigned char c = static_cast<unsigned char>(ch);
        if (std::isalnum(c) || c == '-')
        {
            out += static_cast<char>(std::toupper(c));
        }
        else if (c == ' ' && !out.empty() && out.back() != ' ')
        {
            out += ' ';
        }
    }
    if (out.size() > 16)
    {
        out.resize(16);
    }
    while (!out.empty() && out.back() == ' ')
    {
        out.pop_back();
    }
    return out;
}

std::string formatTimers(const std::vector<Timer> &_timers)
{
    std::string out = "# timers: length_s ends_at step\n";
    for (const Timer &t : _timers)
    {
        out += std::to_string(t.lengthS) + " " + std::to_string(std::llround(t.endsAt)) + " " +
               t.step + "\n";
    }
    return out;
}

std::vector<Timer> parseTimers(const std::string &_text)
{
    std::vector<Timer> out;
    std::istringstream in(_text);
    std::string line;
    while (std::getline(in, line))
    {
        if (line.empty() || line[0] == '#')
        {
            continue;
        }
        std::istringstream ls(line);
        Timer t;
        long long ends = 0;
        if (!(ls >> t.lengthS >> ends) || t.lengthS <= 0)
        {
            continue;
        }
        std::getline(ls >> std::ws, t.step);
        while (!t.step.empty() && (t.step.back() == '\r' || t.step.back() == ' '))
        {
            t.step.pop_back();
        }
        if (t.step.empty())
        {
            continue;
        }
        t.endsAt = static_cast<double>(ends);
        out.push_back(t);
    }
    return out;
}

std::vector<RecentTimer> addRecent(std::vector<RecentTimer> _recents, const RecentTimer &_r)
{
    _recents.erase(std::remove_if(_recents.begin(), _recents.end(), [&](const RecentTimer &_x)
                                  { return _x.title == _r.title && _x.minutes == _r.minutes; }),
                   _recents.end());
    _recents.insert(_recents.begin(), _r);
    if (_recents.size() > MAX_RECENTS)
    {
        _recents.resize(MAX_RECENTS);
    }
    return _recents;
}

std::string formatRecents(const std::vector<RecentTimer> &_recents)
{
    std::string out = "# recent timers: minutes title\n";
    for (const RecentTimer &r : _recents)
    {
        out += std::to_string(r.minutes) + " " + r.title + "\n";
    }
    return out;
}

std::vector<RecentTimer> parseRecents(const std::string &_text)
{
    std::vector<RecentTimer> out;
    std::istringstream in(_text);
    std::string line;
    while (std::getline(in, line) && out.size() < MAX_RECENTS)
    {
        if (line.empty() || line[0] == '#')
        {
            continue;
        }
        std::istringstream ls(line);
        RecentTimer r;
        if (!(ls >> r.minutes) || r.minutes <= 0)
        {
            continue;
        }
        std::getline(ls >> std::ws, r.title);
        while (!r.title.empty() && (r.title.back() == '\r' || r.title.back() == ' '))
        {
            r.title.pop_back();
        }
        if (!r.title.empty())
        {
            out.push_back(r);
        }
    }
    return out;
}

} // namespace kitchen
