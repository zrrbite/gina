#pragma once

/*
 * The timer mode's timers: the steps of a bake (autolyse, the folds, bulk,
 * the proof), each counting down on its own, up to three at once, the same
 * step twice if need be. Nothing here reads a clock: every call is given the time, in Unix
 * seconds, so a timer saved to the file means the same after a restart.
 */

#include <cstddef>
#include <string>
#include <vector>

namespace kitchen
{

// A step and the time it starts with, from the sourdough notes.
struct TimerStep
{
    std::string name;
    int minutes;
};
const std::vector<TimerStep> &timerSteps();

struct Timer
{
    std::string step;
    int lengthS = 0;
    double endsAt = 0.0; // Unix seconds
};

// A timer that has ended, waiting for someone to see it. late: it ended
// while the console was off.
struct TimerDone
{
    std::string step;
    int lengthS = 0;
    double endedAt = 0.0;
    bool late = false;
};

enum class TimerStart
{
    Started,
    Full // three are running
};

class Timers
{
public:
    static constexpr std::size_t MAX = 3;

    TimerStart start(const std::string &_step, int _lengthS, double _now);
    bool stop(std::size_t _i); // the _i-th of all(); false if there's none
    // The timers that have ended by _now, taken out, soonest first.
    std::vector<Timer> due(double _now);
    const std::vector<Timer> &all() const
    {
        return timers_;
    } // soonest first
    bool any() const
    {
        return !timers_.empty();
    }
    // From the file: sorted, the MAX soonest.
    void set(std::vector<Timer> _timers);

private:
    std::vector<Timer> timers_;
};

// The timer list, top to bottom: the running timers, NEW TIMER (a time of
// your own), the recent ones, then the steps. Which one the _index-th is;
// past the end, the last step.
struct TimerSlot
{
    enum Kind
    {
        Running,
        New,
        Recent,
        Step
    } kind = Step;
    std::size_t i = 0;
};
std::size_t timerListSize(std::size_t _running, std::size_t _recents);
TimerSlot timerSlot(std::size_t _index, std::size_t _running, std::size_t _recents);

// Time left, rounded up: "12:30" under an hour, "2:41:00" from it.
std::string formatLeft(double _s);
// A step's length: "45 min", "3 h", "1 h 30 min".
std::string formatLength(int _minutes);
// One arrow press: a minute up to 10, 5 up to an hour, 15 above it, from
// 1 min to 24 h.
int adjustMinutes(int _minutes, int _dir);
// The top bar's countdowns, "FOLD 12:30 · BULK 2:41:00", soonest first, as
// many as fit in _width (counted in characters); empty if none does.
std::string timerBar(const std::vector<Timer> &_timers, double _now, int _width);

// A title of one's own (/timer 40 oven): upper case, letters, digits, - and
// single spaces, at most 16, so the big font can draw it. Empty if nothing
// is left.
std::string timerTitle(const std::string &_text);

// The timers file: a header, then "<length_s> <ends_at> <step>" a line.
std::string formatTimers(const std::vector<Timer> &_timers);
std::vector<Timer> parseTimers(const std::string &_text);

// The timers started lately, as on a phone: a title and its minutes, newest
// first, each once, five at most. Saved in their own file, "<minutes>
// <title>" a line.
struct RecentTimer
{
    std::string title;
    int minutes = 0;
};
constexpr std::size_t MAX_RECENTS = 5;
std::vector<RecentTimer> addRecent(std::vector<RecentTimer> _recents, const RecentTimer &_r);
std::string formatRecents(const std::vector<RecentTimer> &_recents);
std::vector<RecentTimer> parseRecents(const std::string &_text);

} // namespace kitchen
