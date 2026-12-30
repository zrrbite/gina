#pragma once

/*
 * The iPhone app's doughs on the console's DOUGHS screens: the one under way
 * (NOW), those in the fridge (WAITING) and the bakes that are over (BAKES),
 * each with its graph of the proofing box. tools/doughs.py reads what the
 * phone left with the timers' page and words and lays out all of it; this
 * reads what it says, so the screen only draws.
 */

#include "kitchen/ask.hpp"

#include <optional>
#include <string>
#include <vector>

namespace kitchen
{

struct Dough
{
    enum class Stage
    {
        Now,
        Waiting,
        Bakes
    };
    // Something that happened, under the graph: at its column, the text
    // starting at _left.
    struct Mark
    {
        enum class Kind
        {
            Done,  // a step
            Next,  // the step its timer runs towards
            Now,   // where the time has come to
            Fridge // into the fridge
        };
        int col = 0;
        int left = 0;
        std::string text;
        Kind kind = Kind::Done;
    };
    struct Hour
    {
        int left = 0;
        std::string text; // "14:25"
    };
    struct Fact
    {
        std::string name; // "bulk"
        std::string text; // "5 h 15, aimed at 5 h 00"
    };

    Stage stage = Stage::Bakes;
    std::string name;  // "FOCACCIA"
    std::string label; // under it on the list
    std::string title; // its own screen's
    std::string sub;
    std::string step;  // the timer of its running step, as the phone named it; empty: none
    int bulkPct = -1;  // how far the bulk has come; < 0: not said
    std::string bulkText;
    // The box, a column at a time: the coldest and the warmest of its
    // minutes; none where it has none. Empty: no graph. low and high are the
    // range the dough wants.
    struct Reading
    {
        double coldest = 0.0;
        double warmest = 0.0;
    };
    double low = 0.0;
    double high = 0.0;
    std::vector<std::optional<Reading>> temps;
    std::vector<Mark> marks;
    std::vector<Hour> hours;
    std::vector<Fact> facts;
};

struct Doughs
{
    int now = 0;
    int waiting = 0;
    int bakes = 0;
    std::vector<Dough> all; // NOW's first, then WAITING's, then the BAKES
};

// The widest graph the script may be asked for, and the screen draws.
constexpr int DOUGH_COLS_MAX = 200;

// What the script printed. None unless its first line is the counts; a line
// it doesn't know is left out, as is a dough's line before the first dough.
std::optional<Doughs> parseDoughs(const std::string &_out);

// "NOW", "WAITING", "BAKES".
std::string stageName(Dough::Stage _s);

// "1 now · 2 waiting · 14 bakes"; "no doughs yet" with none.
std::string doughsLine(const Doughs &_d);

// The graph's height: what it spans. A degree under the range the dough
// wants and under anything the box read; at the top the range's own end,
// and higher only where the box read over it.
struct DoughSpan
{
    double bottom = 0.0;
    double top = 0.0;
};
DoughSpan doughSpan(const Dough &_d);

// Which of _halves half rows, 0 the top one, a temperature is drawn on.
int doughHalf(double _celsius, const DoughSpan &_span, int _halves);

// When to ask while DOUGHS is up: every 30 s, and as soon after a failure.
// What it said is kept ten minutes.
struct DoughsSchedule : AskSchedule
{
    DoughsSchedule() : AskSchedule(30.0, 30.0, 600.0) {}
};

} // namespace kitchen
