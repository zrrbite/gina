#pragma once

/*
 * What a phone asks of the timers. The phone's page (tools/timer_page.py)
 * leaves each request as a file in ~/.config/gina/inbox, and the console,
 * whose timers they are, picks them up. One line:
 *
 *   start <length_s> <ends_at> <title>
 *   stop <ends_at> <title>
 *   mute <ends_at> <title>      (and unmute)
 *
 * It came over the network, so it is taken only if it is exactly that: a
 * timer that could have been set here, by its title and its end.
 */

#include "kitchen/timers.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace kitchen
{

struct PhoneRequest
{
    enum Kind
    {
        Start,
        Stop,
        Mute,
        Unmute
    } kind = Start;
    std::string title;
    int lengthS = 0; // Start only
    double endsAt = 0.0;
};

// Nothing for a line that isn't a request, a timer that has ended by _now or
// is further off than its own length, and a step of the bake started or
// stopped: those belong to SOURDOUGH, which counts folds by them. Muting one
// is fine.
std::optional<PhoneRequest> parsePhoneRequest(const std::string &_text, double _now);

// Which of _timers the title and end mean, to the second or so.
std::optional<std::size_t> timerMeant(const std::vector<Timer> &_timers, const PhoneRequest &_r);

} // namespace kitchen
