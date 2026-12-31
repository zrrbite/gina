#include "kitchen/ntfy.hpp"

#include <algorithm>
#include <cstdio>

namespace kitchen
{

static std::string topicUrl(const std::string &_server, const std::string &_topic)
{
    std::string base = _server;
    while (!base.empty() && base.back() == '/')
    {
        base.pop_back();
    }
    return base + "/" + _topic;
}

NtfyPush ntfyDone(const std::string &_server, const std::string &_topic, const TimerDone &_d,
                  const std::string &_started)
{
    NtfyPush p;
    p.url = topicUrl(_server, _topic);
    p.title = _d.step + " done";
    p.body = (_d.message.empty() ? "" : _d.message + "\n") + formatLength(_d.lengthS / 60) +
             ", started " + _started;
    if (_d.late)
    {
        p.body += ", ended while the console was off";
    }
    p.priority = "high";
    p.tags = "bread";
    return p;
}

NtfyPush ntfyStarted(const std::string &_server, const std::string &_topic, const Timer &_t,
                     const std::string &_ends)
{
    NtfyPush p;
    p.url = topicUrl(_server, _topic);
    p.title = _t.step + " started";
    p.body = formatLength(_t.lengthS / 60) + ", done at " + _ends;
    if (_t.muted)
    {
        p.body += ", muted: only this phone is told";
    }
    p.priority = "low";
    p.tags = "hourglass_flowing_sand";
    return p;
}

NtfyPush ntfyStopwatch(const std::string &_server, const std::string &_topic, const Stopwatch &_w,
                       double _now, const std::string &_started)
{
    NtfyPush p;
    p.url = topicUrl(_server, _topic);
    const int minutes = static_cast<int>(std::max(0.0, _now - _w.startedAt) / 60.0);
    p.title = _w.name + ": " + formatLength(minutes);
    p.body = "started " + _started;
    p.priority = "low";
    p.tags = "stopwatch";
    return p;
}

NtfyPush ntfyCold(const std::string &_server, const std::string &_topic, const Proofing &_p)
{
    char body[96];
    std::snprintf(body, sizeof body, "%.1f\xC2\xB0, below %g\xC2\xB0 for %d min", _p.celsius,
                  _p.low, static_cast<int>(ColdWatch::COLD_S / 60.0));
    NtfyPush p;
    p.url = topicUrl(_server, _topic);
    p.title = "PROOFING BOX too cold";
    p.body = body;
    p.priority = "high";
    p.tags = "snowflake";
    return p;
}

NtfyPush ntfyWarm(const std::string &_server, const std::string &_topic, const Proofing &_p)
{
    char body[96];
    std::snprintf(body, sizeof body, "%.1f\xC2\xB0, above %g\xC2\xB0 for %d min", _p.celsius,
                  _p.high, static_cast<int>(ColdWatch::COLD_S / 60.0));
    NtfyPush p;
    p.url = topicUrl(_server, _topic);
    p.title = "PROOFING BOX too warm";
    p.body = body;
    p.priority = "high";
    p.tags = "thermometer";
    return p;
}

NtfyPush ntfyNear(const std::string &_server, const std::string &_topic, const Proofing &_p)
{
    char title[64];
    std::snprintf(title, sizeof title, "PROOFING BOX at %g\xC2\xB0", NearWatch::NEAR_C);
    char body[96];
    std::snprintf(body, sizeof body, "%.1f\xC2\xB0 now: above %g\xC2\xB0 is too warm",
                  _p.celsius, _p.high);
    NtfyPush p;
    p.url = topicUrl(_server, _topic);
    p.title = title;
    p.body = body;
    p.priority = "high";
    p.tags = "thermometer";
    return p;
}

NtfyPush ntfySilent(const std::string &_server, const std::string &_topic,
                    const std::optional<Proofing> &_last)
{
    const std::string wait =
        std::to_string(static_cast<int>(SilentWatch::SILENT_S / 60.0)) + " min";
    NtfyPush p;
    p.url = topicUrl(_server, _topic);
    p.title = "PROOFING BOX no readings";
    p.body = !_last ? "no answer for " + wait + ": is the computer its sensor is on awake?"
             : _last->state == Proofing::State::Fault
                 ? "a sensor fault for " + wait + ": a wire may be off"
                 : "nothing from the sensor for " + wait + ": is its dock plugged in?";
    p.priority = "high";
    p.tags = "warning";
    return p;
}

std::optional<double> pushRetryAfter(int _failed)
{
    constexpr int TRIES = 14;
    if (_failed < 1 || _failed >= TRIES)
    {
        return std::nullopt;
    }
    return _failed > 4 ? 60.0 : 5.0 * (1 << (_failed - 1)); // 5, 10, 20, 40, 60...
}

NtfyPush ntfyTest(const std::string &_server, const std::string &_topic)
{
    NtfyPush p;
    p.url = topicUrl(_server, _topic);
    p.title = "Timer";
    p.body = "a test from the kitchen";
    p.tags = "bread";
    return p;
}

} // namespace kitchen
