#include "kitchen/ntfy.hpp"

#include <algorithm>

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
