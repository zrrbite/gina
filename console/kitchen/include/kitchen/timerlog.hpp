#pragma once

/*
 * The timers that are over, with when each ran: for the phone, which marks
 * them on the proofing box's graph
 * (docs/superpowers/specs/2026-12-26-timer-log-design.md). Nothing here reads
 * a clock, as in timers.hpp.
 */

#include "kitchen/timers.hpp"

#include <string>
#include <vector>

namespace kitchen
{

struct TimerRun
{
    std::string step;
    double startedAt = 0.0; // Unix seconds
    double endedAt = 0.0;   // when it rang, or was removed or replaced before
};

class TimerLog
{
public:
    static constexpr double KEEP_S = 48.0 * 3600.0; // a long bake, the fridge too
    static constexpr double SLIP_S = 60.0;          // removed sooner than this: started by mistake

    // From the files: the timers that ran when they were saved, and the log.
    void load(const std::vector<Timer> &_running, std::vector<TimerRun> _runs);
    // The timers as they stand now. One that was here before and isn't any
    // more is over. True when the log has changed.
    bool note(const std::vector<Timer> &_running, double _now);
    const std::vector<TimerRun> &all() const
    {
        return runs_;
    } // the first over, first

private:
    std::vector<Timer> running_;
    std::vector<TimerRun> runs_;
};

// Its file: a header, then "<started_at> <ended_at> <step>" a line.
std::string formatTimerLog(const std::vector<TimerRun> &_runs);
std::vector<TimerRun> parseTimerLog(const std::string &_text);

} // namespace kitchen
