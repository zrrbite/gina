#include "kitchen/timerlog.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <utility>

namespace kitchen
{

namespace
{

// Muting one changes neither.
bool same(const Timer &_a, const Timer &_b)
{
    return _a.step == _b.step && _a.lengthS == _b.lengthS && std::fabs(_a.endsAt - _b.endsAt) < 1.0;
}

} // namespace

void TimerLog::load(const std::vector<Timer> &_running, std::vector<TimerRun> _runs)
{
    running_ = _running;
    runs_ = std::move(_runs);
}

bool TimerLog::note(const std::vector<Timer> &_running, double _now)
{
    // Each of now's answers for one of before's: two may be alike.
    std::vector<Timer> still = _running;
    bool changed = false;
    for (const Timer &t : running_)
    {
        const auto it =
            std::find_if(still.begin(), still.end(), [&](const Timer &_s) { return same(_s, t); });
        if (it != still.end())
        {
            still.erase(it);
            continue;
        }
        const double startedAt = t.endsAt - t.lengthS;
        const double endedAt = std::min(t.endsAt, _now);
        if (endedAt < t.endsAt && endedAt - startedAt < SLIP_S)
        {
            continue;
        }
        runs_.push_back({t.step, startedAt, endedAt});
        changed = true;
    }
    running_ = _running;
    if (changed)
    {
        runs_.erase(std::remove_if(runs_.begin(), runs_.end(),
                                   [&](const TimerRun &_r) { return _r.endedAt < _now - KEEP_S; }),
                    runs_.end());
    }
    return changed;
}

std::string formatTimerLog(const std::vector<TimerRun> &_runs)
{
    std::string out = "# timer log: started_at ended_at step\n";
    for (const TimerRun &r : _runs)
    {
        out += std::to_string(std::llround(r.startedAt)) + " " +
               std::to_string(std::llround(r.endedAt)) + " " + r.step + "\n";
    }
    return out;
}

std::vector<TimerRun> parseTimerLog(const std::string &_text)
{
    std::vector<TimerRun> out;
    std::istringstream in(_text);
    std::string line;
    while (std::getline(in, line))
    {
        std::istringstream ls(line);
        long long started = 0;
        long long ended = 0;
        std::string step;
        if (line.empty() || line[0] == '#' || !(ls >> started >> ended) || started <= 0 ||
            ended < started || !std::getline(ls >> std::ws, step) || step.empty())
        {
            continue;
        }
        out.push_back({step, static_cast<double>(started), static_cast<double>(ended)});
    }
    return out;
}

} // namespace kitchen
