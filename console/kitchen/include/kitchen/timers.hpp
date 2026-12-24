#pragma once

/*
 * The timer mode's timers, each counting down on its own, up to three at
 * once, the same title twice if need be, and a stopwatch counting up. The
 * steps of a bake (BULK and the rest) are a baking mode's, not these.
 * Nothing here reads a clock: every call is given the time, in Unix
 * seconds, so a timer saved to the file means the same after a restart.
 */

#include "kitchen/voice.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace kitchen
{

struct Timer
{
    std::string step;
    int lengthS = 0;
    double endsAt = 0.0; // Unix seconds
    std::string message{}; // said instead of "<step> is done"; may be empty
    std::optional<Voice> voice{}; // dk or en as asked; none, the voice is guessed
    // Muted: when it ends the speakers stay silent, and the push to the
    // phone is all there is besides the screen.
    bool muted = false;
};

// A timer that has ended, waiting for someone to see it. late: it ended
// while the console was off.
// Whether the phone has heard that a timer ended.
enum class PhoneTold
{
    Fine,   // told, being told, or none is set
    Trying, // a push failed, and another try is coming
    Failed  // given up
};

struct TimerDone
{
    std::string step;
    int lengthS = 0;
    double endedAt = 0.0;
    bool late = false;
    std::string message{};
    std::optional<Voice> voice{};
    bool muted = false;
    PhoneTold phone = PhoneTold::Fine;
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

    // _at, if given, says where in all() the new one went (soonest first).
    TimerStart start(const std::string &_step, int _lengthS, double _now,
                     std::size_t *_at = nullptr, const std::string &_message = "",
                     std::optional<Voice> _voice = std::nullopt, bool _muted = false);
    bool stop(std::size_t _i); // the _i-th of all(); false if there's none
    // Mutes or unmutes the _i-th of all(), where it stands; false if
    // there's none.
    bool mute(std::size_t _i, bool _muted);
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

// The timer list, top to bottom: the stopwatch if one runs, the running
// timers, NEW TIMER (a time of your own), STOPWATCH (to start one, if none
// runs), then the recent ones. Which one the _index-th is; past the end,
// the last. _watching: a stopwatch runs.
struct TimerSlot
{
    enum Kind
    {
        Watch,
        Running,
        New,
        StartWatch,
        Recent
    } kind = New;
    std::size_t i = 0;
};
std::size_t timerListSize(std::size_t _running, std::size_t _recents, bool _watching);
TimerSlot timerSlot(std::size_t _index, std::size_t _running, std::size_t _recents, bool _watching);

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

// A stopwatch: one at a time, counting up from when it started, to time a
// whole bake. Not one of the three timers.
struct Stopwatch
{
    std::string name;
    double startedAt = 0.0; // Unix seconds
};
// Time gone, rounded down: "1:05", "2:14:05", "26:14:05".
std::string formatElapsed(double _s);
// The stopwatch first, "DOUGH +2:14:05", then as many countdowns as fit.
std::string timerBar(const Stopwatch *_watch, const std::vector<Timer> &_timers, double _now,
                     int _width);
// Its file: a header, then "<started_at> <name>"; just the header if none.
std::string formatStopwatch(const Stopwatch *_watch);
std::optional<Stopwatch> parseStopwatch(const std::string &_text);

// A title of one's own (/timer 40 oven): upper case, letters (æ, ø, å
// among them), digits, - and single spaces, at most 16 letters, so the big
// font can draw it. Empty if nothing is left.
std::string timerTitle(const std::string &_text);

// A timer's own message, spoken instead of "<title> is done": letters
// (æ, ø, å among them), digits, single spaces and . , ! ? ' - :, at most
// MESSAGE_MAX letters, so Piper makes it within its 8 s.
constexpr std::size_t MESSAGE_MAX = 100;
std::string timerMessage(const std::string &_text);

// What "/timer" was asked for. NEW TIMER writes its own minutes and a time
// typed after them is the one meant, so "25 80 bulk" is 80 minutes of BULK.
// A time is minutes, "80", or hours and minutes, "1:20". minutes is 0 when
// none is given; title is the words after the time, as typed, up to one
// ending in a colon; message, the words after that ("20 skole: Nu skal I
// gå i skole"). A first or last word of the title "da", "dk" or "en"
// (any case) is no part of it but the voice asked for ("10 da foccacia",
// "20 skole dk: Nu skal I gaa i skole", "25 pizza en"). So is "mute" (or
// "muted") there, with the voice's word or without: a muted timer ("20
// mute pizza", "20 skole dk mute").
struct TimerRequest
{
    int minutes = 0;
    std::string title;
    std::string message{};
    std::optional<Voice> voice{};
    bool muted = false;
};
TimerRequest timerRequest(const std::vector<std::string> &_args);

// The timers file: a header, then "<length_s> <ends_at> <step>" a line,
// " [mute]" after the step if it is muted, " [dk]" or " [en]" if a voice
// was asked for, and ": <message>" after that if it has one (a step has no
// colon or bracket).
std::string formatTimers(const std::vector<Timer> &_timers);
std::vector<Timer> parseTimers(const std::string &_text);

// The timers started lately, as on a phone: a title and its minutes, newest
// first, each once, five at most. Saved in their own file, "<minutes>
// <title>" a line, then " [mute]", " [dk]" and ": <message>" as in the
// timers file.
struct RecentTimer
{
    std::string title;
    int minutes = 0;
    std::string message{};
    std::optional<Voice> voice{};
    bool muted = false;
};
constexpr std::size_t MAX_RECENTS = 5;
std::vector<RecentTimer> addRecent(std::vector<RecentTimer> _recents, const RecentTimer &_r);
std::string formatRecents(const std::vector<RecentTimer> &_recents);
std::vector<RecentTimer> parseRecents(const std::string &_text);

} // namespace kitchen
