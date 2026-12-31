#pragma once

/*
 * A push to a phone, a timer's or the proofing box's, through ntfy
 * (ntfy.sh): what it says and where it goes. Sending it is the console's job
 * (curl, not waited for); this only builds it, so it can be tested. The
 * topic is the settings' to check: it goes into the URL as it is.
 */

#include "kitchen/proofing.hpp"
#include "kitchen/timers.hpp"

#include <optional>
#include <string>

namespace kitchen
{

struct NtfyPush
{
    std::string url;
    std::string title;
    std::string body;
    std::string priority; // ntfy's Priority header; empty: its default
    std::string tags;     // ntfy's Tags header: "bread" shows as a loaf
};

// "FOLD done", "30 min, started 14:05", to <server>/<topic>.
NtfyPush ntfyDone(const std::string &_server, const std::string &_topic, const TimerDone &_d,
                  const std::string &_started);
// "FOLD started", "30 min, done at 14:35": quiet (low priority), so the
// phone shows what runs and until when without ringing for it. A muted
// timer's says so: its end rings the phone and nothing else.
NtfyPush ntfyStarted(const std::string &_server, const std::string &_topic, const Timer &_t,
                     const std::string &_ends);
// A stopwatch stopped: "DOUGH: 26 h 14 min", "started 09:12", quietly.
NtfyPush ntfyStopwatch(const std::string &_server, const std::string &_topic, const Stopwatch &_w,
                       double _now, const std::string &_started);
// "PROOFING BOX too cold", "24.6°, below 25° for 10 min": as loud as a timer.
NtfyPush ntfyCold(const std::string &_server, const std::string &_topic, const Proofing &_p);

// "PROOFING BOX too warm", "28.6°, above 28° for 10 min": the same.
NtfyPush ntfyWarm(const std::string &_server, const std::string &_topic, const Proofing &_p);

// The box has reached NearWatch::NEAR_C: "PROOFING BOX at 27°", "27.1° now:
// above 28° is too warm".
NtfyPush ntfyNear(const std::string &_server, const std::string &_topic, const Proofing &_p);
// "PROOFING BOX no readings", and what to look at: _last is what it said last,
// or nothing when its computer doesn't answer.
NtfyPush ntfySilent(const std::string &_server, const std::string &_topic,
                    const std::optional<Proofing> &_last);
// Seconds from the _failed-th failed try at a done push to the next, sooner
// at first; nothing after about ten minutes: given up. A muted timer has no
// other alarm, and Wi-Fi that drops out is mostly back within that.
std::optional<double> pushRetryAfter(int _failed);
// One to try the phone with: /ntfy test.
NtfyPush ntfyTest(const std::string &_server, const std::string &_topic);

} // namespace kitchen
