#include "screen.hpp"

#include "fireworks.hpp"
#include "gina/battery.hpp"
#include "gina/calibration.hpp"
#include "gina/recipe.hpp"
#include "huge.hpp"
#include "newyear.hpp"
#include "saver.hpp"
#include "textkit/figures.hpp"
#include "textkit/panel.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <optional>
#include <string_view>

namespace gina
{

namespace
{

using textkit::Row;

// ANSI-256 slots. The console owns its palette; textkit only paints. On the
// Pi, tmux turns them into the Linux console's 8 colours (and bold): 220 came
// out red there, the same as over, so yellow is 226; 101 comes out as the
// console's brown, which is coffee.
constexpr int DIM = 244;
constexpr int TEXT = 252;
constexpr int TITLE = 180; // a warm tan, for Gina and her name
constexpr int KEY = 110;
constexpr int YELLOW = 226;
constexpr int GREEN = 46;
constexpr int RED = 196;
constexpr int COFFEE = 101;

// One line of text, as painted segments.
struct Line
{
    std::vector<std::pair<std::string, int>> segs;

    Line &add(const std::string &_text, int _colour = -1)
    {
        segs.emplace_back(_text, _colour);
        return *this;
    }
};

std::string printf1(const char *_fmt, double _v)
{
    char buf[64];
    std::snprintf(buf, sizeof buf, _fmt, _v);
    return buf;
}

// "123.4", with the noise around zero shown as zero rather than "-0.1".
std::string gramsText(double _g)
{
    if (std::fabs(_g) < 0.15)
    {
        _g = 0.0;
    }
    return printf1("%.1f", _g);
}

std::string wholeGrams(double _g)
{
    return printf1("%.0f", _g);
}

int zoneColour(Zone _z)
{
    switch (_z)
    {
    case Zone::Under:
        return YELLOW;
    case Zone::On:
        return GREEN;
    case Zone::Over:
        return RED;
    }
    return DIM;
}

int batteryColour(int _percent, int _lowUnder = LOW_UNDER)
{
    switch (batteryState(_percent, _lowUnder))
    {
    case BatteryState::Low:
        return RED;
    case BatteryState::Medium:
        return YELLOW;
    case BatteryState::Good:
        return GREEN;
    }
    return DIM;
}

// "just now", "4 min ago" or "11 h ago".
std::string ago(double _s)
{
    if (_s < 60.0)
    {
        return "just now";
    }
    const int min = static_cast<int>(_s / 60.0);
    return min < 60 ? std::to_string(min) + " min ago" : std::to_string(min / 60) + " h ago";
}

// Under a battery level from an earlier connection.
std::string oldBatteryText(const View &_v)
{
    return "She said so " + ago(_v.batteryAgeS) +
           (_v.connected ? ". The new level comes in a minute." : ". She may have less left now.");
}

// The scale's. An old level is grey: she has drained since, by nobody knows
// how much. An old low one stays red: there can only be less left, unless she
// has been charged, and she says so herself soon after connecting.
int scaleBatteryColour(const View &_v)
{
    const int colour = batteryColour(_v.battery, SCALE_LOW_UNDER);
    return _v.batteryOld && colour != RED ? DIM : colour;
}

// _n of a glyph in a row.
std::string repeated(const char *_glyph, int _n)
{
    std::string out;
    for (int i = 0; i < _n; ++i)
    {
        out += _glyph;
    }
    return out;
}

constexpr const char *FULL = "\xE2\x96\x88";       // █
constexpr const char *LOWER_HALF = "\xE2\x96\x84"; // ▄
constexpr const char *SHADE = "\xE2\x96\x91";      // ░
constexpr int TRACK = 240;                         // the Pi's dark grey

void addSwirl(Row &_r, const View &_v, int _y, int _from, int _to, int _cols, int _rows);

bool brewStarted(const View &_v)
{
    return _v.phase == Phase::Ready || _v.phase == Phase::Brewing || _v.phase == Phase::Done;
}

const Step *currentStep(const View &_v)
{
    if (_v.profile == nullptr || _v.stepIndex >= _v.profile->steps.size())
    {
        return nullptr;
    }
    return &_v.profile->steps[_v.stepIndex];
}

// _withKey: say which key ends it. The quiet screen's footer says that.
std::string stepPrompt(const View &_v, const Step &_s, bool _withKey = true)
{
    std::string p = describe(_s);
    if (endsOnTap(_s))
    {
        if (_withKey)
        {
            p += "  -- Space when done";
        }
    }
    else if (_s.action == Action::Wait && _v.phase == Phase::Brewing)
    {
        p += "  (" + clockLabel(_s.untilS - _v.elapsed) + " to go)";
    }
    return p;
}

// How the finish sat against the owner's window (3:00-3:15): in it, or how
// far under or over. Empty without a window.
std::string finishJudgement(const View &_v)
{
    if (_v.finishToS <= 0.0)
    {
        return std::string();
    }
    const std::string from = clockLabel(_v.finishFromS);
    const std::string to = clockLabel(_v.finishToS);
    if (_v.elapsed < _v.finishFromS)
    {
        return ", " + clockLabel(_v.finishFromS - _v.elapsed) + " under your " + from;
    }
    if (_v.elapsed > _v.finishToS)
    {
        return ", " + clockLabel(_v.elapsed - _v.finishToS) + " over your " + to;
    }
    return ", in your " + from + "-" + to + " window";
}

// The game, in a line: the run of on-time pours and the best pour yet.
std::string gameLine(const View &_v)
{
    std::string out;
    if (_v.streak > 0)
    {
        out = "On time " + std::to_string(_v.streak) + " in a row (best " +
              std::to_string(_v.bestStreak) + ")";
    }
    else if (_v.bestStreak > 0)
    {
        out = "Best run " + std::to_string(_v.bestStreak);
    }
    if (_v.closestS && _v.pour.on())
    {
        out += (out.empty() ? "Closest " : "; closest ") + clockLabel(*_v.closestS);
    }
    return out.empty() ? "t tares for the next." : out + ".";
}

std::string prompt(const View &_v)
{
    const std::string range = printf1("%g", _v.doseMinG) + "-" + printf1("%g", _v.doseMaxG) + " g";
    if (!_v.hasReading)
    {
        return "Waiting for the first reading from the scale";
    }
    const Step *step = currentStep(_v);
    switch (_v.phase)
    {
    case Phase::WaitingForZero:
        return "Waiting for the first reading from the scale";
    case Phase::WaitingForDose:
        if (_v.net < _v.minDoseG)
        {
            return "Add the coffee (" + range + "). It locks by itself once steady.";
        }
        if (_v.net < _v.doseMinG)
        {
            return gramsText(_v.net) + " g: add more, to " + range + ". Space locks it as it is.";
        }
        if (_v.net > _v.doseMaxG)
        {
            // Short enough for the column beside Gina; the tare advice first.
            return gramsText(_v.net) + " g, over " + range +
                   ": t tares if not coffee; Space locks it.";
        }
        return "Holding steady...";
    case Phase::Ready:
        if (_v.waitingForTap && step != nullptr)
        {
            return stepPrompt(_v, *step);
        }
        return _v.autoStart ? "Pour: the clock starts with the first water"
                            : "Space starts the clock";
    case Phase::Brewing:
        if (step != nullptr)
        {
            return stepPrompt(_v, *step);
        }
        return _v.profile == nullptr ? "Pour to " + wholeGrams(_v.target) + " g" : "Profile done";
    case Phase::Done:
        if (_v.abandoned && _v.pouredAt && _v.brews > 0)
        {
            return "Brew #" + std::to_string(_v.brews) +
                   ": all the water went in, so it counts. Nobody marked the end. " + gameLine(_v);
        }
        if (_v.abandoned)
        {
            return "Nobody finished that brew, so it ended after 10 quiet minutes.";
        }
        if (_v.brews > 0)
        {
            return "Brew #" + std::to_string(_v.brews) + ", done in " + clockLabel(_v.elapsed) +
                   finishJudgement(_v) + ". " + gameLine(_v);
        }
        return "Done in " + clockLabel(_v.elapsed) + ". t tares for the next brew.";
    }
    return std::string();
}

// The steps around the current one: the step before, the current, the next.
std::vector<Line> stepLines(const View &_v, int _rows)
{
    std::vector<Line> out;
    if (_rows <= 0)
    {
        return out;
    }
    if (_v.profile == nullptr)
    {
        out.push_back(Line().add(
            "Free brew: pour to " + wholeGrams(_v.target) + " g.  p picks a profile.", DIM));
        return out;
    }
    const auto &steps = _v.profile->steps;
    const int count = static_cast<int>(steps.size());
    const int cursor = std::min(static_cast<int>(_v.stepIndex), count - 1);
    const int first = textkit::windowStart(cursor, count, _rows);
    for (int i = first; i < count && static_cast<int>(out.size()) < _rows; ++i)
    {
        const auto idx = static_cast<std::size_t>(i);
        const std::string n = std::to_string(i + 1);
        const std::string text = describe(steps[idx]);
        if (idx < _v.stepIndex)
        {
            out.push_back(Line().add("\xE2\x9C\x93 " + n + "  " + text, DIM)); // ✓
        }
        else if (idx == _v.stepIndex)
        {
            out.push_back(Line().add("> " + n + "  " + text, YELLOW));
        }
        else
        {
            out.push_back(Line().add("  " + n + "  " + text, TEXT));
        }
    }
    return out;
}

std::string bandLabel(const View &_v, Zone _zone)
{
    if (!brewStarted(_v))
    {
        return "weighing the coffee";
    }
    switch (_zone)
    {
    case Zone::Under:
        return "UNDER  " + wholeGrams(_v.target - _v.water) + " g to go";
    case Zone::On:
        return "ON TARGET";
    case Zone::Over:
        return "OVER by " + wholeGrams(_v.water - _v.target) + " g";
    }
    return std::string();
}

// A row with _text in the middle of it.
std::string centredRow(const View &_v, int _cols, const std::string &_text, int _colour)
{
    Row r(_v.mode);
    r.pad(std::max(0, (_cols - textkit::displayWidth(_text)) / 2));
    r.add(_text, _colour);
    return r.finish(_cols);
}

// The weight, as big as _scale allows: right-aligned in a block sized for
// _widest, so the decimal point stays put as the number grows. Too small for
// big digits, it is still the number.
void addWeight(std::vector<std::string> &_out, const View &_v, int _cols, const std::string &_value,
               const std::string &_widest, int _scale, int _colour)
{
    if (_scale <= 0)
    {
        Row r(_v.mode);
        r.add(" ");
        r.add(_value + " g", _colour);
        _out.push_back(r.finish(_cols));
        return;
    }
    const int blockW = hugeWidth(_widest, _scale);
    const int left = std::max(0, (_cols - blockW) / 2) + (blockW - hugeWidth(_value, _scale));
    for (const std::string &g : hugeNumber(_value, _scale))
    {
        Row r(_v.mode);
        r.add(std::string(static_cast<std::size_t>(std::max(0, left)), ' '));
        r.add(g, _colour);
        _out.push_back(r.finish(_cols));
    }
}

// The band, full width: colour that reads from across the room, and its label.
// _fill: how much of it is solid (what's left to go); the rest is a dark track.
std::string bandRow(const View &_v, int _cols, const std::string &_label, bool _dosing, int _colour,
                    double _fill = 1.0)
{
    Row r(_v.mode);
    r.add(" ");
    // Without a label the band has the whole width, but for a column each side.
    const int bandW = _label.empty() ? std::max(0, _cols - 2)
                                     : std::max(0, _cols - 4 - textkit::displayWidth(_label));
    const int solid = static_cast<int>(std::lround(std::clamp(_fill, 0.0, 1.0) * bandW));
    std::string band;
    std::string track;
    for (int i = 0; i < bandW; ++i)
    {
        if (i < solid)
        {
            band += _dosing ? "\xE2\x96\x91" : "\xE2\x96\x88"; // ░ or █
        }
        else
        {
            track += "\xE2\x96\x91"; // ░
        }
    }
    r.add(band, _dosing ? DIM : _colour);
    r.add(track, TRACK);
    if (!_label.empty())
    {
        r.add("  ");
        r.add(_label, _dosing ? DIM : _colour);
    }
    return r.finish(_cols);
}

// Whether the pour has a time to race: the chase, a band under the weight's.
bool hasChase(const View &_v)
{
    return _v.pour.on() && pourIsTimed(_v.profile);
}

// The chase: the time left to have all the water in, as long as the weight's
// band when the clock starts and gone at the end of the pour window. The two
// shrink side by side, so the longer one is the one behind. Its last stretch,
// green, is the window: the weight should run out while the time is in it.
// Then it stands: all green for a pour on time, all red for a late one, and
// for an early one the time that was left, in yellow. Empty while the coffee
// is weighed, so nothing moves when the water starts.
std::string chaseRow(const View &_v, int _cols)
{
    if (!brewStarted(_v))
    {
        return textkit::emptyRow(_cols, _v.mode);
    }
    const double at = _v.pouredAt.value_or(_v.elapsed);
    const Pace pace = paceAt(at, _v.pour);
    const int w = std::max(0, _cols - 2);
    auto cells = [&](double _seconds)
    { return static_cast<int>(std::lround(std::clamp(_seconds / _v.pour.toS, 0.0, 1.0) * w)); };
    int solid = cells(_v.pour.toS - at);
    int window = std::min(solid, cells(_v.pour.toS - _v.pour.fromS));
    int windowColour = GREEN;
    int colour = KEY;
    if (pace == Pace::Late || (_v.pouredAt && pace == Pace::OnTime))
    {
        solid = window = w;
        windowColour = pace == Pace::Late ? RED : GREEN;
    }
    else if (_v.pouredAt)
    {
        windowColour = colour = YELLOW;
    }
    Row r(_v.mode);
    r.add(" ");
    r.add(repeated(LOWER_HALF, window), windowColour);
    r.add(repeated(LOWER_HALF, solid - window), colour);
    r.add(repeated(LOWER_HALF, w - solid), TRACK);
    return r.finish(_cols);
}

// The word under what's left to go, with how the chase stands: "to go, 0:43
// left", "to go, 0:05 late", "on target at 1:46", "on target at 1:32, 0:13
// early".
std::string chaseCaption(const View &_v, Zone _zone, const std::string &_word)
{
    if (!hasChase(_v) || !brewStarted(_v))
    {
        return _word;
    }
    // As the clock shows them, in whole seconds, so the two add up.
    const double at = std::floor(_v.pouredAt.value_or(_v.elapsed) + 1e-9);
    const Pace pace = paceAt(at, _v.pour);
    const std::string late = ", " + clockLabel(at - _v.pour.toS) + " late";
    if (_v.pouredAt && _zone == Zone::On)
    {
        return _word + " at " + clockLabel(at) +
               (pace == Pace::Early  ? ", " + clockLabel(_v.pour.fromS - at) + " early"
                : pace == Pace::Late ? late
                                     : "");
    }
    if (!_v.pouredAt && _zone == Zone::Under && _v.phase != Phase::Done)
    {
        return _word + (pace == Pace::Late ? late : ", " + clockLabel(_v.pour.toS - at) + " left");
    }
    return _word;
}

// Spare rows split above and below, so the screen sits centred, and exactly
// _rows of them.
void centre(std::vector<std::string> &_out, const View &_v, int _cols, int _rows)
{
    const int spare = _rows - static_cast<int>(_out.size());
    if (spare > 0)
    {
        _out.insert(_out.begin(), static_cast<std::size_t>(spare / 2),
                    textkit::emptyRow(_cols, _v.mode));
    }
    while (static_cast<int>(_out.size()) < _rows)
    {
        _out.push_back(textkit::emptyRow(_cols, _v.mode));
    }
    _out.resize(static_cast<std::size_t>(std::max(0, _rows)));
}

// The main screen's body, exactly _rows rows of _cols columns. The weight is
// the headline: as big as the space allows, right-aligned in a block sized for
// "888.8" so the decimal point stays put as the number grows, and coloured by
// the zone. Under it the band, then the brew time with the target and dose,
// what to do now, and the steps.
std::vector<std::string> mainBody(const View &_v, int _cols, int _rows)
{
    const bool dosing = !brewStarted(_v);
    const double shown = dosing ? _v.net : _v.water;
    const std::string value = _v.hasReading ? gramsText(shown) : "---";
    const Zone zone = zoneFor(_v.water, _v.target, _v.toleranceG);
    const int zc = dosing ? COFFEE : zoneColour(zone);
    const bool clockRunning = _v.phase == Phase::Brewing;
    const std::string clock = clockLabel(_v.elapsed);

    const int stepRows = _v.profile != nullptr ? 3 : 1;
    // label, band, chase, clock block, prompt, steps; the weight gets the rest.
    const int clockScale = hugeScaleFor("88:88", _cols / 3, 4) > 0 ? 1 : 0;
    const int clockRows = clockScale > 0 ? hugeRows(1) : 1;
    const int chaseRows = hasChase(_v) ? 1 : 0;
    const int fixed = 1 + 1 + chaseRows + clockRows + 1 + stepRows;
    const std::string widest = value.size() > 5 ? value : std::string("888.8");
    const int scale = hugeScaleFor(widest, _cols - 2, _rows - fixed - 1);

    std::vector<std::string> out;
    auto push = [&](const Row &_r) { out.push_back(_r.finish(_cols)); };
    auto line = [&](const std::string &_text, int _colour)
    {
        Row r(_v.mode);
        r.add(" ");
        r.add(_text, _colour);
        push(r);
    };

    line(dosing ? "COFFEE  g" : "WATER  g", DIM);
    addWeight(out, _v, _cols, value, widest, scale, zc);
    out.push_back(bandRow(_v, _cols, bandLabel(_v, zone), dosing, zc));
    if (chaseRows > 0)
    {
        out.push_back(chaseRow(_v, _cols));
    }

    // The brew time, smaller, with the target and the dose beside it.
    std::vector<Line> facts(static_cast<std::size_t>(clockRows));
    facts[0].add(_v.finishToS > 0.0 ? "brew time, aim " + clockLabel(_v.finishFromS) + "-" +
                                          clockLabel(_v.finishToS)
                                    : std::string("brew time"),
                 DIM);
    if (clockRows > 1)
    {
        facts[1].add(
            "target " + wholeGrams(_v.target) + " g +-" + printf1("%g", _v.toleranceG) + " g", DIM);
    }
    if (_v.dose && clockRows > 2)
    {
        if (_v.doseInRange)
        {
            facts[2].add("coffee " + gramsText(*_v.dose) + " g ok", GREEN);
        }
        else
        {
            facts[2].add("coffee " + gramsText(*_v.dose) + " g, outside " +
                             printf1("%g", _v.doseMinG) + "-" + printf1("%g", _v.doseMaxG) + " g",
                         RED);
        }
    }
    // The pour goal: all the water in at 1:45-2:00, and how it went.
    if (clockRows > 3 && _v.pour.on())
    {
        const std::string goal = clockLabel(_v.pour.fromS) + "-" + clockLabel(_v.pour.toS);
        if (_v.pouredAt)
        {
            const bool hit = onTime(*_v.pouredAt, _v.pour);
            facts[3].add("all water in " + clockLabel(*_v.pouredAt) +
                             (hit ? ", on time" : " (goal " + goal + ")"),
                         hit ? GREEN : YELLOW);
        }
        else if (!dosing)
        {
            facts[3].add("all water in at " + goal, DIM);
        }
    }
    const std::vector<std::string> clockGlyphs =
        clockScale > 0 ? hugeNumber(clock, 1) : std::vector<std::string>{clock};
    const int clockW = clockScale > 0 ? hugeWidth("88:88", 1) : 6;
    for (int i = 0; i < clockRows; ++i)
    {
        Row r(_v.mode);
        r.add(" ");
        r.add(textkit::padDisplay(clockGlyphs[static_cast<std::size_t>(i)], clockW),
              clockRunning ? TEXT : DIM);
        r.add("   ");
        for (const auto &[text, colour] : facts[static_cast<std::size_t>(i)].segs)
        {
            r.add(text, colour);
        }
        push(r);
    }

    line(prompt(_v), TEXT);
    for (const Line &l : stepLines(_v, stepRows))
    {
        Row r(_v.mode);
        r.add(" ");
        for (const auto &[text, colour] : l.segs)
        {
            r.add(text, colour);
        }
        push(r);
    }
    centre(out, _v, _cols, _rows);
    return out;
}

// The quiet screen's band: what's left to go as a shrinking bar and a number,
// for the coffee and then the water; full green on target, full red over.
// The quiet screen's gauge: how much of the band is solid (what's left to
// go), its colour, and what's left in words: a figure, its unit and a word
// under it. "30" "g" "to go"; "OK" "" "on target"; "+10" "g" "over".
struct QuietBand
{
    double fill;
    int colour;
    std::string figure;
    std::string unit;
    std::string caption;
};

QuietBand quietBand(const View &_v, Zone _zone)
{
    if (!brewStarted(_v))
    {
        if (_v.net < _v.doseMinG)
        {
            const double left = _v.doseMinG - std::max(0.0, _v.net);
            return {left / _v.doseMinG, COFFEE, printf1("%.1f", left), "g", "to go"};
        }
        if (_v.net > _v.doseMaxG)
        {
            return {1.0, RED, "+" + printf1("%.1f", _v.net - _v.doseMaxG), "g", "over"};
        }
        return {1.0, GREEN, "OK", "", "on target"};
    }
    switch (_zone)
    {
    case Zone::Under:
        return {(_v.target - _v.water) / std::max(1.0, _v.target), YELLOW,
                wholeGrams(_v.target - _v.water), "g", "to go"};
    case Zone::On:
        return {1.0, GREEN, "OK", "", "on target"};
    case Zone::Over:
        return {1.0, RED, "+" + wholeGrams(_v.water - _v.target), "g", "over"};
    }
    return {1.0, DIM, "", "", ""};
}

// Under the band: the clock on the left and what's left on the right, both
// in the big font at _scale (plain text at 0), with a line under each: the
// coffee under the clock, the word under the grams. Each row as its two
// sides, so the animated screen can put the swirl between them.
struct Readout
{
    struct Side
    {
        std::string text;
        int colour = DIM;
    };
    std::vector<std::pair<Side, Side>> rows;
};

Readout readout(const View &_v, const QuietBand &_qb, int _scale, int _clockColour)
{
    Readout out;
    const std::string clock = clockLabel(_v.elapsed);
    if (_scale > 0)
    {
        const auto l = hugeNumber(clock, _scale);
        const auto r = hugeNumber(_qb.figure + _qb.unit, _scale);
        for (std::size_t i = 0; i < l.size(); ++i)
        {
            out.rows.push_back({{l[i], _clockColour}, {r[i], _qb.colour}});
        }
    }
    else
    {
        out.rows.push_back({{clock, _clockColour},
                            {_qb.figure + (_qb.unit.empty() ? "" : " " + _qb.unit), _qb.colour}});
    }
    Readout::Side coffee;
    if (_v.dose)
    {
        coffee = {gramsText(*_v.dose) + " g coffee", _v.doseInRange ? COFFEE : RED};
    }
    out.rows.push_back({coffee, {_qb.caption, _qb.colour}});
    return out;
}

// The readout's figures are kept a size under the weight, so the weight is
// still the headline. The scale for them and for the weight, given the rows
// the rest takes (_fixed: the band, the gap, a step).
struct Scales
{
    int weight;
    int readout;
};

Scales quietScales(const std::string &_widest, const std::string &_clock,
                   const std::string &_figure, int _cols, int _rows, int _fixed)
{
    for (int s = 2; s >= 0; --s)
    {
        const int readoutRows = (s > 0 ? hugeRows(s) : 1) + 1;
        const int weight = hugeScaleFor(_widest, _cols - 2, _rows - _fixed - readoutRows - 1);
        // Sized for the widest a brew shows, so the figures never change size
        // as it goes: nine minutes and some, and "+88.8g" of coffee too much.
        // A "+" that didn't fit made them a size smaller while it showed.
        const int clockW = std::max(hugeWidth("8:88", s), hugeWidth(_clock, s));
        const int figureW = std::max(hugeWidth("+88.8g", s), hugeWidth(_figure, s));
        const bool sideBySide = s == 0 || clockW + 2 + figureW <= _cols - 2;
        if (s == 0 || (sideBySide && weight > s))
        {
            return {weight, s};
        }
    }
    return {0, 0};
}

// One readout row: the left side from column 1, the right side ending a
// column short of the edge; with _swirl, the swirl between them.
std::string sidesRow(const View &_v, int _cols, int _rows, int _y, const Readout::Side &_l,
                     const Readout::Side &_r, bool _swirl)
{
    Row r(_v.mode);
    r.add(" ");
    r.add(_l.text, _l.colour);
    const int rightAt = std::max(r.w + 2, _cols - 1 - textkit::displayWidth(_r.text));
    if (_swirl && r.w + 3 < rightAt - 2)
    {
        addSwirl(r, _v, _y, r.w + 3, rightAt - 2, _cols, _rows);
    }
    r.pad(rightAt);
    r.add(_r.text, _r.colour);
    if (_swirl)
    {
        addSwirl(r, _v, _y, r.w + 1, _cols, _cols, _rows);
    }
    return r.finish(_cols);
}

// --- A sheen and a swirl while the clock runs ------------------------------
//
// Balatro-ish: a white stripe sweeps across the big digits every few
// seconds, and a slow spiral of dim dots turns behind the numbers, faster
// as the water goes in faster. Only on the quiet screen, only while the
// clock runs; the digits' insides and the band are left clear.

constexpr int SHEEN = 231;  // bright white on the Pi too
constexpr int SWIRL_A = 60; // the Pi's dark blue
constexpr int SWIRL_B = 90; // the Pi's dark magenta

// On a list the chosen entry is white already, and through tmux to the Pi's
// 16-colour console so is the sheen (252 and 231 both come out as its
// bright white): white on white, it never showed there. For a day it was
// four colours side by side; Martin: "the moving sheen seems to be
// blueish? Maybe it would be better if it was a shade color, like grey".
// So a list's sheen is a shade: light grey, dark grey twice as wide, light
// grey. Each is a grey of the Pi's console too (measured through its tmux,
// 2026-12-23: 244 to 248 come out as its light grey, 238 to 242 as its
// dark one, 250 and up as bright white).
constexpr int SHEEN_COLOURS[4] = {248, 242, 242, 248};
// A list's sheen leans at 45 degrees: a cell is twice as tall as wide.
constexpr double LIST_SHEEN_LEAN = 2.0;

// _s split into its display cells (every glyph here is one column wide).
std::vector<std::string> cellsOf(const std::string &_s)
{
    std::vector<std::string> out;
    for (std::size_t i = 0; i < _s.size();)
    {
        const auto c = static_cast<unsigned char>(_s[i]);
        const std::size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        out.push_back(_s.substr(i, n));
        i += n;
    }
    return out;
}

// Where the sheen crosses glyph row _y of _h at _t: a column, or far off
// between sweeps. A stripe leaning like '/', 1.2 s to cross, every 3 s.
// _lean: columns further on for each row up. _reach: how far off either
// edge it starts and ends, so a wider or flatter one still comes in whole.
double sheenAt(double _t, int _y, int _h, int _width, double _lean = 0.9, double _reach = 10.0)
{
    constexpr double PERIOD = 3.0;
    constexpr double SWEEP = 1.2;
    const double p = std::fmod(_t, PERIOD);
    if (p > SWEEP)
    {
        return -1e9;
    }
    return -_reach + (_width + 2.0 * _reach) * (p / SWEEP) + (_h - 1 - _y) * _lean;
}

// _each: a list's sheen, SHEEN_COLOURS side by side with so many columns of
// each. 0: the white stripe.
void addSheened(Row &_r, const std::string &_glyphs, int _base, double _centre, int _each = 0)
{
    std::string run;
    int runColour = _base;
    int x = 0;
    for (const std::string &cell : cellsOf(_glyphs))
    {
        const double ahead = x - _centre; // it goes left to right
        const double d = std::fabs(ahead);
        int c = d < 1.5 ? SHEEN : d < 3.0 ? TEXT : _base;
        if (_each > 0)
        {
            const int band = static_cast<int>(std::floor(ahead / _each)) + 2;
            c = band >= 0 && band < 4 ? SHEEN_COLOURS[band] : _base;
        }
        if (cell == " ")
        {
            c = runColour; // a gap joins whatever run it's in
        }
        if (c != runColour && !run.empty())
        {
            _r.add(run, runColour);
            run.clear();
        }
        runColour = c;
        run += cell;
        ++x;
    }
    if (!run.empty())
    {
        _r.add(run, runColour);
    }
}

// The swirl from the row's current width (or _from) up to column _to: a
// spiral around the middle of a _cols by _rows screen, turning with the
// view's phase. Cells are twice as tall as wide, so rows count double.
void addSwirl(Row &_r, const View &_v, int _y, int _from, int _to, int _cols, int _rows)
{
    _r.pad(std::max(_r.w, _from));
    const int to = std::min(_to, _cols - 1);
    const double cx = _cols / 2.0;
    const double cy = _rows / 2.0;
    std::string run;
    int runColour = -1;
    for (int x = _r.w; x < to; ++x)
    {
        const double dx = x - cx;
        const double dy = (_y - cy) * 2.0;
        const double a = std::atan2(dy, dx);
        const double rr = std::sqrt(dx * dx + dy * dy);
        const double v = std::sin(3.0 * a + rr * 0.2 - _v.swirl) +
                         0.5 * std::sin(dx * 0.06 + dy * 0.09 + _v.swirl * 0.7);
        const char *glyph = v > 1.4 ? "\xE2\x96\x91" : v > 1.2 ? ":" : v > 1.0 ? "." : " ";
        const int c = std::sin(a + rr * 0.04 - _v.swirl * 0.5) > 0 ? SWIRL_A : SWIRL_B;
        if (c != runColour && !run.empty())
        {
            _r.add(run, runColour);
            run.clear();
        }
        runColour = c;
        run += glyph;
    }
    if (!run.empty())
    {
        _r.add(run, runColour);
    }
}

// The quiet body while the clock runs, with the sheen and the swirl. The same
// layout as quietBody's, centred by hand so each row knows where it is.
std::vector<std::string> animatedBody(const View &_v, int _cols, int _rows,
                                      const std::string &_value, const std::string &_widest,
                                      int _scale, int _zc, const QuietBand &_qb,
                                      const Readout &_readout, const Step *_step)
{
    const int weightRows = _scale > 0 ? hugeRows(_scale) : 1;
    const int n = weightRows + 1 + (hasChase(_v) ? 1 : 0) + 1 +
                  static_cast<int>(_readout.rows.size()) + (_step != nullptr ? 1 : 0);
    const int top = std::max(0, (_rows - n) / 2);
    std::vector<std::string> out;
    int y = 0;
    auto swirlRow = [&]()
    {
        Row r(_v.mode);
        addSwirl(r, _v, y++, 1, _cols, _cols, _rows);
        out.push_back(r.finish(_cols));
    };
    for (int i = 0; i < top; ++i)
    {
        swirlRow();
    }
    if (_scale > 0)
    {
        const int blockW = hugeWidth(_widest, _scale);
        const int w = hugeWidth(_value, _scale);
        const int left = std::max(0, (_cols - blockW) / 2) + (blockW - w);
        const auto glyphs = hugeNumber(_value, _scale);
        for (int i = 0; i < static_cast<int>(glyphs.size()); ++i)
        {
            Row r(_v.mode);
            addSwirl(r, _v, y, 1, left - 2, _cols, _rows);
            r.pad(left);
            addSheened(r, glyphs[static_cast<std::size_t>(i)], _zc,
                       sheenAt(_v.animT, i, weightRows, w));
            addSwirl(r, _v, y++, left + w + 2, _cols, _cols, _rows);
            out.push_back(r.finish(_cols));
        }
    }
    else
    {
        Row r(_v.mode);
        r.add(" ");
        r.add(_value + " g", _zc);
        out.push_back(r.finish(_cols));
        ++y;
    }
    out.push_back(bandRow(_v, _cols, "", false, _qb.colour, _qb.fill));
    ++y;
    if (hasChase(_v))
    {
        out.push_back(chaseRow(_v, _cols));
        ++y;
    }
    if (_v.guide.empty())
    {
        swirlRow();
    }
    else
    {
        out.push_back(centredRow(_v, _cols, _v.guide, TEXT)); // the guide: what to do now
        ++y;
    }
    for (const auto &[l, r] : _readout.rows)
    {
        out.push_back(sidesRow(_v, _cols, _rows, y++, l, r, true));
    }
    if (_step != nullptr)
    {
        Row r(_v.mode);
        r.add(" ");
        r.add(stepPrompt(_v, *_step, false), TEXT);
        out.push_back(r.finish(_cols));
        ++y;
    }
    while (static_cast<int>(out.size()) < _rows)
    {
        swirlRow();
    }
    out.resize(static_cast<std::size_t>(std::max(0, _rows)));
    return out;
}

// The quiet screen's body, the default: the weight, the band across the
// whole width, the chase under it, and under them, big, the clock and what's
// left to go, with the
// coffee and the word for it under them; and a profile's current step.
// Nothing a colleague has to read; v shows the rest.
std::vector<std::string> quietBody(const View &_v, int _cols, int _rows)
{
    const bool dosing = !brewStarted(_v);
    const std::string value = _v.hasReading ? gramsText(dosing ? _v.net : _v.water) : "---";
    const Zone zone = zoneFor(_v.water, _v.target, _v.toleranceG);
    const int zc = dosing ? COFFEE : zoneColour(zone);
    const Step *step = currentStep(_v);

    // The band, the chase and the gap under them, and the step; the readout
    // and the weight share the rest.
    const int fixed = 1 + (hasChase(_v) ? 1 : 0) + 1 + (step != nullptr ? 1 : 0);
    const std::string widest = value.size() > 5 ? value : std::string("888.8");
    QuietBand qb = quietBand(_v, zone);
    qb.caption = chaseCaption(_v, zone, qb.caption);
    const Scales scales =
        quietScales(widest, clockLabel(_v.elapsed), qb.figure + qb.unit, _cols, _rows, fixed);

    // The clock: bright while it runs; when done, green in the finish window.
    int clockColour = DIM;
    if (_v.phase == Phase::Brewing)
    {
        clockColour = TEXT;
    }
    else if (_v.phase == Phase::Done)
    {
        const bool inWindow = _v.finishToS > 0.0 && _v.elapsed >= _v.finishFromS - 1e-9 &&
                              _v.elapsed <= _v.finishToS + 1e-9;
        clockColour = inWindow ? GREEN : TEXT;
    }
    const Readout ro = readout(_v, qb, scales.readout, clockColour);

    if (_v.phase == Phase::Brewing && _v.animate)
    {
        return animatedBody(_v, _cols, _rows, value, widest, scales.weight, zc, qb, ro, step);
    }

    std::vector<std::string> out;
    addWeight(out, _v, _cols, value, widest, scales.weight, zc);
    out.push_back(bandRow(_v, _cols, "", false, qb.colour, qb.fill));
    if (hasChase(_v))
    {
        out.push_back(chaseRow(_v, _cols));
    }
    out.push_back(_v.guide.empty() ? textkit::emptyRow(_cols, _v.mode)
                                   : centredRow(_v, _cols, _v.guide, TEXT));
    for (const auto &[l, r] : ro.rows)
    {
        out.push_back(sidesRow(_v, _cols, _rows, 0, l, r, false));
    }
    if (step != nullptr)
    {
        Row r(_v.mode);
        r.add(" ");
        r.add(stepPrompt(_v, *step, false), TEXT);
        out.push_back(r.finish(_cols));
    }
    centre(out, _v, _cols, _rows);
    return out;
}

// A rolling list: the chosen entry sits in the middle in big glyphs, the
// others smaller and dim above and below, each with a line of text under it,
// and the list rolls (_scroll) to bring the chosen one to the middle. It
// moves like the brew screen: the sheen crosses the chosen entry (in
// colours, its letters being white), the swirl turns around the list.
// _headline, when there is one, stays on top.
struct RollItem
{
    std::string big;   // in the huge font
    std::string label; // under it
    bool dim = false;  // grey even when chosen: a recent timer, as on a phone
    // A name among numbers (PIZZA's rising): it doesn't set the list's size,
    // and is drawn smaller where it is too wide for it.
    bool fitted = false;
    // A muted timer: a speaker with a cross beside its big letters, the
    // cross alone after plain text, and where there's no room beside the
    // letters the word under them.
    bool muted = false;
};

// The size a list's chosen entry is drawn at: as big as a third of the
// screen allows, with _edge columns to spare around the widest entry. 0:
// plain text.
int rollScale(const std::vector<RollItem> &_items, int _cols, int _rows, int _edge)
{
    std::string widest;
    for (const RollItem &it : _items)
    {
        // As drawn, not in bytes: Æ, Ø and Å take two.
        if (!it.fitted && hugeWidth(it.big, 1) > hugeWidth(widest, 1))
        {
            widest = it.big;
        }
    }
    return std::min(3, hugeScaleFor(widest, _cols - _edge, _rows / 3));
}

// The size one entry is drawn at in a list of size _scale: the list's, or
// for a fitted name the biggest up to it that fits.
int entryScale(const RollItem &_it, int _scale, int _cols, int _rows, int _edge)
{
    return _it.fitted ? std::min(_scale, hugeScaleFor(_it.big, _cols - _edge, _rows / 3)) : _scale;
}

std::vector<std::string> rollingList(const View &_v, int _cols, int _rows,
                                     const std::vector<RollItem> &_items, int _index,
                                     double _scroll, const std::string &_headline,
                                     bool _even = false, int _gap = 3, bool _brightLabels = false,
                                     const std::string &_subline = "", int _edge = 8)
{
    // _gap: rows between entries (the timer list sits closer than the sizes).
    // _brightLabels: the labels white, the chosen one brightest (the timers').
    // _subline: a line under the headline that stays (a recipe's amounts,
    // where there is no room for them beside the list).
    // _edge: columns to spare around the widest entry.
    const int count = static_cast<int>(_items.size());
    std::vector<std::string> out;
    if (count == 0 || _cols <= 0 || _rows <= 0)
    {
        centre(out, _v, _cols, _rows);
        return out;
    }
    // The middle one as big as a third of the screen allows; its neighbours
    // one size down, or plain text when there's no smaller size.
    const int big = rollScale(_items, _cols, _rows, _edge);
    // _even: names too long to have a size to spare. Every entry is the same
    // size, close together, and the chosen one is the bright one with a bar
    // under it, where a label would have been.
    const int small = _even ? big : std::max(0, big - 1);
    const int bigRows = big > 0 ? hugeRows(big) : 1;
    const int smallRows = small > 0 ? hugeRows(small) : 1;
    const int pitch = _even ? bigRows + 1 : (bigRows + smallRows + 1) / 2 + _gap;
    const double scroll = _scroll < 0.0 ? _index : _scroll;
    const int middle = _rows / 2;

    // What each row holds: at most one row of one entry.
    struct Piece
    {
        bool used = false;
        bool glyphs = false; // big glyphs, or a line of text
        int left = 0;
        std::string text;
        int width = 0;
        int colour = DIM;
        bool chosen = false;
        int glyphRow = 0;
        int glyphRows = 1;
        int scale = 0; // of the big glyphs
        // A muted one's mark, after the text: the speaker in the entry's
        // colour, then the cross in red.
        std::string speaker;
        std::string cross;
        int markWidth = 0;
    };
    std::vector<Piece> pieces(static_cast<std::size_t>(_rows));
    auto place = [&](int _k, bool _big)
    {
        const double d = _k - scroll;
        if ((std::fabs(d) < 0.5) != _big)
        {
            return;
        }
        const RollItem &it = _items[static_cast<std::size_t>(_k)];
        const int scale = entryScale(it, _big ? big : small, _cols, _rows, _edge);
        const int h = scale > 0 ? hugeRows(scale) : 1;
        const bool chosen = _k == _index;
        const std::vector<std::string> glyphs =
            scale > 0 ? hugeNumber(it.big, scale)
                      : std::vector<std::string>{(chosen ? "> " : "  ") + it.big};
        const int w = textkit::displayWidth(glyphs.front());
        // The mark hangs to the right of the title, which stays where it is.
        const int markWidth =
            scale > 0 ? 2 * scale + hugeWidth(HUGE_SPEAKER, scale) + hugeWidth(HUGE_CROSS, scale)
                      : 2;
        const bool marked = it.muted && std::max(1, (_cols - w) / 2) + w + markWidth <= _cols;
        const std::vector<std::string> speaker =
            marked && scale > 0 ? hugeNumber(HUGE_SPEAKER, scale) : std::vector<std::string>{};
        const std::vector<std::string> cross =
            marked && scale > 0 ? hugeNumber(HUGE_CROSS, scale) : std::vector<std::string>{};
        const int top = middle + static_cast<int>(std::lround(d * pitch)) - (h + 1) / 2;
        for (int i = 0; i <= h; ++i) // the glyph rows, then the label
        {
            const int row = top + i;
            if (row < (_headline.empty() ? 0 : _subline.empty() ? 2 : 3) || row >= _rows)
            {
                continue;
            }
            Piece &p = pieces[static_cast<std::size_t>(row)];
            p.used = true;
            p.chosen = chosen;
            if (i < h)
            {
                p.glyphs = scale > 0;
                p.text = glyphs[static_cast<std::size_t>(i)];
                p.width = w;
                p.colour = chosen && !it.dim ? TEXT : DIM;
                p.glyphRow = i;
                p.glyphRows = h;
                p.scale = scale;
                p.speaker.clear();
                p.cross.clear();
                p.markWidth = marked ? markWidth : 0;
                if (marked && scale > 0)
                {
                    p.speaker = std::string(static_cast<std::size_t>(2 * scale), ' ') +
                                speaker[static_cast<std::size_t>(i)];
                    p.cross = cross[static_cast<std::size_t>(i)];
                }
                else if (marked)
                {
                    p.cross = std::string(" ") + HUGE_CROSS;
                }
            }
            else if (_even)
            {
                if (!chosen)
                {
                    p.used = false; // only the chosen one has its bar
                    continue;
                }
                p.glyphs = false;
                p.text.clear();
                for (int c = 0; c < w; ++c)
                {
                    p.text += "\xE2\x96\x80"; // ▀
                }
                p.width = w;
                p.colour = KEY;
            }
            else
            {
                p.glyphs = false;
                p.text = it.label + (it.muted && !marked ? " \xC2\xB7 muted" : "");
                p.width = textkit::displayWidth(p.text);
                p.colour = _brightLabels ? (chosen ? SHEEN : TEXT) : chosen ? COFFEE : DIM;
                p.markWidth = 0;
            }
            p.left = std::max(1, (_cols - p.width) / 2);
        }
    };
    for (int k = 0; k < count; ++k)
    {
        place(k, false);
    }
    for (int k = 0; k < count; ++k)
    {
        place(k, true); // the one in the middle goes on top
    }

    for (int y = 0; y < _rows; ++y)
    {
        if (y == 0 && !_headline.empty())
        {
            out.push_back(centredRow(_v, _cols, _headline, TITLE));
            continue;
        }
        if (y == 1 && !_headline.empty() && !_subline.empty())
        {
            out.push_back(centredRow(_v, _cols, _subline, TEXT));
            continue;
        }
        const Piece &p = pieces[static_cast<std::size_t>(y)];
        Row r(_v.mode);
        if (!p.used)
        {
            if (_v.animate)
            {
                addSwirl(r, _v, y, 1, _cols, _cols, _rows);
            }
            out.push_back(r.finish(_cols));
            continue;
        }
        if (_v.animate)
        {
            addSwirl(r, _v, y, 1, p.left - 2, _cols, _rows);
        }
        r.pad(p.left);
        if (p.glyphs && p.chosen && _v.animate && p.colour == TEXT)
        {
            // White letters: the sheen is a shade, wider on bigger letters,
            // and starting far enough off for its lean.
            const int each = p.scale + 1;
            const double reach = 2.0 * each + 1.0 + (p.glyphRows - 1) * LIST_SHEEN_LEAN;
            addSheened(r, p.text, p.colour,
                       sheenAt(_v.animT, p.glyphRow, p.glyphRows, p.width, LIST_SHEEN_LEAN, reach),
                       each);
        }
        else if (p.glyphs && p.chosen && _v.animate)
        {
            // A dim entry is grey: the white stripe shows on it.
            addSheened(r, p.text, p.colour, sheenAt(_v.animT, p.glyphRow, p.glyphRows, p.width));
        }
        else
        {
            r.add(p.text, p.colour);
        }
        if (p.markWidth > 0)
        {
            r.add(p.speaker, p.colour);
            r.add(p.cross, RED);
        }
        if (_v.animate)
        {
            addSwirl(r, _v, y, p.left + p.width + p.markWidth + 3, _cols, _cols, _rows);
        }
        out.push_back(r.finish(_cols));
    }
    return out;
}

// Before each brew: the sizes. For the barista the numbers and the coffee
// each takes; in the guide a question on top, a big g after each number and
// what the size amounts to. RATIO is a word, with the ratio under it.
std::vector<std::string> sizeBody(const View &_v, int _cols, int _rows)
{
    std::vector<RollItem> items;
    for (const View::Size &sz : _v.sizes)
    {
        if (sz.byRatio)
        {
            items.push_back({"RATIO", printf1("%g", RATIO_COFFEE_G) + " g to " +
                                          printf1("%g", RATIO_WATER_G) + " g"});
            continue;
        }
        const std::string coffee =
            printf1("%g", sz.doseMinG) + "-" + printf1("%g", sz.doseMaxG) + " g";
        if (_v.wife)
        {
            items.push_back(
                {printf1("%g", sz.waterG) + "g",
                 (sz.blurb.empty() ? std::string() : sz.blurb + ", ") + coffee + " of beans"});
        }
        else
        {
            items.push_back({printf1("%g", sz.waterG), coffee});
        }
    }
    return rollingList(_v, _cols, _rows, items, _v.sizeIndex, _v.sizeScroll,
                       _v.wife ? "HOW MUCH COFFEE?" : "");
}

// First of all: who is brewing.
std::vector<std::string> modeBody(const View &_v, int _cols, int _rows)
{
    const std::vector<RollItem> items = {
        {"BARISTA", "just the numbers"},
        {"WIFE", "step by step, no thinking required"},
    };
    return rollingList(_v, _cols, _rows, items, _v.modeIndex, _v.modeScroll,
                       "WHO'S MAKING THE COFFEE?");
}

// Above it all: coffee, the timer, baking, music or the scale.
std::vector<std::string> activityBody(const View &_v, int _cols, int _rows)
{
    const std::vector<RollItem> items = {
        {"COFFEE", "the brew"},
        {"TIMER", "timers and a stopwatch"},
        {"BAKING", "recipes and their steps"},
        {"MUSIC", "your Sonos favorites and playlists"},
        {"SCALE", "just the weight"},
    };
    return rollingList(_v, _cols, _rows, items, _v.activityIndex, _v.activityScroll, "WHAT'S ON?");
}

// SCALE: the weight of the scale in use, to read from across the kitchen,
// and nothing else (docs/superpowers/specs/2026-12-21-scale-mode-design.md).
std::vector<std::string> scaleBody(const View &_v, int _cols, int _rows)
{
    std::vector<std::string> out;
    auto blank = [&] { out.push_back(textkit::emptyRow(_cols, _v.mode)); };
    out.push_back(centredRow(_v, _cols, "SCALE", TITLE));
    blank();
    if (!_v.connected)
    {
        // No weight, rather than the last one as if it were live.
        out.push_back(centredRow(_v, _cols, _v.link.empty() ? "no scale" : _v.link, TEXT));
        blank();
        out.push_back(centredRow(_v, _cols, "d chooses the scale", DIM));
        centre(out, _v, _cols, _rows);
        return out;
    }
    const std::string value = _v.hasReading ? gramsText(_v.net) : "-";
    // Sized for 8888.8, so the digits keep their size as the weight grows,
    // and right-aligned in that, so the point stays put. " g" goes beside.
    const std::string widest = value.size() > 6 ? value : std::string("8888.8");
    const int scale = std::min(4, hugeScaleFor(widest, _cols - 10, _rows - 4));
    if (scale <= 0)
    {
        out.push_back(centredRow(_v, _cols, value + " g", TEXT));
        centre(out, _v, _cols, _rows);
        return out;
    }
    const int blockW = hugeWidth(widest, scale);
    const int left = std::max(0, (_cols - blockW - 2) / 2) + (blockW - hugeWidth(value, scale));
    const std::vector<std::string> glyphs = hugeNumber(value, scale);
    for (std::size_t i = 0; i < glyphs.size(); ++i)
    {
        Row r(_v.mode);
        r.pad(std::max(0, left));
        r.add(glyphs[i], TEXT);
        if (i + 1 == glyphs.size())
        {
            r.add(" g", DIM);
        }
        out.push_back(r.finish(_cols));
    }
    centre(out, _v, _cols, _rows);
    return out;
}

// The timers, as on a phone: the running ones counting down, a time of your
// own, the stopwatch, and the recent ones in grey. The steps of a bake are
// the baking mode's.
std::vector<std::string> timerBody(const View &_v, int _cols, int _rows)
{
    const std::string dot = " \xC2\xB7 ";
    std::vector<RollItem> items;
    if (_v.stopwatch)
    {
        items.push_back({kitchen::formatElapsed(_v.wallNow - _v.stopwatch->startedAt),
                         _v.stopwatch->name + dot + "since " + _v.stopwatchSince});
    }
    for (const kitchen::Timer &t : _v.timers)
    {
        RollItem running{kitchen::formatLeft(t.endsAt - _v.wallNow),
                         t.step + dot + kitchen::formatLength(t.lengthS / 60)};
        running.muted = t.muted;
        items.push_back(running);
    }
    // m on it makes the next one a muted one: marked here before it starts.
    RollItem fresh{"NEW TIMER", kitchen::formatLength(_v.newMinutes)};
    fresh.muted = _v.newMuted;
    items.push_back(fresh);
    if (!_v.stopwatch)
    {
        items.push_back({"STOPWATCH", "counts up"});
    }
    for (const kitchen::RecentTimer &r : _v.recents)
    {
        RollItem recent{kitchen::formatLeft(r.minutes * 60.0),
                        r.title + dot + kitchen::formatLength(r.minutes), true};
        recent.muted = r.muted;
        items.push_back(recent);
    }
    return rollingList(_v, _cols, _rows, items, _v.timerIndex, _v.timerScroll, "TIMERS", false, 2,
                       true);
}

// Baking's recipes, SOURDOUGH and PIZZA, and the way to the phone's DOUGHS.
std::vector<std::string> bakingBody(const View &_v, int _cols, int _rows)
{
    std::vector<RollItem> items(BAKING_RECIPES);
    items[BAKING_SOURDOUGH] = {"SOURDOUGH", "by baker's percentages"};
    items[BAKING_PIZZA] = {"PIZZA", "by the dough ball"};
    items[BAKING_DOUGHS] = {"DOUGHS", "the iPhone's: now, waiting and the bakes"};
    return rollingList(_v, _cols, _rows, items, _v.bakingIndex, _v.bakingScroll,
                       "WHAT ARE WE BAKING?");
}

// MUSIC's list: the Sonos favorites, then the Sonos playlists, in the big
// font's letters, then STOP.
// Until the speakers answer it says it is asking; with none saved, how to
// save one; when they can't be asked, why.
std::vector<std::string> musicBody(const View &_v, int _cols, int _rows)
{
    const std::string headline = "WHAT ARE WE PLAYING?";
    if (!_v.favorites.empty())
    {
        std::vector<RollItem> items;
        for (const kitchen::Favorite &f : _v.favorites)
        {
            // In letters the big font has: "Børn" as BØRN, not B RN.
            const std::string name = hugeText(f.name);
            items.push_back({name.empty() ? "FAVORITE" : name, ""});
        }
        items.push_back({"STOP", ""});
        const int cursor = std::clamp(_v.musicIndex, 0, static_cast<int>(items.size()) - 1);
        return rollingList(_v, _cols, _rows, items, cursor, _v.musicScroll, headline, true);
    }
    std::vector<std::string> out;
    out.push_back(centredRow(_v, _cols, headline, TITLE));
    out.push_back(textkit::emptyRow(_cols, _v.mode));
    if (_v.musicLooking)
    {
        const int dots = _v.animate ? static_cast<int>(_v.animT * 2.0) % 4 : 3;
        out.push_back(centredRow(_v, _cols,
                                 "asking the speakers for the favorites and playlists" +
                                     std::string(static_cast<std::size_t>(dots), '.') +
                                     std::string(static_cast<std::size_t>(3 - dots), ' '),
                                 TEXT));
    }
    else if (!_v.musicProblem.empty())
    {
        out.push_back(centredRow(_v, _cols, _v.musicProblem, TEXT));
    }
    else
    {
        out.push_back(centredRow(_v, _cols, "No Sonos favorites or playlists yet.", TEXT));
        out.push_back(textkit::emptyRow(_cols, _v.mode));
        out.push_back(centredRow(
            _v, _cols, "Save a favorite or make a playlist in the Sonos app, and it shows up here.",
            DIM));
    }
    centre(out, _v, _cols, _rows);
    return out;
}

// SOURDOUGH: the flour and water to set, the amounts they make always in
// view, and the steps. The bake's running step shows its countdown, as
// TIMERS shows a running timer.
std::vector<std::string> sourdoughBody(const View &_v, int _cols, int _rows)
{
    using kitchen::BakeStep;
    const std::string dot = " \xC2\xB7 ";
    const kitchen::Bake &b = _v.bake;
    std::vector<RollItem> items = {
        {std::to_string(b.flourG) + " g", "flour"},
        {std::to_string(b.waterPct) + " %",
         "water" + dot + std::to_string(kitchen::amounts(b.flourG, b.waterPct).waterG) + " g"},
    };
    const std::optional<std::size_t> running = kitchen::bakeTimer(_v.timers);
    for (int k = 0; k < kitchen::BAKE_STEPS; ++k)
    {
        const auto step = static_cast<BakeStep>(k);
        if (running && kitchen::bakeStepOf(_v.timers[*running].step) == step)
        {
            const kitchen::Timer &t = _v.timers[*running];
            items.push_back({kitchen::formatLeft(t.endsAt - _v.wallNow),
                             t.step + dot + kitchen::formatLength(t.lengthS / 60)});
            continue;
        }
        std::string label = kitchen::formatLength(kitchen::stepMinutes(step));
        if (step == BakeStep::CoilFold && b.folds > 0)
        {
            label += dot + std::to_string(b.folds) + " done";
        }
        if (step == BakeStep::ColdRetard)
        {
            label = "the folds are done";
        }
        items.push_back({kitchen::stepName(step), label});
    }
    // Martin, of the amounts in digits three rows tall: "The font is too
    // large. Bring back the original font size, like it was." The recipe
    // is a line of plain text under the headline.
    return rollingList(_v, _cols, _rows, items, _v.doughIndex, _v.doughScroll, "SOURDOUGH", false,
                       2, true, kitchen::partsLine(kitchen::amountsParts(b.flourG, b.waterPct)));
}

// PIZZA: the balls, the weight of each, the water and the rising to set,
// then what the rising uses of the flour and the salt, and the recipe they
// make always in view, as SOURDOUGH's amounts are
// (docs/superpowers/specs/2026-12-22-pizza-mode-design.md and
// 2026-12-22-shine-column-and-shares-design.md).
std::vector<std::string> pizzaBody(const View &_v, int _cols, int _rows)
{
    const std::string dot = " \xC2\xB7 ";
    const kitchen::Pizza &p = _v.pizzaDough;
    // A share's line says its weight as the recipe does: from the same list.
    const std::vector<kitchen::Part> parts = kitchen::pizzaParts(p);
    const auto weighs = [&](const std::string &_name)
    {
        for (const kitchen::Part &part : parts)
        {
            if (part.name == _name)
            {
                return _name + dot + part.grams + " g";
            }
        }
        return _name;
    };
    std::vector<RollItem> items;
    for (const kitchen::PizzaLine line : kitchen::pizzaLines(p))
    {
        switch (line)
        {
        case kitchen::PizzaLine::Balls:
            items.push_back({std::to_string(p.balls), p.balls == 1 ? "ball" : "balls"});
            break;
        case kitchen::PizzaLine::Weight:
            items.push_back({std::to_string(p.ballG) + " g",
                             "each" + dot + std::to_string(kitchen::doughG(p)) + " g of dough"});
            break;
        case kitchen::PizzaLine::Water:
        {
            // A share of the flour weighed. The sourdough brings water and
            // flour of its own: what the dough comes to with them.
            std::string label = weighs("water");
            if (kitchen::sourdoughOf(p) > 0)
            {
                label += dot + std::to_string(kitchen::doughHydrationPct(p)) +
                         " % counting the sourdough";
            }
            items.push_back({std::to_string(p.waterPct) + " %", label});
            break;
        }
        case kitchen::PizzaLine::Rising:
            // The numbers set the list's size, not the name.
            items.push_back({kitchen::risingName(p.rising), kitchen::risingAdds(p), false, true});
            break;
        case kitchen::PizzaLine::Sourdough:
            items.push_back(
                {kitchen::shareText(kitchen::sourdoughOf(p), 0) + " %", weighs("sourdough")});
            break;
        case kitchen::PizzaLine::DryYeast:
            items.push_back(
                {kitchen::shareText(kitchen::dryYeastOf(p), 2) + " %", weighs("dry yeast")});
            break;
        case kitchen::PizzaLine::Salt:
            items.push_back({kitchen::shareText(p.saltShare, 1) + " %", weighs("salt")});
            break;
        }
    }
    // The hybrid has a line more than the others: a cursor left past the
    // end stands on the last.
    const int last = static_cast<int>(items.size()) - 1;
    return rollingList(_v, _cols, _rows, items, std::clamp(_v.pizzaIndex, 0, last),
                       std::min(_v.pizzaScroll, static_cast<double>(last)), "PIZZA", false, 2, true,
                       kitchen::partsLine(parts));
}

// A timer has ended: its name, as big as it goes, over whatever was open.
std::vector<std::string> doneBody(const View &_v, int _cols, int _rows)
{
    std::string label = "is done \xC2\xB7 " + kitchen::formatLength(_v.done.lengthS / 60);
    if (!_v.doneStarted.empty())
    {
        label += ", started " + _v.doneStarted;
    }
    if (_v.done.muted)
    {
        label += " \xC2\xB7 muted"; // why the speakers are silent
    }
    std::string headline = _v.done.late ? "ENDED WHILE THE CONSOLE WAS OFF" : "TIME'S UP";
    if (_v.done.phone != kitchen::PhoneTold::Fine)
    {
        headline += _v.done.phone == kitchen::PhoneTold::Trying
                        ? " \xC2\xB7 THE PHONE ISN'T TOLD YET"
                        : " \xC2\xB7 THE PHONE WASN'T TOLD";
    }
    // Its message under the headline, as the speakers said it.
    return rollingList(_v, _cols, _rows, {{_v.done.step, label}}, 0, 0.0, headline, false, 3, false,
                       _v.done.message);
}

// A guide card: the step's number, big, and one thing to do, a sentence a line.
std::vector<std::string> cardBody(const View &_v, int _cols, int _rows)
{
    std::vector<std::string> sentences;
    std::string rest = _v.card;
    for (std::size_t at = rest.find(". "); at != std::string::npos; at = rest.find(". "))
    {
        sentences.push_back(rest.substr(0, at + 1));
        rest = rest.substr(at + 2);
    }
    if (!rest.empty())
    {
        sentences.push_back(rest);
    }
    const std::string number = std::to_string(_v.cardNumber);
    const int scale = std::min(2, hugeScaleFor(number, _cols / 2, _rows / 3));

    std::vector<std::string> content;
    if (scale > 0)
    {
        const int w = hugeWidth(number, scale);
        const int rows = hugeRows(scale);
        int i = 0;
        for (const std::string &g : hugeNumber(number, scale))
        {
            Row r(_v.mode);
            r.pad(std::max(0, (_cols - w) / 2));
            if (_v.animate)
            {
                addSheened(r, g, COFFEE, sheenAt(_v.animT, i, rows, w));
            }
            else
            {
                r.add(g, COFFEE);
            }
            content.push_back(r.finish(_cols));
            ++i;
        }
    }
    content.push_back(
        centredRow(_v, _cols, "STEP " + number + " OF " + std::to_string(_v.cardCount), TITLE));
    content.push_back(textkit::emptyRow(_cols, _v.mode));
    for (const std::string &sentence : sentences)
    {
        content.push_back(centredRow(_v, _cols, sentence, TEXT));
    }

    const int top = std::max(0, (_rows - static_cast<int>(content.size())) / 2);
    std::vector<std::string> out;
    for (int y = 0; y < _rows; ++y)
    {
        const int i = y - top;
        if (i >= 0 && i < static_cast<int>(content.size()))
        {
            out.push_back(content[static_cast<std::size_t>(i)]);
            continue;
        }
        Row r(_v.mode);
        if (_v.animate)
        {
            addSwirl(r, _v, y, 1, _cols, _cols, _rows);
        }
        out.push_back(r.finish(_cols));
    }
    return out;
}

std::vector<Line> helpLines()
{
    std::vector<Line> out;
    out.push_back(Line().add("HELP", TITLE));
    out.emplace_back();
    auto key = [&](const char *_k, const char *_what)
    { out.push_back(Line().add(textkit::padDisplay(_k, 12), KEY).add(_what, TEXT)); };
    key("Space", "the next thing: the coffee is in, start, a step is done, stop (Enter too)");
    key("t", "tare: zero the empty scale (not while the clock runs)");
    key("p", "profiles");
    key("c", "config: the settings");
    key("k", "calibrate: the scale against a known weight");
    key("d", "devices: choose the scale, from the ones in range");
    key("i", "info: telemetry, the figures about the scale and its link");
    key("b", "hold: batteries: the scale's, and AirPods nearby");
    key("v", "verbose: every word on the brew screen, or just the numbers");
    key("Left Right", "NEW TIMER's time, BAKING's amounts; at Christmas before a brew, catch the "
                      "presents");
    key("h", "this help (? too)");
    key("Esc", "back: close this, cancel a command, a screen back; on the top, sleep");
    out.emplace_back();
    out.push_back(Line().add("Commands: type / and then", DIM));
    key("/tare", "zero the scale and start over; /start and /stop run the clock by hand");
    key("/profile", "[number | name] pick a profile, or list them");
    key("/set", "<key> <value> change one, e.g. /set voice en; /settings shows them all");
    key("/calibrate", "[grams] set the scale from a known weight; /check <grams> only weighs it");
    key("/timer", "<minutes> [da|en] <title>[: message], e.g. /timer 20 da skole: Nu skal I gaa");
    key("/stopwatch", "[name] one that counts up");
    key("/flour 500", "SOURDOUGH's flour in grams; /water 75, its water in percent");
    key("/music", "[number | name | stop | louder | quieter] the Sonos favorites and playlists");
    key("/ntfy test", "a push to the phone (/set ntfy <topic>); /sonos test, the speakers");
    key("/quit", "leave");
    return out;
}

std::vector<Line> settingsLines(const View &_v)
{
    // By key, not by position: a key added in the middle mustn't shift the
    // descriptions of the ones after it.
    static const std::pair<const char *, const char *> ABOUT[] = {
        {"auto-start", "start the clock on the first water"},
        {"start-threshold", "grams of water that count as the first"},
        {"dose-min", "smallest accepted coffee dose"},
        {"dose-max", "largest accepted coffee dose"},
        {"water", "a free brew's target"},
        {"tolerance", "green within this either side of a target"},
        {"calibration", "counts per kg: device, or a number"},
        {"profile", "the profile to start with"},
        {"saver-after", "the screensaver after this many unused minutes; 0 never"},
        {"saver-disconnect", "let go of the Gina in the screensaver; then a tap wakes it"},
        {"sleep-after", "screen off after this many unused minutes; 0 never"},
        {"backlight", "auto, none, or a /sys/class/backlight path"},
        {"pour-goal", "the window to have all the water in, for fireworks; off"},
        {"finish-goal", "the window to finish the brew in; off"},
        {"guide", "ask Barista or Wife first, and guide the Wife; off: the sizes"},
        {"theme", "seasonal: Christmas, with fireworks at New Year; or one; none"},
        {"scale", "the scale to connect to; d picks one"},
        {"scale-name", "what that scale calls itself"},
        {"ntfy", "the ntfy.sh topic for a push when a timer ends"},
        {"sonos", "speakers that chime when a timer ends: names, or all"},
        {"voice", "da or en: the alarm's voice, unless dk or en says"},
        {"weather", "the town the top bar's weather is for, or lat,lon; none"},
        {"proofing", "the computer the proofing box's temperature is on; none"},
    };
    auto about = [](const std::string &_key) -> const char *
    {
        for (const auto &[k, text] : ABOUT)
        {
            if (_key == k)
            {
                return text;
            }
        }
        return "";
    };
    // No blank line under the title: a row for every key, and the hints,
    // fill the kitchen's 30 rows.
    std::vector<Line> out;
    out.push_back(Line().add("SETTINGS", TITLE));
    const auto &keys = settingKeys();
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        out.push_back(Line()
                          .add(textkit::padDisplay(keys[i], 17), KEY)
                          .add(textkit::padDisplay(settingValue(_v.settings, keys[i]), 26), TEXT)
                          .add(about(keys[i]), DIM));
    }
    // No blank line above the hints, and one line for both: a row for every
    // key leaves no more room on 30 rows (the kitchen's screen).
    out.push_back(Line()
                      .add("/set <key> <value> changes one, ", DIM)
                      .add("Left Right", KEY)
                      .add(" the theme. Saved to " + _v.settingsPath, DIM));
    Line hot;
    for (const auto &[k, what] :
         {std::pair{"d", "scale"}, std::pair{"k", "calibrate"}, std::pair{"i", "telemetry"}})
    {
        hot.add(k, KEY).add(std::string(" ") + what + "   ", DIM);
    }
    out.push_back(hot.add("(from any screen)", DIM));
    return out;
}

// i: the figures the brew screens have no room for.
std::vector<Line> telemetryLines(const View &_v)
{
    std::vector<Line> out;
    out.push_back(Line().add("TELEMETRY", TITLE));
    out.emplace_back();
    auto row = [&](const char *_what, const std::string &_value)
    { out.push_back(Line().add(textkit::padDisplay(_what, 12), KEY).add(_value, TEXT)); };
    row("scale", _v.scaleName.empty() ? "none chosen" : _v.scaleName);
    row("link", _v.connected ? "connected" : _v.link.empty() ? "not connected" : _v.link);
    row("battery", _v.battery < 0 ? "not known yet"
                                  : std::to_string(_v.battery) + " %" +
                                        (_v.batteryOld ? ", " + ago(_v.batteryAgeS) : ""));
    row("factor", _v.countsPerKg > 0
                      ? std::to_string(_v.countsPerKg) + " counts/kg (" + _v.calibrationFrom + ")"
                      : "none");
    row("reading", _v.hasReading ? gramsText(_v.net) + " g since the zero" : "none yet");
    row("readings", printf1("%.0f", _v.readingsPerS) + " a second");
    row("brews", std::to_string(_v.brews) + ", best run on time " + std::to_string(_v.bestStreak));
    out.emplace_back();
    out.push_back(Line().add("k", KEY).add(" calibrate   ", DIM).add("Esc", KEY).add(" back", DIM));
    return out;
}

// The profiles menu, a rolling list like the sizes: every name in big letters
// (short ones: the hybrids' full names don't fit), the one the marker is on
// bright with a bar under it, the others dim above and below. No small print:
// what a profile is shows once it is picked.
std::vector<std::string> profileBody(const View &_v, int _cols, int _rows)
{
    const auto &all = builtinProfiles();
    int cursor = _v.profileCursor;
    if (cursor < 0)
    {
        cursor = 0; // the free brew, unless a profile is in use
        for (std::size_t i = 0; i < all.size(); ++i)
        {
            if (&all[i] == _v.profile)
            {
                cursor = static_cast<int>(i) + 1;
            }
        }
    }
    auto shout = [](std::string _name)
    {
        const auto colon = _name.find(": ");
        if (colon != std::string::npos)
        {
            _name = _name.substr(colon + 2); // "Hybrid: immersion first" is too long
        }
        for (char &c : _name)
        {
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
        return _name;
    };
    std::vector<RollItem> items;
    items.push_back({"FREE BREW", ""});
    for (const Profile &p : all)
    {
        items.push_back({shout(p.name), ""});
    }
    return rollingList(_v, _cols, _rows, items, cursor, _v.profileScroll, "WHICH BREW?", true);
}

// "Which scale?": the compatible scales in range, a rolling list like the
// profiles. With none found yet it says it is looking, and how to get a
// sleeping scale to show up; where the console can't look at all, why.
std::vector<std::string> deviceBody(const View &_v, int _cols, int _rows)
{
    if (!_v.devices.empty() && _v.deviceProblem.empty())
    {
        std::vector<RollItem> items;
        for (const View::Device &d : _v.devices)
        {
            std::string name = d.name.empty() ? "SCALE" : d.name;
            for (char &c : name)
            {
                c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            }
            items.push_back({name, ""});
        }
        const int cursor = std::clamp(_v.deviceCursor, 0, static_cast<int>(items.size()) - 1);
        return rollingList(_v, _cols, _rows, items, cursor, _v.deviceScroll, "WHICH SCALE?", true);
    }
    std::vector<std::string> out;
    out.push_back(centredRow(_v, _cols, "WHICH SCALE?", TITLE));
    out.push_back(textkit::emptyRow(_cols, _v.mode));
    if (!_v.deviceProblem.empty())
    {
        out.push_back(centredRow(_v, _cols, _v.deviceProblem, TEXT));
    }
    else
    {
        // Three dots that come and go, so it is seen to be alive.
        const int dots = _v.animate ? static_cast<int>(_v.animT * 2.0) % 4 : 3;
        if (!_v.deviceConnected.empty())
        {
            out.push_back(centredRow(_v, _cols, _v.deviceConnected + " is connected.", DIM));
            out.push_back(textkit::emptyRow(_cols, _v.mode));
        }
        out.push_back(
            centredRow(_v, _cols,
                       std::string(_v.deviceConnected.empty() ? "Looking for scales"
                                                              : "Looking for other scales") +
                           std::string(static_cast<std::size_t>(dots), '.') +
                           std::string(static_cast<std::size_t>(3 - dots), ' '),
                       TEXT));
        out.push_back(textkit::emptyRow(_cols, _v.mode));
        out.push_back(centredRow(
            _v, _cols, "A sleeping scale shows up when it wakes: put something on it.", DIM));
    }
    centre(out, _v, _cols, _rows);
    return out;
}

// A number in the big font, centred, with its unit beside the last row; plain
// text where there is no room for big.
void addBig(std::vector<std::string> &_out, const View &_v, int _cols, const std::string &_value,
            const std::string &_unit, int _scale, int _colour)
{
    if (_scale <= 0)
    {
        _out.push_back(centredRow(_v, _cols, _value + " " + _unit, _colour));
        return;
    }
    const auto glyphs = hugeNumber(_value, _scale);
    const int left = std::max(0, (_cols - hugeWidth(_value, _scale)) / 2);
    for (std::size_t i = 0; i < glyphs.size(); ++i)
    {
        Row r(_v.mode);
        r.add(std::string(static_cast<std::size_t>(left), ' '));
        r.add(glyphs[i], _colour);
        if (i + 1 == glyphs.size())
        {
            r.add(" " + _unit, DIM);
        }
        _out.push_back(r.finish(_cols));
    }
}

// "off by -0.5 g (-0.24 %)": a reading against the weight it should be.
std::string offBy(double _measuredG, double _knownG)
{
    char buf[64];
    std::snprintf(buf, sizeof buf, "off by %+.1f g (%+.2f %%)", _measuredG - _knownG,
                  errorPercent(_measuredG, _knownG));
    return buf;
}

// Calibrating, a step to a screen: empty the scale; the known weight against
// what the scale makes of it; what changed.
std::vector<std::string> calibrateBody(const View &_v, int _cols, int _rows)
{
    const View::Calibrate &c = _v.calibrate;
    std::vector<std::string> out;
    auto blank = [&] { out.push_back(textkit::emptyRow(_cols, _v.mode)); };
    auto problem = [&]
    {
        if (!c.problem.empty())
        {
            blank();
            out.push_back(centredRow(_v, _cols, c.problem, RED));
        }
    };
    const std::string reading = _v.hasReading ? gramsText(_v.net) : "-";
    const double known = typedGrams(c.known);
    if (c.blocked)
    {
        out.push_back(centredRow(_v, _cols, "CALIBRATE", TITLE));
        blank();
        out.push_back(centredRow(_v, _cols, c.problem, TEXT));
    }
    else if (c.step == 0)
    {
        const int scale = std::min(3, hugeScaleFor("2000.0", _cols - 8, _rows - 6));
        out.push_back(centredRow(_v, _cols, "CALIBRATE", TITLE));
        blank();
        out.push_back(centredRow(_v, _cols, "Take everything off the scale.", TEXT));
        blank();
        addBig(out, _v, _cols, reading, "g", scale, DIM);
        problem();
    }
    else if (c.step == 1)
    {
        // Two numbers, one over the other, the same size.
        const int scale = std::min(2, hugeScaleFor("2000.0", _cols - 8, (_rows - 8) / 2));
        out.push_back(centredRow(_v, _cols, "KNOWN WEIGHT", TITLE));
        addBig(out, _v, _cols, c.known.empty() ? "0" : c.known, "g", scale,
               c.known.empty() ? TRACK : TEXT);
        blank();
        out.push_back(centredRow(_v, _cols, "THE SCALE READS", TITLE));
        addBig(out, _v, _cols, reading, "g", scale, known > 0.0 ? YELLOW : DIM);
        blank();
        out.push_back(known > 0.0 && _v.hasReading
                          ? centredRow(_v, _cols, offBy(_v.net, known), TEXT)
                          : centredRow(_v, _cols,
                                       "Put a weight you know on the scale. Type what it weighs, "
                                       "in grams.",
                                       DIM));
        problem();
    }
    else
    {
        const int scale = std::min(3, hugeScaleFor("2000.0", _cols - 8, _rows - 8));
        char was[96];
        std::snprintf(was, sizeof was, "It read %.1f g for %.1f g: %s.", c.wasG, known,
                      offBy(c.wasG, known).c_str());
        out.push_back(centredRow(_v, _cols, "CALIBRATED", TITLE));
        blank();
        addBig(out, _v, _cols, reading, "g", scale, GREEN);
        blank();
        out.push_back(centredRow(_v, _cols, was, TEXT));
        out.push_back(
            centredRow(_v, _cols,
                       std::to_string(c.before) + " -> " + std::to_string(_v.countsPerKg) +
                           " counts/kg, kept on this console; the scale isn't written to.",
                       DIM));
    }
    centre(out, _v, _cols, _rows);
    return out;
}

// b, held: the batteries. The scale's, and, under it, any AirPods heard
// nearby in the last ten minutes, newest first, one row a pair.

// " 60 %" for a level, padded to the width of "100 %".
std::string levelText(int _percent)
{
    char text[16];
    std::snprintf(text, sizeof text, "%3d %%", _percent);
    return text;
}

// With AirPods heard: the scale's battery on one row with a bar, and a row
// for each pair under it. Columns from the left edge of a block 76 wide,
// centred: the name, then left, right and the case, whether any of it is
// charging, and how long ago it was heard. A part not known is left blank.
std::vector<std::string> batteriesScreen(const View &_v, int _cols, int _rows)
{
    constexpr int BLOCK_W = 76;
    constexpr int NAME_W = 16;
    const int at = std::max(1, (_cols - BLOCK_W) / 2);
    std::vector<std::string> out;
    out.push_back(centredRow(_v, _cols, "BATTERIES", TITLE));
    out.push_back(textkit::emptyRow(_cols, _v.mode));
    {
        Row r(_v.mode);
        r.pad(at);
        r.add(_v.scaleName.empty() ? "the scale" : _v.scaleName, TEXT);
        r.pad(at + NAME_W);
        if (_v.battery < 0)
        {
            r.add("The scale hasn't said yet.", DIM);
        }
        else
        {
            const int colour = scaleBatteryColour(_v);
            const int barW = std::max(0, std::min(BLOCK_W, _cols - at) - NAME_W - 8);
            const int lit = batteryCells(_v.battery, barW);
            r.add(repeated(FULL, lit), colour);
            r.add(repeated(SHADE, barW - lit), TRACK);
            r.add("   ");
            r.add(levelText(_v.battery), colour);
        }
        out.push_back(r.finish(_cols));
    }
    if (_v.battery >= 0 && _v.batteryOld)
    {
        Row r(_v.mode);
        r.pad(at + NAME_W);
        r.add(oldBatteryText(_v), DIM);
        out.push_back(r.finish(_cols));
    }
    out.push_back(textkit::emptyRow(_cols, _v.mode));
    for (const HeardPods &h : _v.heard)
    {
        const Pods &p = h.pods;
        Row r(_v.mode);
        r.pad(at);
        r.add(podsName(p.model), TEXT);
        // A part: its label, then its level, coloured by how much is left.
        auto part = [&](int _col, const char *_label, int _percent)
        {
            if (_percent < 0)
            {
                return;
            }
            r.pad(at + _col);
            if (*_label != 0)
            {
                r.add(_label, DIM);
                r.add(" ");
            }
            r.add(levelText(_percent), batteryColour(_percent));
        };
        if (p.single)
        {
            part(NAME_W, "", p.left);
        }
        else
        {
            part(NAME_W, "left", p.left);
            part(NAME_W + 13, "right", p.right);
            part(NAME_W + 27, "case", p.box);
        }
        if (p.leftCharging || p.rightCharging || p.boxCharging)
        {
            r.pad(at + NAME_W + 40);
            r.add("charging", TEXT);
        }
        r.pad(at + NAME_W + 51);
        r.add(ago(_v.heardNow - h.t), DIM);
        out.push_back(r.finish(_cols));
    }
    centre(out, _v, _cols, _rows);
    return out;
}

// Nothing heard: the scale's figure as big as it goes, a bar across the
// screen in the colour of how much is left, and how to hear some AirPods.
std::vector<std::string> batteryScreen(const View &_v, int _cols, int _rows)
{
    if (!_v.heard.empty())
    {
        return batteriesScreen(_v, _cols, _rows);
    }
    std::vector<std::string> out;
    out.push_back(centredRow(_v, _cols, "BATTERY", TITLE));
    out.push_back(textkit::emptyRow(_cols, _v.mode));
    if (_v.battery < 0)
    {
        out.push_back(centredRow(_v, _cols, "The scale hasn't said yet.", TEXT));
    }
    else
    {
        const int colour = scaleBatteryColour(_v);
        const std::string figure = std::to_string(_v.battery);
        const int barRows = std::clamp(_rows / 6, 1, 5);
        const int scale = std::min(3, hugeScaleFor("100%", _cols - 8, _rows - barRows - 7));
        if (scale > 0)
        {
            addBig(out, _v, _cols, figure + "%", "", scale, colour);
        }
        else
        {
            out.push_back(centredRow(_v, _cols, figure + " %", colour));
        }
        out.push_back(textkit::emptyRow(_cols, _v.mode));
        const int barW = std::max(0, _cols - 8);
        const int lit = batteryCells(_v.battery, barW);
        for (int i = 0; i < barRows; ++i)
        {
            Row r(_v.mode);
            r.add("    ");
            r.add(repeated(FULL, lit), colour);
            r.add(repeated(SHADE, barW - lit), TRACK);
            out.push_back(r.finish(_cols));
        }
        if (_v.batteryOld)
        {
            out.push_back(textkit::emptyRow(_cols, _v.mode));
            out.push_back(centredRow(_v, _cols, oldBatteryText(_v), TEXT));
        }
    }
    out.push_back(textkit::emptyRow(_cols, _v.mode));
    out.push_back(
        centredRow(_v, _cols, "No AirPods heard in the last 10 minutes: open a case nearby.", DIM));
    centre(out, _v, _cols, _rows);
    return out;
}

// --- Christmas, on every screen ---------------------------------------------
//
// From 25 November to New Year's Day (theme = seasonal), behind whatever the
// screen shows: a forest of snow-covered pines along the bottom, stars in the
// sky above it, Santa's sleigh across the sky every 45 seconds dropping a
// present with a toy in it, and snow falling; at New Year, rockets too. It goes only
// where the screen, drawn without its animation, has nothing: CLEAR columns
// either side of anything it has, never in a gap between two words, and a
// tree, a reindeer, a present or a toy whole or not at all, so every word and digit stays
// readable and nothing reads as a stray character. The swirl and the sheen
// are animation: it goes over them.

constexpr int PINE = 64;    // the Pi's dark green, as the screensaver's trees
constexpr int SNOW = 231;   // bright white
constexpr int CLEAR = 2;    // columns kept clear either side of the screen's own
constexpr int SHUT_IN = 12; // a gap with the screen's own this close on both sides: between words
constexpr int FOREST_TIERS = 3; // the tallest pine's
constexpr double SLEIGH_EVERY_S = SANTA_EVERY_S;
constexpr double SLEIGH_CROSSING_S = 14.0;
constexpr int PRESENT_W = 6;
constexpr int PRESENT_STRETCH = 25;  // columns of the ground to each present lying there
constexpr double PRESENT_FALL = 8.0; // rows a second, a second
// A present's wrapping and ribbon, a different pair each time round.
constexpr int WRAPS[][2] = {{RED, YELLOW}, {GREEN, RED}, {SNOW, RED}, {YELLOW, RED}};
constexpr double TOY_AFTER_S = 5.0;  // after a present lands, it opens
constexpr double POOF_S = 0.8;       // a present going, in a sparkle
constexpr double TOY_HOP_S = 0.7;    // the toy's jump out of it
constexpr double TOY_HOP = 3.0;      // rows, at the top of the jump
constexpr double SHAKEN_FALL = 40.0; // snow shaken off the sizes: rows a second, a second
constexpr double SHAKEN_S = 2.0;     // by when it has all gone

// A number from _n that looks random and is the same every time: where a
// star is, when it blinks, which present.
unsigned scramble(unsigned _n)
{
    unsigned h = _n * 2654435761u + 0x9E3779B9u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return h;
}

// One display cell of a painted row: its glyph and its colour (-1: none).
struct Cell
{
    std::string glyph;
    int colour = -1;
};

// A painted row as cells. The screens paint with textkit, so the only escapes
// are a 256-colour foreground (38;5;n) and the reset after it.
std::vector<Cell> paintedCells(const std::string &_row)
{
    std::vector<Cell> out;
    int colour = -1;
    for (std::size_t i = 0; i < _row.size();)
    {
        const auto ch = static_cast<unsigned char>(_row[i]);
        if (ch == 0x1B && i + 1 < _row.size() && _row[i + 1] == '[')
        {
            std::size_t j = i + 2;
            while (j < _row.size() && !(_row[j] >= 0x40 && _row[j] <= 0x7E))
            {
                ++j;
            }
            const std::string params = _row.substr(i + 2, j - i - 2);
            colour = params.compare(0, 5, "38;5;") == 0 ? std::atoi(params.c_str() + 5) : -1;
            i = j + 1;
            continue;
        }
        const std::size_t n = ch < 0x80 ? 1 : ch < 0xE0 ? 2 : ch < 0xF0 ? 3 : 4;
        out.push_back({_row.substr(i, n), colour});
        i += n;
    }
    return out;
}

// Cells back into a painted row, a run of one colour at a time.
std::string paintedRow(const std::vector<Cell> &_cells, textkit::Mode _mode)
{
    std::string out;
    std::string run;
    int runColour = -1;
    auto flush = [&]
    {
        out += runColour < 0 ? run : textkit::paint(run, static_cast<uint8_t>(runColour), _mode);
        run.clear();
    };
    for (const Cell &c : _cells)
    {
        if (c.colour != runColour && !run.empty())
        {
            flush();
        }
        runColour = c.colour;
        run += c.glyph;
    }
    flush();
    return out;
}

// A box on the screen, its edges in it; empty when bottom is over top.
struct Box
{
    int top = 0;
    int left = 0;
    int bottom = -1;
    int right = -1;

    bool holds(int _row, int _col) const
    {
        return _row >= top && _row <= bottom && _col >= left && _col <= right;
    }
};

// What the scene draws on: the screen's rows as shown, what of them is the
// screen's own (from the same screen drawn still), and what the scene has put
// there itself.
class Scene
{
public:
    // _shown[_first..] and _still are the same rows of one screen, _still
    // drawn without its animation.
    Scene(const std::vector<std::string> &_shown, int _first,
          const std::vector<std::string> &_still)
        : first_(_first)
    {
        for (std::size_t r = 0; r < _still.size(); ++r)
        {
            cells_.push_back(paintedCells(_shown[static_cast<std::size_t>(_first) + r]));
            std::vector<bool> own;
            for (const Cell &c : paintedCells(_still[r]))
            {
                own.push_back(c.glyph != " ");
            }
            own_.push_back(own);
            mine_.emplace_back(own.size(), false);
        }
        changed_.assign(cells_.size(), false);
    }

    int rows() const
    {
        return static_cast<int>(cells_.size());
    }

    int cols() const
    {
        return cells_.empty() ? 0 : static_cast<int>(cells_.front().size());
    }

    // Whether anything of the screen's own, or with _scene of the scene too,
    // is within _reach columns of (_row, _col) on its row.
    bool near(int _row, int _col, int _reach, bool _scene) const
    {
        const auto &own = own_[static_cast<std::size_t>(_row)];
        const auto &mine = mine_[static_cast<std::size_t>(_row)];
        for (int c = std::max(0, _col - _reach); c <= _col + _reach && c < cols(); ++c)
        {
            if (own[static_cast<std::size_t>(c)] || (_scene && mine[static_cast<std::size_t>(c)]))
            {
                return true;
            }
        }
        return false;
    }

    bool onScreen(int _row, int _col) const
    {
        return _row >= 0 && _row < rows() && _col >= 0 && _col < cols();
    }

    // Whether the scene may draw at (_row, _col), on the screen: CLEAR
    // columns from the screen's own, and not in a gap it shuts in on both
    // sides (with _scene, the scene's own strokes count too).
    bool open(int _row, int _col, bool _scene = false) const
    {
        if (near(_row, _col, CLEAR, _scene))
        {
            return false;
        }
        bool left = false;
        bool right = false;
        for (int d = CLEAR + 1; d <= SHUT_IN; ++d)
        {
            left = left || (_col - d >= 0 && near(_row, _col - d, 0, _scene));
            right = right || (_col + d < cols() && near(_row, _col + d, 0, _scene));
        }
        return !(left && right);
    }

    // One stroke of a picture: a glyph in a colour at a place.
    struct Stroke
    {
        int row;
        int col;
        char glyph;
        int colour;
    };

    // Whether a picture would be drawn: every stroke of it that is on the
    // screen is open.
    bool fits(const std::vector<Stroke> &_strokes) const
    {
        for (const Stroke &st : _strokes)
        {
            if (onScreen(st.row, st.col) && !open(st.row, st.col))
            {
                return false;
            }
        }
        return true;
    }

    // A picture, whole or not at all (see fits). Over the scene's earlier
    // strokes, so what is drawn later stands in front.
    void picture(const std::vector<Stroke> &_strokes)
    {
        if (!fits(_strokes))
        {
            return;
        }
        for (const Stroke &st : _strokes)
        {
            if (onScreen(st.row, st.col))
            {
                set(st.row, st.col, st.glyph, st.colour);
            }
        }
    }

    // One cell where it is open: the snow on the ground, or on the sizes
    // (a glyph of more than one byte, "▄").
    void put(int _row, int _col, const std::string &_glyph, int _colour)
    {
        if (onScreen(_row, _col) && open(_row, _col))
        {
            set(_row, _col, _glyph, _colour);
        }
    }

    void put(int _row, int _col, char _glyph, int _colour)
    {
        put(_row, _col, std::string(1, _glyph), _colour);
    }

    // A spark of a rocket where it is open: clear of the screen's own, over
    // the swirl, and behind what the scene has drawn (up behind the trees).
    void spark(int _row, int _col, char _glyph, int _colour)
    {
        if (onScreen(_row, _col) && open(_row, _col) &&
            !mine_[static_cast<std::size_t>(_row)][static_cast<std::size_t>(_col)])
        {
            set(_row, _col, _glyph, _colour);
        }
    }

    // The sky dark at (_row, _col), where it is open: nothing of the scene's
    // or the animation's there.
    void darken(int _row, int _col)
    {
        put(_row, _col, ' ', -1);
    }

    // Whether there is nothing of the screen's own in _box, nor within CLEAR
    // columns of it.
    bool clear(const Box &_box) const
    {
        for (int r = _box.top; r <= _box.bottom; ++r)
        {
            for (int c = _box.left; c <= _box.right; ++c)
            {
                if (!onScreen(r, c) || near(r, c, CLEAR, false))
                {
                    return false;
                }
            }
        }
        return true;
    }

    // A flake falls where it is open sky: clear of the scene as well, and
    // behind the letters in the box snowBehind gives.
    void flake(int _row, int _col, char _glyph, int _colour)
    {
        if (onScreen(_row, _col) && open(_row, _col, true) &&
            !(snowBehind_.holds(_row, _col) &&
              cells_[static_cast<std::size_t>(_row)][static_cast<std::size_t>(_col)].glyph != " "))
        {
            set(_row, _col, _glyph, _colour);
        }
    }

    // A star behind everything: where it is open and nothing is shown, not
    // the screen's animation and not the scene.
    void behind(int _row, int _col, char _glyph, int _colour)
    {
        if (onScreen(_row, _col) && open(_row, _col) &&
            !mine_[static_cast<std::size_t>(_row)][static_cast<std::size_t>(_col)] &&
            cells_[static_cast<std::size_t>(_row)][static_cast<std::size_t>(_col)].glyph == " ")
        {
            set(_row, _col, _glyph, _colour);
        }
    }

    void paintInto(std::vector<std::string> &_out, textkit::Mode _mode) const
    {
        for (std::size_t r = 0; r < cells_.size(); ++r)
        {
            if (changed_[r])
            {
                _out[static_cast<std::size_t>(first_) + r] = paintedRow(cells_[r], _mode);
            }
        }
    }

    // The snow falls behind what is drawn in _box, the greeting's letters:
    // not over its cells that aren't blank.
    void snowBehind(const Box &_box)
    {
        snowBehind_ = _box;
    }

private:
    void set(int _row, int _col, char _glyph, int _colour)
    {
        set(_row, _col, std::string(1, _glyph), _colour);
    }

    void set(int _row, int _col, const std::string &_glyph, int _colour)
    {
        cells_[static_cast<std::size_t>(_row)][static_cast<std::size_t>(_col)] = {_glyph, _colour};
        mine_[static_cast<std::size_t>(_row)][static_cast<std::size_t>(_col)] = true;
        changed_[static_cast<std::size_t>(_row)] = true;
    }

    int first_;
    std::vector<std::vector<Cell>> cells_;
    std::vector<std::vector<bool>> own_;
    std::vector<std::vector<bool>> mine_;
    std::vector<bool> changed_;
    Box snowBehind_;
};

// A run of columns, first to last; none when first > last.
struct Columns
{
    int first = 0;
    int last = -1;
};

// --- A family fells their Christmas tree ---------------------------------
//
// From the 12th of December to the 23rd, every four minutes, a family comes
// for their tree: a father with an axe, a mother and two children walk in
// from the right to one of the pines. He chops six times, the tree
// shaking its snow off at each, and it leans and falls; the children cheer;
// the mother and father lift it between them and carry it off home to the
// right, the children running ahead, and the stump stays till the four
// minutes are up.
//
//    o7  o               o          o
//   /|/ /|\ o o          /|\<<<<<<<-/|\ o o
//   / \ / \ A A          / \        / \ A A
constexpr int FELLING_FROM = 12; // the day of December they start coming
constexpr int FELLING_TO = 23;   // and the last, before the trees are in
constexpr double FELL_EVERY_S = 240.0;
constexpr double FELL_AT_S = 100.0; // seconds into the four minutes they come
constexpr double FAMILY_WALK = 6.0; // columns a second
constexpr double FAMILY_STEP_S = 0.25;
constexpr int CHOPS = 6;
constexpr double CHOP_S = 0.8;
constexpr double CHOP_UP_S = 0.5; // the axe up, then down into the trunk
constexpr double FALL_S = 0.6;
constexpr int FALL_LEAN = 6; // columns its top leans as it goes
constexpr double CHEER_S = 2.0;
constexpr double CHEER_HOP_S = 0.3;
constexpr double GATHER_S = 2.5;           // to either end of it
constexpr double CARRY = 4.0;              // columns a second
constexpr int FELLING_TIERS = 2;           // the smallest pine they take
constexpr int MUM_COAT = 213;              // pink
constexpr int KID_COATS[2] = {YELLOW, 51}; // and cyan

enum class Pose
{
    Step,   // walking, legs apart
    Stride, // walking, legs together
    AxeUp,  // the father, the axe over his shoulder
    AxeDown // and in the trunk
};

// The length of a felled pine of _tiers, lying: a tier's two columns each
// and its trunk, "<<<<<<<-" for the tallest, its top on the left.
int felledW(int _tiers)
{
    return 2 * _tiers + 2;
}

// Where the family is and what they are doing: each one's left column and
// pose, and the tree's.
struct Family
{
    bool about = false; // on the screen, or coming on
    int dad = 0;
    int mum = 0;
    int kids[2] = {0, 0};
    Pose dadPose = Pose::Step;
    Pose walk = Pose::Step; // the others'
    bool cheer = false;     // the children's arms up
    int lean = 0;           // columns the pine's top leans left: 1, it shakes
    bool cut = false;       // a stump where it stood
    bool down = false;      // and the tree no longer standing over it
    int felled = -1;        // the felled tree's left column: lying, or carried
    bool carried = false;
};

// The family _u seconds into their visit to the pine of _tiers at _col, on
// a _cols wide screen.
Family familyAt(double _u, int _col, int _tiers, int _cols)
{
    const int felledLen = felledW(_tiers);
    Family f;
    if (_u < 0.0)
    {
        return f; // not yet
    }
    const Pose legs = static_cast<long>(_u / FAMILY_STEP_S) % 2 == 0 ? Pose::Step : Pose::Stride;
    auto place = [&](int _dad, int _mum, int _kid0, int _kid1)
    {
        f.dad = _dad;
        f.mum = _mum;
        f.kids[0] = _kid0;
        f.kids[1] = _kid1;
    };
    f.about = true;
    // By the tree: he on its right, a column clear of its lowest boughs.
    const int at = _col + _tiers + 1;
    double u = _u;
    const double in = std::max(0, _cols - at) / FAMILY_WALK;
    if (u < in)
    {
        const int x = _cols - static_cast<int>(u * FAMILY_WALK);
        place(x, x + 4, x + 8, x + 12);
        f.dadPose = f.walk = legs;
        return f;
    }
    u -= in;
    place(at, at + 4, at + 8, at + 12);
    f.dadPose = Pose::Step;
    f.walk = Pose::Step;
    if (u < CHOPS * CHOP_S)
    {
        const bool down = std::fmod(u, CHOP_S) >= CHOP_UP_S;
        f.dadPose = down ? Pose::AxeDown : Pose::AxeUp;
        f.lean = down ? 1 : 0;
        return f;
    }
    u -= CHOPS * CHOP_S;
    f.cut = true;
    if (u < FALL_S)
    {
        f.lean = 1 + static_cast<int>(u / FALL_S * FALL_LEAN);
        return f;
    }
    u -= FALL_S;
    f.down = true;
    f.felled = _col - felledLen; // lying where it fell, its foot by the stump
    if (u < CHEER_S)
    {
        f.cheer = static_cast<long>(u / CHEER_HOP_S) % 2 == 0;
        return f;
    }
    u -= CHEER_S;
    // Lifting it: he at its top, she at its foot, the children ahead.
    const int lift = f.felled - 3;
    if (u < GATHER_S)
    {
        const double g = u / GATHER_S;
        auto toward = [&](int _from, int _to)
        { return _from + static_cast<int>(std::lround((_to - _from) * g)); };
        place(toward(at, lift), toward(at + 4, lift + felledLen + 3),
              toward(at + 8, lift + felledLen + 7), toward(at + 12, lift + felledLen + 9));
        f.dadPose = f.walk = legs;
        return f;
    }
    u -= GATHER_S;
    const int a = lift + static_cast<int>(u * CARRY);
    if (a >= _cols)
    {
        f.about = false; // home
        f.felled = -1;
        return f;
    }
    f.carried = true;
    f.felled = a + 3;
    place(a, a + felledLen + 3, a + felledLen + 7, a + felledLen + 9);
    f.dadPose = f.walk = legs;
    return f;
}

// The pine the family comes for _t seconds in on _day, and how far into
// their visit: col -1, none.
struct Felling
{
    int col = -1;
    int tiers = 0;
    double u = -1.0;
};

// What the forest drew: the bauble, and its columns, for the presents to
// keep out of, and the family's pine.
struct Forest
{
    Columns bauble;
    std::vector<Scene::Stroke> baubleStrokes;
    Felling felling;
};

// A person, three rows tall, their left at (_top, _left), in _coat: the
// father's axe, as _pose has it, and its blade in the trunk to his left.
std::vector<Scene::Stroke> person(int _top, int _left, Pose _pose, int _coat)
{
    const std::string rows[3] = {_pose == Pose::AxeUp ? " o7" : " o",
                                 _pose == Pose::AxeUp ? "/|/" : "/|\\",
                                 _pose == Pose::Stride ? " |" : "/ \\"};
    std::vector<Scene::Stroke> out;
    for (int r = 0; r < 3; ++r)
    {
        for (std::size_t c = 0; c < rows[r].size(); ++c)
        {
            const char g = rows[r][c];
            if (g == ' ')
            {
                continue;
            }
            const int colour = g == 'o' || g == '7'                       ? SNOW
                               : r == 1 && c == 2 && _pose == Pose::AxeUp ? COFFEE
                                                                          : _coat;
            out.push_back({_top + r, _left + static_cast<int>(c), g, colour});
        }
    }
    if (_pose == Pose::AxeDown)
    {
        out.push_back({_top + 2, _left - 3, '<', SNOW});
        out.push_back({_top + 2, _left - 2, '-', COFFEE});
        out.push_back({_top + 2, _left - 1, '-', COFFEE});
    }
    return out;
}

// A child, two rows tall, at _col, arms up when _cheer.
std::vector<Scene::Stroke> child(int _top, int _col, bool _cheer, int _coat)
{
    std::vector<Scene::Stroke> out{{_top, _col, 'o', SNOW}, {_top + 1, _col, 'A', _coat}};
    if (_cheer)
    {
        out.push_back({_top, _col - 1, '\\', _coat});
        out.push_back({_top, _col + 1, '/', _coat});
    }
    return out;
}

// The family on the ground in front of the forest, as _forest has them,
// and the felled tree, lying or carried between them; the day's bauble on
// top, so it can be read as they go by.
void addFamily(Scene &_s, const Forest &_forest)
{
    const Felling &felling = _forest.felling;
    if (felling.col < 0)
    {
        return;
    }
    const Family f = familyAt(felling.u, felling.col, felling.tiers, _s.cols());
    const int felledLen = felledW(felling.tiers);
    const int ground = _s.rows() - 1;
    if (f.felled >= 0 || f.about)
    {
        if (f.felled >= 0)
        {
            const int row = f.carried ? ground - 1 : ground;
            std::vector<Scene::Stroke> tree;
            for (int c = 0; c < felledLen; ++c)
            {
                const int col = f.felled + c;
                const bool snowy = c == 0 || (col * 7 + row * 3) % 5 == 0;
                tree.push_back({row, col, c == felledLen - 1 ? '-' : '<',
                                c == felledLen - 1 ? COFFEE
                                : snowy            ? SNOW
                                                   : PINE});
            }
            _s.picture(tree);
        }
        if (f.about)
        {
            _s.picture(person(ground - 2, f.dad, f.dadPose, RED));
            _s.picture(person(ground - 2, f.mum, f.walk, MUM_COAT));
            for (int k = 0; k < 2; ++k)
            {
                _s.picture(child(ground - 1, f.kids[k] + 1, f.cheer, KID_COATS[k]));
            }
        }
        _s.picture(_forest.baubleStrokes);
    }
}

// Snow-covered pines standing on snow, along the bottom row up: one row of
// them, one to three tiers tall, side by side with a gap of up to two, each
// on a trunk, and about half with a star on top that blinks on a timer of
// its own. The same for a width every time, so the forest stands still while
// the snow falls. The swirl is cleared from its rows, so the trees stand
// against the dark. _t: seconds, for the stars. _day: the day of December,
// hung in a bauble on one of the tallest pines that can be seen, the next
// one along each day, and not one behind any of _keepOut (the stable and
// the wise men) if there is another; 0: none. With _felling, from the 12th
// to the 23rd, a family fells one of the other pines every four minutes
// (see addFamily), clear of _stable. Returns the bauble and the family's
// pine.
Forest addForest(Scene &_s, double _t, int _day, const std::vector<Columns> &_keepOut = {},
                 bool _felling = false, Columns _stable = {})
{
    const int ground = _s.rows() - 1;
    for (int row = ground - FOREST_TIERS; row < ground; ++row)
    {
        for (int c = 0; c < _s.cols(); ++c)
        {
            _s.put(row, c, ' ', -1);
        }
    }
    for (int c = 0; c < _s.cols(); ++c)
    {
        _s.put(ground, c, '_', TEXT); // snow on the ground
    }
    struct Pine
    {
        int col;
        int tiers;
    };
    std::vector<Pine> pines;
    unsigned seed = 1379;
    auto next = [&](unsigned _n)
    {
        seed = seed * 1103515245u + 12345u;
        return static_cast<int>((seed >> 16) % _n);
    };
    for (int edge = next(3);;)
    {
        const int tiers = 1 + next(FOREST_TIERS);
        const int col = edge + tiers + 1; // its left edge is a tier's width from its middle
        if (col + tiers + 1 > _s.cols())
        {
            break;
        }
        pines.push_back({col, tiers});
        edge = col + tiers + 1 + next(3);
    }
    std::vector<std::vector<Scene::Stroke>> trees;
    for (const Pine &p : pines)
    {
        std::vector<Scene::Stroke> tree;
        for (int t = 0; t < p.tiers; ++t)
        {
            const int row = ground - p.tiers + t;
            const int half = t + 1;
            tree.push_back({row, p.col - half, '/', SNOW}); // snow lies on the boughs
            for (int c = p.col - half + 1; c < p.col + half; ++c)
            {
                // The tip is snow, and a dusting of it on the needles.
                const bool snowy = t == 0 || (c * 7 + row * 3) % 5 == 0;
                tree.push_back({row, c, '^', snowy ? SNOW : PINE});
            }
            tree.push_back({row, p.col + half, '\\', PINE});
        }
        tree.push_back({ground, p.col, '|', COFFEE});
        trees.push_back(tree);
    }
    Forest out;
    Columns &bauble = out.bauble;
    std::vector<std::size_t> tall;  // the tallest that can be seen
    std::vector<std::size_t> clear; // and of them, those not behind _keepOut
    for (std::size_t i = 0; i < pines.size(); ++i)
    {
        if (pines[i].tiers == FOREST_TIERS && _s.fits(trees[i]))
        {
            tall.push_back(i);
            const int half = FOREST_TIERS;
            const bool behind = std::any_of(
                _keepOut.begin(), _keepOut.end(), [&](const Columns &_k)
                { return pines[i].col + half >= _k.first && pines[i].col - half <= _k.last; });
            if (!behind)
            {
                clear.push_back(i);
            }
        }
    }
    std::size_t hung = pines.size(); // the bauble's
    if (_day > 0)
    {
        if (!clear.empty())
        {
            tall = clear;
        }
        if (!tall.empty())
        {
            // On the lowest boughs: "(7)" in the middle, "(24)" a column on.
            const std::size_t i = tall[static_cast<std::size_t>(_day - 1) % tall.size()];
            hung = i;
            const std::string day = std::to_string(_day);
            const int row = ground - 1;
            int c = pines[i].col - 1;
            auto &b = out.baubleStrokes;
            b.push_back({row, c++, '(', RED});
            for (char d : day)
            {
                b.push_back({row, c++, d, YELLOW});
            }
            b.push_back({row, c, ')', RED});
            trees[i].insert(trees[i].end(), b.begin(), b.end());
            bauble = {pines[i].col - 1, c};
        }
    }
    // The family's: one of the others of two tiers or more that can be
    // seen, with room to its left for it to fall and for him to lift it,
    // and to its right for them to stand, all of it clear of the stable,
    // and of the rest of _keepOut too if one is; a different one each time
    // they come.
    std::size_t felled = pines.size();
    Family family;
    if (_felling && _day >= FELLING_FROM && _day <= FELLING_TO)
    {
        std::vector<std::size_t> can;
        std::vector<std::size_t> clearOfAll;
        for (std::size_t i = 0; i < pines.size(); ++i)
        {
            const Pine &p = pines[i];
            const int lo = p.col - felledW(p.tiers) - 3;
            const int hi = p.col + p.tiers + 1 + 15;
            auto inTheWay = [&](const Columns &_k) { return hi >= _k.first && lo <= _k.last; };
            if (i != hung && p.tiers >= FELLING_TIERS && !inTheWay(_stable) && _s.fits(trees[i]) &&
                lo >= 0 && hi <= _s.cols())
            {
                can.push_back(i);
                if (std::none_of(_keepOut.begin(), _keepOut.end(), inTheWay))
                {
                    clearOfAll.push_back(i);
                }
            }
        }
        if (!clearOfAll.empty())
        {
            can = clearOfAll;
        }
        if (!can.empty())
        {
            const double t = std::max(0.0, _t);
            const auto visit = static_cast<std::size_t>(t / FELL_EVERY_S);
            felled = can[visit % can.size()];
            out.felling = {pines[felled].col, pines[felled].tiers,
                           std::fmod(t, FELL_EVERY_S) - FELL_AT_S};
            family = familyAt(out.felling.u, out.felling.col, out.felling.tiers, _s.cols());
        }
    }
    for (std::size_t i = 0; i < pines.size(); ++i)
    {
        const Pine &p = pines[i];
        if (i == felled && (family.lean > 0 || family.cut))
        {
            // Shaking as the axe goes in, leaning as it falls, its top the
            // furthest; then gone, the stump left.
            std::vector<Scene::Stroke> tree;
            if (!family.down)
            {
                for (Scene::Stroke st : trees[i])
                {
                    if (st.row < ground)
                    {
                        const int up = ground - st.row; // 1 at the lowest boughs
                        st.col -= family.lean * up / p.tiers;
                        tree.push_back(st);
                    }
                }
                if (!family.cut)
                {
                    tree.push_back({ground, p.col, '|', COFFEE});
                }
                _s.picture(tree);
            }
            if (family.cut)
            {
                _s.put(ground, p.col, "▄", COFFEE);
            }
            if (!family.cut)
            {
                // The snow shaken off.
                _s.spark(ground - p.tiers - 1, p.col - 2, '.', SNOW);
                _s.spark(ground - p.tiers, p.col + 2, '.', SNOW);
                _s.spark(ground - p.tiers - 1, p.col + 1, '\'', SNOW);
            }
            continue;
        }
        _s.picture(trees[i]);
        // The star's timer, from where the tree stands, so it is the same
        // every time: lit for 55 to 85 % of a period of 0.7 to 2.6 s.
        const unsigned h = scramble(static_cast<unsigned>(p.col));
        if (h % 2 == 0)
        {
            continue; // no star on this one
        }
        const double period = 0.7 + static_cast<double>((h >> 4) % 20) / 10.0;
        const double lit = 0.55 + static_cast<double>((h >> 12) % 31) / 100.0;
        const double phase = static_cast<double>((h >> 20) % 1000) / 1000.0;
        if (std::fmod(std::max(0.0, _t) / period + phase, 1.0) < lit)
        {
            _s.picture({{ground - p.tiers - 1, p.col, '*', YELLOW}});
        }
    }
    return out;
}

// Santa in his sleigh, three reindeer and Rudolph out in front, facing
// right, four rows tall: Santa's hat; his sack of presents and him, the
// sleigh's back curling up behind; the sleigh, its front curled; its gold
// runner. Each reindeer has antlers, a white eye, a body and four legs, and
// red traces with a gold bell on them to the one in front. Each row's text
// and a key for each character's colour: W white, R red, Y gold, B brown,
// N Rudolph's nose, G green, C cyan; a space is see-through.
//
//         *^            \Y/         \Y/         \Y/         \Y/
// |\ #&%  (")\    _______/'>  _______/'>  _______/'>  _______/'@
// | \__________)-(_______)-o-(_______)-o-(_______)-o-(_______)
//  \=========='    //   \\     ||   ||     \\   //     ||   ||
struct Sprite
{
    std::vector<std::string> rows;
    std::vector<std::string> keys;
};

constexpr std::size_t TEAM_SLEIGH_W = 14; // the sleigh's columns, then each reindeer's
constexpr std::size_t TEAM_STRIDE = 12;
constexpr int TEAM_ROWS = 4;
constexpr int TEAM_DEER = 4;
constexpr int SACK_COL = 4; // the middle of Santa's sack, in the sleigh: presents come from it
constexpr int CYAN = 51;

// The reindeer gallop: each one's legs, the hind pair then the fore pair,
// through a stride: reaching back and forward, swinging under, gathered,
// and out again, one leg of a pair a step ahead of the other. Each one is
// LAG steps behind the one in front, so a wave runs down the team from
// Rudolph back.
constexpr int GALLOP_STEPS = 8;
constexpr double GALLOP_STEPS_PER_S = 12.0;
constexpr int LAG = 2;
constexpr const char *GALLOP[GALLOP_STEPS][2] = {
    {"//", "\\\\"}, {"/|", "|\\"}, {"||", "||"}, {"\\|", "|/"},
    {"\\\\", "//"}, {"|\\", "/|"}, {"||", "||"}, {"|/", "\\|"},
};

// The team at step _step of the gallop.
const Sprite &sleighTeam(int _step)
{
    static const std::array<Sprite, GALLOP_STEPS> teams = []
    {
        std::array<Sprite, GALLOP_STEPS> out;
        for (int step = 0; step < GALLOP_STEPS; ++step)
        {
            Sprite &t = out[static_cast<std::size_t>(step)];
            t.rows = {"        *^    ", "|\\ #&%  (\")\\ ", "| \\__________)", " \\=========='"};
            t.keys = {"        WR    ", "RR GYC  RWRR ", "R RRRRRRRRRRRY", " YYYYYYYYYYYY"};
            auto at =
                [&](std::size_t _row, int _col, const std::string &_text, const std::string &_key)
            {
                std::string &r = t.rows[_row];
                std::string &k = t.keys[_row];
                const auto end = static_cast<std::size_t>(_col) + _text.size();
                if (r.size() < end)
                {
                    r.resize(end, ' ');
                    k.resize(end, ' ');
                }
                r.replace(static_cast<std::size_t>(_col), _text.size(), _text);
                k.replace(static_cast<std::size_t>(_col), _key.size(), _key);
            };
            for (int d = 0; d < TEAM_DEER; ++d)
            {
                const int b = static_cast<int>(TEAM_SLEIGH_W) + static_cast<int>(TEAM_STRIDE) * d;
                const bool rudolph = d == TEAM_DEER - 1;
                const int behind = TEAM_DEER - 1 - d; // how far back from Rudolph
                const auto &legs =
                    GALLOP[(step + GALLOP_STEPS * TEAM_DEER - LAG * behind) % GALLOP_STEPS];
                at(0, b + 9, "\\Y/", "BBB"); // antlers
                at(1, b + 2, rudolph ? "_______/'@" : "_______/'>",
                   rudolph ? "BBBBBBBBWN" : "BBBBBBBBWB");
                at(2, b, "-(_______)", "RBBBBBBBBB"); // the traces from the one behind
                if (!rudolph)
                {
                    at(2, b + 10, "-o", "RY"); // on to the one in front, with a bell
                }
                at(3, b + 3, std::string(legs[0]) + "   " + legs[1], "BB   BB");
            }
        }
        return out;
    }();
    return teams[static_cast<std::size_t>(((_step % GALLOP_STEPS) + GALLOP_STEPS) % GALLOP_STEPS)];
}

// The step of the gallop _t seconds in.
int gallopStep(double _t)
{
    return static_cast<int>(std::floor(std::max(0.0, _t) * GALLOP_STEPS_PER_S)) % GALLOP_STEPS;
}

int teamWidth()
{
    int width = 0;
    for (const std::string &r : sleighTeam(0).rows)
    {
        width = std::max(width, static_cast<int>(r.size()));
    }
    return width;
}

// The rows of the sky: above the stars on the trees.
int skyRows(const Scene &_s)
{
    return _s.rows() - 1 - FOREST_TIERS - 1;
}

constexpr int MOUTH_A = 201; // a wormhole's swirl: magenta
constexpr int MOUTH_B = 51;  // and bright cyan

// A wormhole on Santa's way: he goes in at one mouth and comes out of the
// other, past what is between them. The mouths' columns.
struct Wormhole
{
    int in;
    int out;
};

// The wormholes on Santa's way with his top on _top: one over each run of
// columns the team can't be drawn in (the screen's own, or a gap it shuts in),
// its mouths the columns either side. Runs with no room for a mouth and a
// column of the way between them share one.
std::vector<Wormhole> wormholes(const Scene &_s, int _top)
{
    auto blocked = [&](int _c)
    {
        for (int r = _top; r < _top + TEAM_ROWS; ++r)
        {
            if (_s.onScreen(r, _c) && !_s.open(r, _c))
            {
                return true;
            }
        }
        return false;
    };
    std::vector<Wormhole> out;
    for (int c = 0; c < _s.cols();)
    {
        if (!blocked(c))
        {
            ++c;
            continue;
        }
        const int from = c;
        while (c < _s.cols() && blocked(c))
        {
            ++c;
        }
        if (!out.empty() && from - out.back().out <= 3)
        {
            out.back().out = c;
        }
        else
        {
            out.push_back({from - 1, c});
        }
    }
    return out;
}

// The team flies along a track: the screen's width without the wormholes,
// mouths and all, so what goes into one mouth comes out of the other.
int trackLength(const Scene &_s, const std::vector<Wormhole> &_holes)
{
    int length = _s.cols();
    for (const Wormhole &w : _holes)
    {
        length -= w.out - w.in + 1;
    }
    return length;
}

// A place on the track, on the screen.
int onScreen(int _track, const std::vector<Wormhole> &_holes)
{
    int x = _track;
    for (const Wormhole &w : _holes)
    {
        if (x >= w.in)
        {
            x += w.out - w.in + 1;
        }
    }
    return x;
}

// A column of the screen, on the track; in a wormhole, where it goes in.
int onTrack(int _col, const std::vector<Wormhole> &_holes)
{
    int shift = 0;
    for (const Wormhole &w : _holes)
    {
        if (_col > w.out)
        {
            shift += w.out - w.in + 1;
        }
        else if (_col >= w.in)
        {
            return w.in - shift;
        }
    }
    return _col - shift;
}

// Whether the k-th crossing goes right to left: the first goes left to
// right, then each its own way. Always along the top, where nothing a screen
// shows is in the way.
bool leftward(long _k)
{
    return _k != 0 && (scramble(static_cast<unsigned>(_k) + 555u) & 1u) != 0;
}

// The k-th crossing's height and way through: the first along the top,
// _highest; then each at a height of its own, as low as leaves a row over the
// trees' stars, through wormholes past whatever is in the way. Along the top
// if there's hardly any way left at its height.
struct Flight
{
    int top;
    std::vector<Wormhole> holes;
};

Flight flightOf(long _k, const Scene &_s, int _highest)
{
    int top = _highest;
    if (_k != 0)
    {
        const int lowest = std::max(_highest, skyRows(_s) - TEAM_ROWS - 1);
        const unsigned h = scramble(static_cast<unsigned>(_k) + 777u);
        top = _highest + static_cast<int>(h % static_cast<unsigned>(lowest - _highest + 1));
    }
    Flight f{top, wormholes(_s, top)};
    if (top != _highest && trackLength(_s, f.holes) < teamWidth() / 2)
    {
        f = {_highest, wormholes(_s, _highest)};
    }
    return f;
}

// A glyph seen from the other side.
char mirrored(char _c)
{
    switch (_c)
    {
    case '/':
        return '\\';
    case '\\':
        return '/';
    case '(':
        return ')';
    case ')':
        return '(';
    case '<':
        return '>';
    case '>':
        return '<';
    default:
        return _c;
    }
}

// Rudolph's nose glows: a red light that comes and goes in the cell in
// front of it, once every GLOW_S.
constexpr double GLOW_S = 1.2;

// Santa's sleigh and team with its top on _top and its left edge at _left
// on the track through _holes, facing the way it goes, galloping _t seconds
// in. Going left, the team is seen from the other side, Rudolph still in
// front.
void addTeam(Scene &_s, int _top, int _left, bool _goingLeft, double _t,
             const std::vector<Wormhole> &_holes = {})
{
    const Sprite &team = sleighTeam(gallopStep(_t));
    const int width = teamWidth();
    const bool goingLeft = _goingLeft;
    const int left = _left;
    // The sleigh, then each reindeer with its reins, is a picture of its own:
    // one behind a word is hidden whole while the rest fly on.
    for (std::size_t from = 0; from < static_cast<std::size_t>(width);)
    {
        const std::size_t to = from == 0 ? TEAM_SLEIGH_W : from + TEAM_STRIDE;
        std::vector<Scene::Stroke> piece;
        for (std::size_t r = 0; r < team.rows.size(); ++r)
        {
            for (std::size_t c = from; c < to && c < team.rows[r].size(); ++c)
            {
                const char k = team.keys[r][c];
                const int colour = k == 'W'   ? SNOW
                                   : k == 'R' ? RED
                                   : k == 'N' ? RED
                                   : k == 'Y' ? YELLOW
                                   : k == 'G' ? GREEN
                                   : k == 'C' ? CYAN
                                              : COFFEE;
                if (k != ' ')
                {
                    const int at =
                        goingLeft ? width - 1 - static_cast<int>(c) : static_cast<int>(c);
                    const char glyph = goingLeft ? mirrored(team.rows[r][c]) : team.rows[r][c];
                    piece.push_back(
                        {_top + static_cast<int>(r), onScreen(left + at, _holes), glyph, colour});
                }
            }
        }
        _s.picture(piece);
        from = to;
    }
    // The glow, behind anything the scene has there.
    const double glow = std::fmod(std::max(0.0, _t), GLOW_S) / GLOW_S;
    if (glow >= 0.35)
    {
        const char light = glow < 0.5 ? '.' : glow < 0.8 ? '*' : '.';
        _s.spark(_top + 1, onScreen(goingLeft ? left - 1 : left + width, _holes), light, RED);
    }
}

// Stardust from the back of the sleigh: a spark DUST_PER_S times a second
// where the sleigh was then, a column or two behind it on one of its rows,
// that falls away slowly and fades over DUST_S, gold, then white, then a
// speck, twinkling as it goes. Behind anything the scene has there.
constexpr double DUST_PER_S = 9.0;
constexpr double DUST_S = 1.4;
constexpr double DUST_FALL = 0.8; // rows a second

// Where the sleigh's back was: the column on the track just behind it, and
// which way is further behind (-1 going right, 1 going left).
struct Rear
{
    int col;
    int away;
};

// _rearAt(seconds): where the back was then, or nothing when it wasn't
// flying. _top: the team's top row.
template <typename RearAt>
void addStardust(Scene &_s, int _top, double _t, RearAt _rearAt,
                 const std::vector<Wormhole> &_holes = {})
{
    const double t = std::max(0.0, _t);
    const long first = static_cast<long>(std::ceil((t - DUST_S) * DUST_PER_S));
    const long last = static_cast<long>(std::floor(t * DUST_PER_S));
    const int frame = static_cast<int>(t * 10.0);
    for (long i = std::max(0L, first); i <= last; ++i)
    {
        const double born = static_cast<double>(i) / DUST_PER_S;
        const std::optional<Rear> rear = _rearAt(born);
        const double age = (t - born) / DUST_S;
        if (!rear || age < 0.0 || age >= 1.0)
        {
            continue;
        }
        const unsigned h = scramble(static_cast<unsigned>(i) * 31u + 5u);
        if (age > 0.3 && scramble(h + static_cast<unsigned>(frame)) % 4 == 0)
        {
            continue; // a twinkle
        }
        const int col = rear->col + rear->away * static_cast<int>(h % 3);
        const int row =
            _top + 1 + static_cast<int>((h >> 4) % 3) + static_cast<int>(age * DUST_S * DUST_FALL);
        const char glyph = age < 0.35 ? '*' : age < 0.7 ? '+' : '.';
        _s.spark(row, onScreen(col, _holes), glyph, age < 0.35 ? YELLOW : SNOW);
    }
}

// The wormholes' mouths while the team on the track at _left is near one: a
// ring a row taller than the team either way, swirling.
void addMouths(Scene &_s, int _top, int _left, const std::vector<Wormhole> &_holes, double _t)
{
    constexpr int NEAR = 12; // columns
    const int width = teamWidth();
    int shift = 0;
    for (const Wormhole &w : _holes)
    {
        const int at = w.in - shift; // where it is on the track
        shift += w.out - w.in + 1;
        if (_left > at + NEAR || _left + width < at - NEAR)
        {
            continue;
        }
        const int turn = static_cast<int>(std::max(0.0, _t) * 8.0);
        for (int col : {w.in, w.out})
        {
            _s.put(_top - 1, col, '.', MOUTH_B);
            for (int r = 0; r < TEAM_ROWS; ++r)
            {
                // A mouth off the left edge has a column below zero.
                _s.put(_top + r, col, "@O0o"[((turn + r + col) % 4 + 4) % 4],
                       (turn + r) % 2 == 0 ? MOUTH_A : MOUTH_B);
            }
            _s.put(_top + TEAM_ROWS, col, '\'', MOUTH_B);
        }
    }
}

// Every SLEIGH_EVERY_S, for SLEIGH_CROSSING_S, the sleigh crosses the sky the
// way leftward says, at the height flightOf says (_top: the highest), through
// wormholes past whatever is in the way. _t: seconds, from when the console
// started.
void addSleigh(Scene &_s, int _top, double _t)
{
    const double t = std::max(0.0, _t);
    const double p = std::fmod(t, SLEIGH_EVERY_S);
    if (p >= SLEIGH_CROSSING_S)
    {
        return; // the team, and its dust, gone off the edge
    }
    const long k = static_cast<long>(t / SLEIGH_EVERY_S);
    const bool goingLeft = leftward(k);
    const Flight f = flightOf(k, _s, _top);
    const int width = teamWidth();
    const int track = trackLength(_s, f.holes);
    // The team's left edge on the track, _p seconds into the crossing.
    auto leftAt = [&](double _p)
    {
        const int across = static_cast<int>(std::lround((track + width) * _p / SLEIGH_CROSSING_S));
        return goingLeft ? track - across : -width + across;
    };
    const double start = static_cast<double>(k) * SLEIGH_EVERY_S;
    addStardust(
        _s, f.top, t,
        [&](double _born) -> std::optional<Rear>
        {
            const double q = _born - start;
            if (q < 0.0 || q >= SLEIGH_CROSSING_S)
            {
                return std::nullopt;
            }
            const int left = leftAt(q);
            return goingLeft ? Rear{left + width, 1} : Rear{left - 1, -1};
        },
        f.holes);
    const int left = leftAt(p);
    addMouths(_s, f.top, left, f.holes, _t);
    addTeam(_s, f.top, left, goingLeft, t, f.holes);
}

// What comes out of a present, for the kids: a picture two rows high and
// PRESENT_W wide, its bottom row where the box's lid was. In the keys 'B' is
// the toy's colour and 'D' its details (eyes, a beak, a nose). A row with
// nothing in it isn't drawn, so the trees show over a toy one row high.
struct Toy
{
    std::array<const char *, 2> rows;
    std::array<const char *, 2> keys;
    int body;
    int detail;
};

constexpr int PINK = 213;
constexpr std::array<Toy, 8> TOYS = {{
    {{" /\\_/\\", " (^.^)"}, {" BBBBB", " BDBDB"}, 208, GREEN}, // a squishy cat, ginger
    {{" __(o>", " \\___)"}, {" BBBBD", " BBBBB"}, YELLOW, RED}, // a rubber duck
    {{"      ", "<:3 )~"}, {"      ", "DBBBBD"}, DIM, PINK},    // a mouse
    {{"  _|_ ", " [o_o]"}, {"  BDB ", " BDBDB"}, TEXT, RED},    // a robot
    {{" ()_()", " (o.o)"}, {" BBBBB", " BBDBB"}, 130, SNOW},    // a teddy
    {{"      ", "><(('>"}, {"      ", "BBBBDB"}, 51, SNOW},     // a squishy fish
    {{" @..@ ", "(----)"}, {" DBBD ", "BBBBBB"}, GREEN, SNOW},  // a frog
    {{" (\\(\\ ", " (-.-)"}, {" BBBB ", " BBDBB"}, SNOW, PINK}, // a bunny
}};

// The toy with its bottom row on _row, over the box at _col: in front of the
// trees, with a column clear either side of it.
std::vector<Scene::Stroke> toyAt(const Toy &_toy, int _row, int _col)
{
    std::vector<Scene::Stroke> strokes;
    for (int r = 0; r < 2; ++r)
    {
        const std::string art = _toy.rows[static_cast<std::size_t>(r)];
        if (art.find_first_not_of(' ') == std::string::npos)
        {
            continue;
        }
        for (int c = -1; c <= PRESENT_W; ++c)
        {
            const bool in = c >= 0 && c < PRESENT_W && art[static_cast<std::size_t>(c)] != ' ';
            const char key = in ? _toy.keys[static_cast<std::size_t>(r)][c] : ' ';
            strokes.push_back({_row - 1 + r, _col + c, in ? art[static_cast<std::size_t>(c)] : ' ',
                               !in          ? -1
                               : key == 'D' ? _toy.detail
                                            : _toy.body});
        }
    }
    return strokes;
}

// A present going: a sparkle for POOF_S where it lay, its top on _top
// (_since seconds into it).
void addPoof(Scene &_s, int _col, int _top, double _since)
{
    const int frame = static_cast<int>(_since / 0.2);
    for (int r = _top - 1; r <= _top + 1; ++r)
    {
        for (int c = _col; c < _col + PRESENT_W; ++c)
        {
            const unsigned h = scramble(static_cast<unsigned>(r * 131 + c * 7 + frame * 977));
            if (h % 3 != 0)
            {
                _s.put(r, c, h % 2 != 0 ? '*' : '.', h % 4 < 2 ? YELLOW : SNOW);
            }
        }
    }
}

// Each time Santa crosses he drops a present: it falls from under the sleigh,
// faster and faster, and lands on the snow in front of the trees. The ground
// is shared out in stretches, each crossing's present on the next stretch,
// and it lies there PRESENT_LIES_S (or until the next for its stretch lands,
// on a narrow screen), then goes in a sparkle: never more than a couple. TOY_AFTER_S after it lands
// it opens: the lid goes, and a toy jumps out and sits in the box, the next of TOYS each time, so
// the few lying there all differ. None lies in front of _clear (the day's bauble, the stable), toy
// and all: one that would moves to the other side of it. _top: as for addSleigh. _falling: false
// shows only the ones down already (during a round of the catching game, when his own crossing
// waits).
//    _\/_       /\_/\
//   |_||_|      (^.^)
//              |_||_|
void addPresents(Scene &_s, int _top, double _t, const std::vector<Columns> &_clear = {},
                 bool _falling = true)
{
    const int ground = _s.rows() - 1;
    const int stretches = std::max(1, _s.cols() / PRESENT_STRETCH);
    const int stretchW = _s.cols() / stretches;
    const int width = teamWidth();
    const double t = std::max(0.0, _t);
    const int lands = ground - 1;
    struct Drop
    {
        int col;
        double at;    // seconds
        int from;     // its top row, under the sleigh's
        double fallS; // down to the snow
    };
    // The k-th crossing's: somewhere on its stretch, when Santa's sack is
    // over the middle of it, on his way along the track through any
    // wormholes.
    auto drop = [&](long _k)
    {
        const unsigned h = scramble(static_cast<unsigned>(_k) + 101u);
        const int stretch = static_cast<int>(_k % stretches);
        int col =
            stretch * stretchW +
            static_cast<int>(h % static_cast<unsigned>(std::max(1, stretchW - PRESENT_W + 1)));
        auto inFront = [&](int _col, const Columns &_c)
        { return _c.first <= _c.last && _col - 1 <= _c.last && _col + PRESENT_W >= _c.first; };
        auto clear = [&](int _col)
        {
            return std::none_of(_clear.begin(), _clear.end(),
                                [&](const Columns &_c) { return inFront(_col, _c); });
        };
        for (const Columns &c : _clear)
        {
            if (!inFront(col, c))
            {
                continue;
            }
            // Past it on the right, a column clear between them, while that's
            // its stretch still; or else on its left.
            const int right = c.last + 2;
            const int left = c.first - 1 - PRESENT_W;
            if (right + PRESENT_W <= (stretch + 1) * stretchW && clear(right))
            {
                col = right;
            }
            else if (left >= 0 && clear(left))
            {
                col = left;
            }
            break;
        }
        const Flight f = flightOf(_k, _s, _top);
        const int track = trackLength(_s, f.holes);
        const int on = onTrack(col, f.holes);
        const int middle = on + PRESENT_W / 2;
        const int across =
            leftward(_k) ? track - middle + width - 1 - SACK_COL : middle - SACK_COL + width;
        const double p = across * SLEIGH_CROSSING_S / (track + width);
        const int from = f.top + TEAM_ROWS;
        return Drop{col, static_cast<double>(_k) * SLEIGH_EVERY_S + p, from,
                    std::sqrt(2.0 * std::max(0, lands - from) / PRESENT_FALL)};
    };
    const long now = static_cast<long>(t / SLEIGH_EVERY_S);
    const long back = static_cast<long>(
        std::ceil((SLEIGH_CROSSING_S + 10.0 + PRESENT_LIES_S + POOF_S) / SLEIGH_EVERY_S));
    for (long k = std::max(0L, now - back); k <= now; ++k)
    {
        const Drop d = drop(k);
        if (t < d.at)
        {
            continue; // not dropped yet
        }
        const double since = t - d.at;
        const Drop next = drop(k + stretches);
        const double ends =
            std::min(d.fallS + PRESENT_LIES_S, next.at + next.fallS - d.at); // since dropped
        if (since >= ends + POOF_S)
        {
            continue; // gone
        }
        if (since >= ends)
        {
            addPoof(_s, d.col, lands, since - ends);
            continue;
        }
        const int from = d.from;
        const double fallS = d.fallS;
        if (!_falling && since < fallS)
        {
            continue;
        }
        const int row = static_cast<int>(
            std::min(static_cast<double>(lands), from + 0.5 * PRESENT_FALL * since * since));
        const int *wrap = WRAPS[k % 4];
        const int paper = wrap[0];
        const int ribbon = wrap[1];
        std::vector<Scene::Stroke> box = {
            {row + 1, d.col, '|', paper},      {row + 1, d.col + 1, '_', paper},
            {row + 1, d.col + 2, '|', ribbon}, {row + 1, d.col + 3, '|', ribbon},
            {row + 1, d.col + 4, '_', paper},  {row + 1, d.col + 5, '|', paper}};
        const double opened = since - fallS - TOY_AFTER_S; // seconds
        if (opened < 0.0)
        {
            box.insert(box.end(), {{row, d.col + 1, '_', paper},
                                   {row, d.col + 2, '\\', ribbon},
                                   {row, d.col + 3, '/', ribbon},
                                   {row, d.col + 4, '_', paper}});
            _s.picture(box);
            continue;
        }
        for (int c = 0; c < PRESENT_W; ++c)
        {
            box.push_back({row, d.col + c, ' ', -1}); // open, the trees not in it
        }
        _s.picture(box);
        // The jump: as high as there is room, so a word above doesn't hide it.
        const Toy &toy = TOYS[static_cast<std::size_t>(k) % TOYS.size()];
        const double f = std::min(1.0, opened / TOY_HOP_S);
        int up = static_cast<int>(std::lround(TOY_HOP * 4.0 * f * (1.0 - f)));
        while (up > 0 && !_s.fits(toyAt(toy, row - up, d.col)))
        {
            --up;
        }
        _s.picture(toyAt(toy, row - up, d.col));
    }
}

// Stars in the sky above the forest, behind everything else: one at a place
// of its own in most patches of it, each twinkling on a timer of its own: out,
// a '+' as it lights, then a '.' while it shines. A blizzard hides them, one
// after another as it comes on. None in _keepOut: the greeting's box.
void addSky(Scene &_s, double _t, const Box &_keepOut = {})
{
    constexpr int PATCH_W = 12;
    constexpr int PATCH_H = 4;
    const int sky = skyRows(_s);
    const double hidden = blizzard(_t);
    for (int top = 0; top < sky; top += PATCH_H)
    {
        for (int left = 0; left < _s.cols(); left += PATCH_W)
        {
            const unsigned h = scramble(static_cast<unsigned>(top * 1000 + left) + 7u);
            if (h % 4 == 0 || static_cast<double>((h >> 24) % 100) < hidden * 100.0)
            {
                continue; // a patch without one, or one the blizzard hides
            }
            const int row = top + static_cast<int>((h >> 3) % PATCH_H);
            const int col = left + static_cast<int>((h >> 6) % (PATCH_W - 1));
            if (row >= sky || _keepOut.holds(row, col))
            {
                continue;
            }
            // Lit for 60 to 90 % of a period of 1.5 to 4.5 s.
            const double period = 1.5 + static_cast<double>((h >> 10) % 31) / 10.0;
            const double lit = 0.6 + static_cast<double>((h >> 15) % 31) / 100.0;
            const double phase = static_cast<double>((h >> 20) % 1000) / 1000.0;
            const double at = std::fmod(std::max(0.0, _t) / period + phase, 1.0);
            if (at < lit)
            {
                _s.behind(row, col, at < lit * 0.25 ? '+' : '.', YELLOW);
            }
        }
    }
}

// --- The star, the wise men, and Christmas Eve -------------------------------
//
// Over the Christmas sky the star the wise men follow, a sixth of the way
// across, and under it on the snow a stable, its manger empty. The star grows
// brighter every day of December, each day a ray of it longer or four more
// slanting ones, to its brightest on Christmas Eve, when the tips of its rays
// shine white. Three wise men on camels ride toward it from the east, on the
// right: setting out on the first of December, a little further each day. On
// Christmas Eve they are there, at the stable, and the baby Jesus lies in the
// manger in a halo, in a beam of the star's light. And from then on, every
// half minute, the star bursts: it flares and spins, rings of light go out
// from it across the sky, and a shower of gold falls down its beam onto the
// manger.

constexpr int STAR_DAYS = 24; // it grows until Christmas Eve
// What it gains on each day after the first: a, its rays either side a cell
// longer; u, its ray up; d, its ray down; x, its four slanting ones.
constexpr std::string_view STAR_GROWS = "dadauxdadauxdadauxdadau";
static_assert(STAR_GROWS.size() == STAR_DAYS - 1, "a day's growth for each day to Christmas Eve");
constexpr int STAR_UP = 4; // its ray up at the longest: its middle is this far down the sky

// The burst, from Christmas Eve: BURST_AT_S into every BURST_EVERY_S, for
// BURST_S. The star flares for FLARE_S, spinning a turn every SPIN_S; RINGS
// rings of light go out from it, RING_GAP_S apart, at RING_COLS_PER_S for
// RING_S each; and from SHOWER_FROM_S, SHOWER sparks of gold fall down its
// beam at SHOWER_ROWS_PER_S.
constexpr double BURST_EVERY_S = 30.0;
constexpr double BURST_AT_S = 20.0;
constexpr double BURST_S = 6.0;
constexpr double FLARE_S = 1.5;
constexpr double SPIN_S = 0.12;
constexpr int RINGS = 3;
constexpr double RING_GAP_S = 0.45;
constexpr double RING_COLS_PER_S = 16.0;
constexpr double RING_S = 2.4;
constexpr double SHOWER_FROM_S = 1.2;
constexpr int SHOWER = 40;
constexpr double SHOWER_ROWS_PER_S = 7.0;

struct StarRays
{
    int side = 1; // either side
    int up = 0;
    int down = 0;
    int slant = 0;
    int white = 0; // cells at the end of each ray that shine white
};

// The star on _day of December: as on the first before then, and as on
// Christmas Eve after it.
StarRays starRays(int _day)
{
    StarRays r;
    const int day = std::clamp(_day, 1, STAR_DAYS);
    for (int d = 2; d <= day; ++d)
    {
        switch (STAR_GROWS[static_cast<std::size_t>(d - 2)])
        {
        case 'a':
            ++r.side;
            break;
        case 'u':
            ++r.up;
            break;
        case 'd':
            ++r.down;
            break;
        default:
            ++r.slant;
            break;
        }
    }
    r.white = day >= STAR_DAYS ? 3 : day >= 16 ? 1 : 0;
    return r;
}

// Seconds into the star's burst _t seconds in on _day of December; -1: none.
double burstAt(double _t, int _day)
{
    if (_day < STAR_DAYS)
    {
        return -1.0;
    }
    const double u = std::fmod(std::max(0.0, _t), BURST_EVERY_S) - BURST_AT_S;
    return u >= 0.0 && u < BURST_S ? u : -1.0;
}

// The star with its middle at (_row, _col): a gold '*' with its rays round
// it, gold, the last of each white as _r says.
std::vector<Scene::Stroke> starStrokes(int _row, int _col, const StarRays &_r)
{
    std::vector<Scene::Stroke> out{{_row, _col, '*', YELLOW}};
    auto ray = [&](int _dr, int _dc, int _n, char _glyph)
    {
        for (int d = 1; d <= _n; ++d)
        {
            out.push_back(
                {_row + _dr * d, _col + _dc * d, _glyph, d > _n - _r.white ? SNOW : YELLOW});
        }
    };
    ray(0, -1, _r.side, '-');
    ray(0, 1, _r.side, '-');
    ray(-1, 0, _r.up, '|');
    ray(1, 0, _r.down, '|');
    ray(-1, -1, _r.slant, '\\');
    ray(1, 1, _r.slant, '\\');
    ray(-1, 1, _r.slant, '/');
    ray(1, -1, _r.slant, '/');
    return out;
}

// _r flaring _u seconds into a burst: longer, and every other SPIN_S turned
// an eighth, its slanting rays long and its straight ones short.
StarRays flared(StarRays _r, double _u)
{
    const int more = static_cast<int>(std::lround(4.0 * std::sin(M_PI * _u / FLARE_S)));
    StarRays r = _r;
    r.side += 2 * more;
    r.up += more / 2;
    r.down += more / 2;
    r.slant += more;
    r.white = std::max(r.white, 1 + more);
    if (static_cast<int>(_u / SPIN_S) % 2 == 1)
    {
        StarRays turned = r;
        turned.slant = std::max(r.up, r.side / 2);
        turned.side = 2 * r.slant + 1;
        turned.up = r.slant;
        turned.down = r.slant;
        return turned;
    }
    return r;
}

// The farthest the star's rays reach either side of its middle: Christmas
// Eve's, at the height of a burst's flare.
int starReach()
{
    constexpr int STEPS = 150;
    int reach = 0;
    for (int i = 0; i <= STEPS; ++i)
    {
        const StarRays r = flared(starRays(STAR_DAYS), FLARE_S * i / STEPS);
        reach = std::max({reach, r.side, r.slant});
    }
    return reach;
}

// The star's column.
int starCol(const Scene &_s)
{
    return _s.cols() / 6;
}

// Where the star shone: its middle, and the row under its lowest ray (-1:
// it didn't).
struct StarPlace
{
    int row = 0;
    int col = 0;
    int under = -1;
};

// The star over the sky, _top its first row, _t seconds in: the day's, or
// where that would come near the screen's own or down among the trees, the
// brightest of the days before it that doesn't, as high as it goes if it
// must.
StarPlace addStar(Scene &_s, int _top, int _day, double _t)
{
    const int col = starCol(_s);
    const double u = burstAt(_t, _day);
    for (int d = std::clamp(_day, 1, STAR_DAYS); d >= 1; --d)
    {
        const StarRays day = starRays(d);
        std::vector<StarRays> tries;
        if (d == _day || (_day > STAR_DAYS && d == STAR_DAYS))
        {
            if (u >= 0.0 && u < FLARE_S)
            {
                tries.push_back(flared(day, u));
            }
        }
        tries.push_back(day);
        for (const StarRays &r : tries)
        {
            for (int row : {_top + STAR_UP, _top + r.up})
            {
                const int under = row + std::max(r.down, r.slant) + 1;
                const std::vector<Scene::Stroke> star = starStrokes(row, col, r);
                if (under <= skyRows(_s) && _s.fits(star))
                {
                    _s.picture(star);
                    return {row, col, under};
                }
            }
        }
    }
    return {};
}

// The stable under the star: its roof, gold at the peak where the light
// falls, its walls, and the manger, empty; from the 23rd Mary and Joseph
// in it, come to Bethlehem, Mary in blue on the left and Joseph in grey on
// the right; and from Christmas Eve the baby Jesus in the manger between
// them, in a halo, gold, or bright in the burst. Keys as the sleigh's, and
// M Mary's cloak and J Joseph's.
//
//     /^\
//   /     \
// /_________\
// | o .o. o |
// | A \_/ A |
constexpr int STABLE_ROWS = 5;
constexpr int STABLE_HALF = 5;   // either side of its middle
constexpr int BETHLEHEM = 23;    // the day Mary and Joseph come to the stable
constexpr int MARY_BLUE = 33;    // bright blue on the Pi too
constexpr int JOSEPH_GREY = 252; // the Pi's plain white, under the snow's bright one

std::vector<Scene::Stroke> stable(int _top, int _middle, bool _family, bool _baby, bool _glowing)
{
    const std::string rows[STABLE_ROWS] = {"    /^\\    ", "  /     \\  ", "/_________\\",
                                           _baby     ? (_glowing ? "| o *o* o |" : "| o .o. o |")
                                           : _family ? "| o     o |"
                                                     : "|         |",
                                           _family ? "| A \\_/ A |" : "|   \\_/   |"};
    const std::string keys[STABLE_ROWS] = {"    BYB    ", "  B     B  ", "BBBBBBBBBBB",
                                           "B W YWY W B", "B M BYB J B"};
    std::vector<Scene::Stroke> out;
    for (int r = 0; r < STABLE_ROWS; ++r)
    {
        // Solid, roof and all, so no tree shows through or pokes in.
        for (std::size_t c = 0; c < rows[r].size(); ++c)
        {
            const char k = keys[r][c];
            const int colour = rows[r][c] == ' ' ? -1
                               : k == 'Y'        ? YELLOW
                               : k == 'W'        ? SNOW
                               : k == 'M'        ? MARY_BLUE
                               : k == 'J'        ? JOSEPH_GREY
                                                 : COFFEE;
            out.push_back(
                {_top + r, _middle - STABLE_HALF + static_cast<int>(c), rows[r][c], colour});
        }
    }
    return out;
}

// A wise man on his camel, facing left: his crown and his face, his robe on
// the camel's hump, the camel's head and long neck in front, its body and
// tail, and its legs, the fore pair and the hind pair. Keys as the sleigh's,
// and K his robe.
//
//         w
//   _     o
//  (')\ _/#\__
//      \(_____)~
//       /|   |\        (a step of its walk)
constexpr int KINGS = 3;
constexpr int CAMEL_ROWS = 5;
constexpr int CAMEL_W = 14;
constexpr int CAMEL_STRIDE = 17; // from one to the next
constexpr int MAGENTA = 201;
constexpr int ROBES[KINGS] = {RED, GREEN, MAGENTA};
constexpr int WALK_STEPS = 4;
constexpr double WALK_STEPS_PER_S = 3.0;
constexpr int WISE_MEN_FROM = 20; // the day they come into sight
constexpr int WISE_MEN_IN = 10;   // columns of the first camel in then: its head and its rider
constexpr const char *WALK[WALK_STEPS][2] = {
    {"/|", "|\\"}, {"||", "||"}, {"|\\", "/|"}, {"||", "||"}};

// A camel and its rider, its top-left at (_top, _left), at _step of its walk
// (-1: standing), in _robe; -1: nobody rides it, and its hump is its own.
std::vector<Scene::Stroke> camel(int _top, int _left, int _step, int _robe)
{
    const auto &legs = _step < 0 ? WALK[1] : WALK[_step % WALK_STEPS];
    const std::string rows[CAMEL_ROWS] = {"        w", "  _     o", " (')\\ _/#\\__",
                                          "     \\(_____)~",
                                          "      " + std::string(legs[0]) + "   " + legs[1]};
    const std::string keys[CAMEL_ROWS] = {"        Y", "  B     W", " BWBB BKKKBB",
                                          "     BBBBBBBBB", "      BB   BB"};
    std::vector<Scene::Stroke> out;
    for (int r = 0; r < CAMEL_ROWS; ++r)
    {
        const std::size_t from = rows[r].find_first_not_of(' ');
        const std::size_t to = rows[r].find_last_not_of(' ');
        for (std::size_t c = 0; c < rows[r].size(); ++c)
        {
            if (rows[r][c] == ' ')
            {
                // Solid between its outlines, so the trees don't show through;
                // but the snow shows between its legs, and the sky round the crown.
                if (r > 0 && r < CAMEL_ROWS - 1 && c > from && c < to)
                {
                    out.push_back({_top + r, _left + static_cast<int>(c), ' ', -1});
                }
                continue;
            }
            const char k = keys[r][c];
            const bool rider = k == 'Y' || (k == 'W' && r == 1);
            if (_robe < 0 && rider)
            {
                continue;
            }
            const int colour = k == 'Y'                 ? YELLOW
                               : k == 'W'               ? SNOW
                               : k == 'K' && _robe >= 0 ? _robe
                                                        : COFFEE;
            const char glyph = _robe < 0 && rows[r][c] == '#' ? '^' : rows[r][c];
            out.push_back({_top + r, _left + static_cast<int>(c), glyph, colour});
        }
    }
    return out;
}

// The wise men on foot, side by side: Martin wanted them close to the baby.
// Each his crown, his face and his robe.
//
//   w  w  w
//   o  o  o
//  /#\/#\/#\ .
constexpr int KING_ROWS = 3;
constexpr int KING_W = 3;

std::vector<Scene::Stroke> kingsOnFoot(int _top, int _left)
{
    std::vector<Scene::Stroke> out;
    for (int k = 0; k < KINGS; ++k)
    {
        const int left = _left + KING_W * k;
        const int robe = ROBES[k];
        for (int r = 0; r < KING_ROWS - 1; ++r) // no tree or deer between them
        {
            out.push_back({_top + r, left, ' ', -1});
            out.push_back({_top + r, left + 2, ' ', -1});
        }
        out.push_back({_top, left + 1, 'w', YELLOW});
        out.push_back({_top + 1, left + 1, 'o', SNOW});
        out.push_back({_top + 2, left, '/', robe});
        out.push_back({_top + 2, left + 1, '#', robe});
        out.push_back({_top + 2, left + 2, '\\', robe});
    }
    return out;
}

// The left of the first wise man's camel on _day, from the day they come
// into sight. Then his camel's head and he are in from the right, the
// others still behind him off the screen; by Christmas Eve he has come all
// the way.
int caravanLeft(const Scene &_s, int _day)
{
    const int start = _s.cols() - WISE_MEN_IN;
    const int goal = starCol(_s) + STABLE_HALF + 2;
    const int day = std::clamp(_day, WISE_MEN_FROM, STAR_DAYS);
    return start <= goal
               ? goal
               : start - (start - goal) * (day - WISE_MEN_FROM) / (STAR_DAYS - WISE_MEN_FROM);
}

// The left of the wise men on foot, against the stable.
int kingsLeft(const Scene &_s)
{
    return starCol(_s) + STABLE_HALF + 1;
}

// The stable's columns on _day, with the wise men standing at it from
// Christmas Eve: what nothing may stand in front of.
Columns stableAt(const Scene &_s, int _day)
{
    return {starCol(_s) - STABLE_HALF,
            _day >= STAR_DAYS ? kingsLeft(_s) + KING_W * KINGS - 1 : starCol(_s) + STABLE_HALF};
}

// The camels waiting behind them: closer than they walked.
constexpr int WAITING_STRIDE = 11;
int waitingLeft(const Scene &_s)
{
    return kingsLeft(_s) + KING_W * KINGS;
}

// The columns of the stable and of the wise men in sight on _day, for the
// trees to keep the day's bauble out from behind.
std::vector<Columns> nativityAt(const Scene &_s, int _day)
{
    std::vector<Columns> out{stableAt(_s, _day)};
    if (_day >= STAR_DAYS)
    {
        const int left = waitingLeft(_s);
        out.push_back(
            {left, std::min(_s.cols() - 1, left + CAMEL_W + WAITING_STRIDE * (KINGS - 1) - 1)});
    }
    else if (_day >= WISE_MEN_FROM)
    {
        const int left = caravanLeft(_s, _day);
        out.push_back(
            {left, std::min(_s.cols() - 1, left + CAMEL_W + CAMEL_STRIDE * (KINGS - 1) - 1)});
    }
    return out;
}

// The stable on _day of December (0: not yet), _t seconds in, on the ground,
// and from Christmas Eve the wise men standing at it.
void addStable(Scene &_s, double _t, int _day)
{
    if (_day > 0)
    {
        _s.picture(stable(_s.rows() - STABLE_ROWS, starCol(_s), _day >= BETHLEHEM,
                          _day >= STAR_DAYS, burstAt(_t, _day) >= SHOWER_FROM_S));
    }
    if (_day >= STAR_DAYS)
    {
        _s.picture(kingsOnFoot(_s.rows() - KING_ROWS, kingsLeft(_s)));
    }
}

// The stable on _day of December (0: not yet), _t seconds in, on the ground
// in front of the trees, and from the 20th the wise men: riding, each a step
// apart, or from Christmas Eve on foot at it, their camels waiting behind.
void addNativity(Scene &_s, double _t, int _day)
{
    const int top = _s.rows() - CAMEL_ROWS;
    if (_day >= STAR_DAYS)
    {
        for (int k = KINGS - 1; k >= 0; --k) // the nearest in front
        {
            _s.picture(camel(top, waitingLeft(_s) + WAITING_STRIDE * k, -1, -1));
        }
    }
    addStable(_s, _t, _day);
    if (_day < WISE_MEN_FROM || _day >= STAR_DAYS)
    {
        return;
    }
    const int left = caravanLeft(_s, _day);
    const int step = static_cast<int>(std::floor(std::max(0.0, _t) * WALK_STEPS_PER_S));
    for (int k = 0; k < KINGS; ++k)
    {
        _s.picture(camel(top, left + CAMEL_STRIDE * k, step + k, ROBES[k]));
    }
}

// From Christmas Eve, the star's light, behind the rest: its beam down onto
// the stable, and in a burst, its rings of light going out across the sky
// and gold falling down the beam.
void addStarlight(Scene &_s, const StarPlace &_star, int _day, double _t)
{
    if (_day < STAR_DAYS || _star.under < 0)
    {
        return;
    }
    const int roof = _s.rows() - STABLE_ROWS;
    for (int r = _star.under; r < roof; ++r)
    {
        _s.behind(r, _star.col, ':', YELLOW);
    }
    const double u = burstAt(_t, _day);
    if (u < 0.0)
    {
        return;
    }
    for (int k = 0; k < RINGS; ++k)
    {
        const double age = u - 0.3 - RING_GAP_S * k;
        if (age < 0.0 || age > RING_S)
        {
            continue;
        }
        const double radius = 2.0 + age * RING_COLS_PER_S;
        const char glyph = age < 0.7 ? '*' : age < 1.6 ? '+' : '.';
        const int colour = k % 2 == 0 ? YELLOW : SNOW;
        const int n = static_cast<int>(radius * 6.0);
        for (int i = 0; i < n; ++i)
        {
            const double a = 2.0 * M_PI * i / n;
            const int row = _star.row + static_cast<int>(std::lround(radius * std::sin(a) / 2.0));
            const int col = _star.col + static_cast<int>(std::lround(radius * std::cos(a)));
            if (row < roof)
            {
                _s.spark(row, col, glyph, colour);
            }
        }
    }
    for (int i = 0; i < SHOWER; ++i)
    {
        const double born = SHOWER_FROM_S + i * (BURST_S - SHOWER_FROM_S - 1.5) / SHOWER;
        const double age = u - born;
        const int row = _star.under + static_cast<int>(age * SHOWER_ROWS_PER_S);
        if (age < 0.0 || row >= roof)
        {
            continue; // not yet, or come down on the stable
        }
        const double spread = std::sin(i * 2.4) * (row - _star.under) * 0.3;
        _s.spark(row, _star.col + static_cast<int>(std::lround(spread)), i % 3 == 0 ? '*' : '.',
                 i % 2 == 0 ? YELLOW : SNOW);
    }
}

// Whether _v shows one of the lists that dress for the season: the sizes,
// the top list (coffee or the timer) or the timers. A round of the catching
// game hides them; so does a timer that has ended.
bool onAList(const View &_v)
{
    // One dough's own screen is no list.
    const bool list = _v.choosingActivity || _v.timerList ||
                      (_v.bakingList && _v.phoneLevel < 2) || _v.sourdough || _v.pizza ||
                      _v.musicList || (!_v.choosingMode && _v.choosingSize);
    return list && _v.overlay == Overlay::None && !_v.catchGame.on && !_v.showDone;
}

// _v as it stood on its _index-th entry, for the snow an arrow shook off it.
void standAt(View &_v, int _index)
{
    if (_v.choosingActivity)
    {
        _v.activityIndex = _index;
        _v.activityScroll = -1.0;
    }
    else if (_v.timerList)
    {
        _v.timerIndex = _index;
        _v.timerScroll = -1.0;
    }
    else if (_v.sourdough)
    {
        _v.doughIndex = _index;
        _v.doughScroll = -1.0;
    }
    else if (_v.pizza)
    {
        _v.pizzaIndex = _index;
        _v.pizzaScroll = -1.0;
    }
    else if (_v.bakingList && _v.phoneLevel > 0)
    {
        _v.phoneIndex = _index;
        _v.phoneScroll = -1.0;
    }
    else if (_v.bakingList)
    {
        _v.bakingIndex = _index;
        _v.bakingScroll = -1.0;
    }
    else if (_v.musicList)
    {
        _v.musicIndex = _index;
        _v.musicScroll = -1.0;
    }
    else
    {
        _v.sizeIndex = _index;
        _v.sizeScroll = -1.0;
    }
}

// Snow lying on a screen's big glyphs once it has stood still _stoodS
// seconds: in the cell over each cell of a glyph's top (█ or ▀, on a row with
// no glyph on the row above). Each cell has its own times, from where it is:
// a flake (stage 1) after 2 to 14 s, a layer (2) 6 to 26 s after that, and
// on a third of them a drift (3) 25 to 85 s later still. _still: the screen's
// rows drawn without animation.
struct Lying
{
    int row;
    int col;
    int stage;
};

// The cells snow can lie in: over each cell of a glyph's top, as row * 1000
// + col, in order.
std::vector<int> topsOf(const std::vector<std::string> &_still)
{
    static const std::string FULL = "\xE2\x96\x88";  // █
    static const std::string UPPER = "\xE2\x96\x80"; // ▀
    static const std::string LOWER = "\xE2\x96\x84"; // ▄
    std::vector<int> out;
    std::vector<std::vector<Cell>> rows;
    for (const std::string &r : _still)
    {
        rows.push_back(paintedCells(r));
    }
    for (std::size_t r = 1; r < rows.size(); ++r)
    {
        const auto &above = rows[r - 1];
        const bool covered =
            std::any_of(above.begin(), above.end(), [&](const Cell &_c)
                        { return _c.glyph == FULL || _c.glyph == UPPER || _c.glyph == LOWER; });
        if (covered)
        {
            continue; // not a top
        }
        for (std::size_t c = 0; c < rows[r].size() && c < above.size(); ++c)
        {
            const std::string &g = rows[r][c].glyph;
            if ((g == FULL || g == UPPER) && above[c].glyph == " ")
            {
                out.push_back((static_cast<int>(r) - 1) * 1000 + static_cast<int>(c));
            }
        }
    }
    return out;
}

// How much lies in the cell _at once the glyph under it has stood _stoodS:
// 0 none, 1 a flake, 2 a layer, 3 a drift.
int snowStage(int _at, double _stoodS)
{
    // The times are from where the glyph's own cell is, a row down.
    const unsigned h = scramble(static_cast<unsigned>(_at + 1000) + 31u);
    const double flake = 2.0 + static_cast<double>(h % 120) / 10.0;
    const double layer = flake + 6.0 + static_cast<double>((h >> 8) % 200) / 10.0;
    const double drift =
        (h >> 16) % 3 == 0 ? layer + 25.0 + static_cast<double>((h >> 18) % 600) / 10.0 : 1e9;
    return _stoodS >= drift ? 3 : _stoodS >= layer ? 2 : _stoodS >= flake ? 1 : 0;
}

std::vector<Lying> lyingOn(const std::vector<std::string> &_still, double _stoodS)
{
    std::vector<Lying> out;
    if (_stoodS <= 0.0)
    {
        return out;
    }
    for (const int at : topsOf(_still))
    {
        const int stage = snowStage(at, _stoodS);
        if (stage > 0)
        {
            out.push_back({at / 1000, at % 1000, stage});
        }
    }
    return out;
}

// The snow on a list whose numbers changed where it stands. _were: the
// list as it stood before each change, the latest first, and how long ago
// that change was. Martin: "83 to 81 ... all snow on 8 should stay and a
// little snow should stay on the 1 with a few cols of snow being wiped".
// A cell's snow has lain since the cell last became a top: over a top that
// every change left a top it is as old as the standstill, over a new one
// as old as the change that brought it. The snow over a top that a change
// took away is thrown off then.
struct ListSnow
{
    std::vector<Lying> lying;
    std::vector<std::pair<std::vector<Lying>, double>> thrown; // and how long ago
};

ListSnow snowOn(const std::vector<std::string> &_still, double _stoodS,
                const std::vector<std::pair<std::vector<std::string>, double>> &_were)
{
    ListSnow out;
    if (_stoodS <= 0.0)
    {
        return out;
    }
    // tops[0]: now. tops[k]: before the k-th change back, which was
    // ended[k] ago (ended[0]: now).
    std::vector<std::vector<int>> tops{topsOf(_still)};
    std::vector<double> ended{0.0};
    for (const auto &[body, agoS] : _were)
    {
        if (agoS >= _stoodS)
        {
            break; // from before the list stood still: that snow is off
        }
        tops.push_back(topsOf(body));
        ended.push_back(agoS);
    }
    // How long the cell _at had been a top when the list was as tops[_k].
    const auto stood = [&](int _at, std::size_t _k)
    {
        for (std::size_t j = _k + 1; j < tops.size(); ++j)
        {
            if (!std::binary_search(tops[j].begin(), tops[j].end(), _at))
            {
                return ended[j] - ended[_k];
            }
        }
        return _stoodS - ended[_k];
    };
    for (const int at : tops[0])
    {
        const int stage = snowStage(at, stood(at, 0));
        if (stage > 0)
        {
            out.lying.push_back({at / 1000, at % 1000, stage});
        }
    }
    for (std::size_t k = 1; k < tops.size() && ended[k] < SHAKEN_S; ++k)
    {
        std::vector<Lying> off;
        for (const int at : tops[k])
        {
            const int stage = snowStage(at, stood(at, k));
            if (stage > 0 && !std::binary_search(tops[k - 1].begin(), tops[k - 1].end(), at))
            {
                off.push_back({at / 1000, at % 1000, stage});
            }
        }
        if (!off.empty())
        {
            out.thrown.emplace_back(std::move(off), ended[k]);
        }
    }
    return out;
}

void addLying(Scene &_s, const std::vector<Lying> &_lying)
{
    for (const Lying &l : _lying)
    {
        _s.put(l.row, l.col,
               l.stage == 1   ? std::string(".")
               : l.stage == 2 ? std::string("\xE2\x96\x84")  // ▄
                              : std::string("\xE2\x96\x88"), // █
               SNOW);
    }
}

// The snow that lay on the sizes, _agoS seconds after an arrow shook it off:
// it hops, flies out from the middle of the number it lay on, the faster the
// further out it lay, and falls, faster and faster, into the open beside and
// below it, until it is lost in the forest or off the screen.
void addShakenOff(Scene &_s, const std::vector<Lying> &_lying, double _agoS)
{
    const int bottom = _s.rows() >= 12 && _s.cols() >= 40 ? skyRows(_s) : _s.rows();
    // The middle of what lay on each row: one number's top.
    std::vector<std::pair<int, int>> spans(static_cast<std::size_t>(_s.rows()), {_s.cols(), -1});
    for (const Lying &l : _lying)
    {
        auto &[from, to] = spans[static_cast<std::size_t>(std::clamp(l.row, 0, _s.rows() - 1))];
        from = std::min(from, l.col);
        to = std::max(to, l.col);
    }
    for (const Lying &l : _lying)
    {
        const auto &[from, to] =
            spans[static_cast<std::size_t>(std::clamp(l.row, 0, _s.rows() - 1))];
        const unsigned h = scramble(static_cast<unsigned>(l.row * 1000 + l.col) + 77u);
        const double out = (l.col - (from + to) / 2.0) * 4.0 +
                           static_cast<double>(static_cast<int>(h % 5) - 2) * 2.0; // cols/s
        const double hop = 3.0 + static_cast<double>((h >> 4) % 4);                // rows/s up
        const int row =
            l.row + static_cast<int>(std::lround(0.5 * SHAKEN_FALL * _agoS * _agoS - hop * _agoS));
        const int col = l.col + static_cast<int>(std::lround(out * _agoS));
        if (row < bottom)
        {
            _s.put(row, col, l.stage >= 2 ? '*' : '.', SNOW);
        }
    }
}

void addSnow(Scene &_s, double _t)
{
    for (const Flake &f : snow(_t, _s.cols(), _s.rows()))
    {
        _s.flake(f.row, f.col, f.glyph, f.glyph == '*' ? TEXT : DIM);
    }
}

// New Year's rockets over the Christmas sky, _t seconds in, as many as _v
// says go up; and at New Year the show an arrow sets off over a list. Before
// the snow, which keeps clear of them.
void addRockets(Scene &_s, const View &_v, double _t)
{
    for (const Spark &sp : rockets(_t, _v.rocketsPerS, _s.cols(), _s.rows()))
    {
        _s.spark(sp.row, sp.col, sp.glyph, sp.colour);
    }
    if (_v.newYear && (onAList(_v) || (_v.choosingMode && _v.overlay == Overlay::None)))
    {
        for (const Spark &sp : pickShow(_v.pickedAgoS, _v.picks, _s.cols(), _s.rows()))
        {
            _s.spark(sp.row, sp.col, sp.glyph, sp.colour);
        }
    }
}

// HAPPY NEW YEAR in fireworks, on New Year's Eve and New Year's Day, in the
// biggest letters there is room for in the open sky, from row _top down:
// whole or not at all, and never over a brew. In front of all the scene, and
// last: Santa, the star and the snow give way to them.
void addWords(Scene &_s, const View &_v, int _top)
{
    if (_v.wordsT < 0.0 || _v.catchGame.on || _v.phase == Phase::Ready ||
        _v.phase == Phase::Brewing)
    {
        return;
    }
    const int sky = skyRows(_s);
    for (const WordsLayout &l : wordsLayouts())
    {
        const int left = (_s.cols() - l.cols()) / 2;
        for (int top = _top; left >= 0 && top + l.rows() <= sky; ++top)
        {
            if (!_s.clear({top, left, top + l.rows() - 1, left + l.cols() - 1}))
            {
                continue;
            }
            const WordsShow show = wordsShow(_v.wordsT, l, top, left, _s.cols(), _s.rows());
            for (const Spark &sp : show.rockets)
            {
                _s.spark(sp.row, sp.col, sp.glyph, sp.colour);
            }
            for (const WordsShow::Dark &d : show.dark)
            {
                for (int r = d.row; r < d.row + d.rows; ++r)
                {
                    for (int c = d.col; c < d.col + d.cols; ++c)
                    {
                        _s.darken(r, c);
                    }
                }
            }
            for (const Spark &sp : show.letters)
            {
                _s.put(sp.row, sp.col, sp.glyph, sp.colour);
            }
            return;
        }
    }
}

// The whole of it, over rows _first on of _out; _still is those rows drawn
// without animation. A screen too small for the forest and the sleigh still
// gets the snow. _shaken: the snow an arrow has just shaken off the sizes.
// The reindeer of the catching game, its legs on _ground and its left edge at
// _col, facing the way it last went; its legs change step as it goes. Solid,
// so the trees behind don't show through it.
void addCatcher(Scene &_s, int _col, bool _left, int _ground)
{
    const bool step = (_col / DEER_STEP) % 2 != 0;
    const std::string rows[] = {"        \\|/\\|/", "   _____(o o)", " ~/      \\@/",
                                step ? "   ||----||" : "   /\\----/\\"};
    std::vector<Scene::Stroke> strokes;
    for (int r = 0; r < 4; ++r)
    {
        std::string row = rows[r];
        row.resize(static_cast<std::size_t>(CATCHER_W), ' ');
        if (_left)
        {
            std::reverse(row.begin(), row.end());
            std::transform(row.begin(), row.end(), row.begin(), mirrored);
        }
        const auto first = row.find_first_not_of(' ');
        const auto last = row.find_last_not_of(' ');
        for (auto c = first; first != std::string::npos && c <= last; ++c)
        {
            strokes.push_back({_ground - 3 + r, _col + static_cast<int>(c), row[c],
                               row[c] == ' '   ? -1
                               : row[c] == '@' ? RED
                                               : COFFEE});
        }
    }
    _s.picture(strokes);
}

// Text on _row with its middle at _middle, kept on the screen; whole or not
// at all.
void addLabel(Scene &_s, int _row, int _middle, const std::string &_text, int _colour)
{
    const int width = static_cast<int>(_text.size());
    const int left = std::clamp(_middle - width / 2, 0, std::max(0, _s.cols() - width));
    std::vector<Scene::Stroke> strokes;
    for (int i = 0; i < width; ++i)
    {
        strokes.push_back({_row, left + i, _text[static_cast<std::size_t>(i)], _colour});
    }
    _s.picture(strokes);
}

// The catching game (catchgame.hpp): Santa's passes, the presents he throws,
// "[+]" in their wrapping and ribbon, and the reindeer on the snow, with "+1"
// over it as one lands on its back and the score over it at the end. What
// it misses goes on down and lies on the snow until the round is over.
void addCatchGame(Scene &_s, const CatchView &_g)
{
    constexpr double MISSED_FALL_S = 0.35; // on from its back's height to the snow
    const int ground = _s.rows() - 1;
    const int back = ground - 3;  // where a present lands on its back
    const int thrown = TEAM_ROWS; // under the sleigh, as for addPresents
    const RoundSleigh sleigh = roundSleigh(_g.t, _g.cols);
    if (sleigh.flying)
    {
        const int x = static_cast<int>(std::lround(sleigh.x));
        addTeam(_s, 0, sleigh.goingLeft ? x - (teamWidth() - 1 - SACK_COL) : x - SACK_COL,
                sleigh.goingLeft, _g.t);
    }
    addCatcher(_s, _g.deerCol, _g.deerLeft, ground);
    const auto gifts = roundGifts(_g.cols, _g.seed);
    for (std::size_t i = 0; i < gifts.size() && i < _g.gifts.size(); ++i)
    {
        const Gift &gift = gifts[i];
        const double since = _g.t - gift.at;
        if (since < 0.0 || (_g.gifts[i] == Caught::Yes && since >= CATCH_FALL_S))
        {
            continue; // not thrown yet, or caught
        }
        int row = 0;
        double col = gift.to;
        if (since < CATCH_FALL_S)
        {
            const double f = since / CATCH_FALL_S;
            row = thrown + static_cast<int>(std::lround((back - thrown) * f * f));
            col = gift.from + (gift.to - gift.from) * f;
        }
        else
        {
            const double f = std::min(1.0, (since - CATCH_FALL_S) / MISSED_FALL_S);
            row = back + static_cast<int>(std::lround((ground - back) * f));
        }
        const int c = static_cast<int>(std::lround(col));
        const int *wrap = WRAPS[i % 4];
        _s.picture(
            {{row, c, '[', wrap[0]}, {row, c + 1, '+', wrap[1]}, {row, c + 2, ']', wrap[0]}});
    }
    const int over = _g.deerCol + CATCHER_W / 2;
    if (_g.sinceCatch >= 0.0 && _g.sinceCatch < 0.8)
    {
        addLabel(_s, ground - 5 - (_g.sinceCatch > 0.4 ? 1 : 0), over, "+1", YELLOW);
    }
    const bool ended = _g.t >= roundLength(_g.cols, _g.seed);
    const std::string score =
        !ended ? "caught " + std::to_string(_g.caught)
               : std::to_string(_g.caught) + " of " + std::to_string(gifts.size()) + " caught" +
                     (_g.newBest ? ", a new best!" : ", best " + std::to_string(_g.best));
    addLabel(_s, ground - 4, over, score, ended ? YELLOW : SNOW);
}

void addChristmasScene(std::vector<std::string> &_out, int _first,
                       const std::vector<std::string> &_still, const View &_v,
                       const std::vector<Lying> &_shaken = {},
                       const std::vector<std::pair<std::vector<std::string>, double>> &_were = {})
{
    Scene s(_out, _first, _still);
    const bool room = s.rows() >= 12 && s.cols() >= 40;
    // The wise men, but not in the catching game: the deer has the ground.
    const bool wiseMen = room && _v.decemberDay > 0 && !_v.catchGame.on;
    Columns bauble;
    Forest forest;
    StarPlace starlight;
    if (room)
    {
        forest = addForest(s, _v.animT, _v.decemberDay,
                           wiseMen ? nativityAt(s, _v.decemberDay) : std::vector<Columns>{},
                           !_v.catchGame.on, wiseMen ? stableAt(s, _v.decemberDay) : Columns{});
        bauble = forest.bauble;
        starlight = addStar(s, 0, _v.decemberDay, _v.animT);
        if (wiseMen)
        {
            addNativity(s, _v.animT, _v.decemberDay);
        }
    }
    if (onAList(_v))
    {
        const ListSnow snow = snowOn(_still, _v.sizeStillS, _were);
        addLying(s, snow.lying);
        for (const auto &[off, agoS] : snow.thrown)
        {
            addShakenOff(s, off, agoS);
        }
        addShakenOff(s, _shaken, _v.shakenAgoS);
    }
    if (room)
    {
        std::vector<Columns> clear{bauble};
        if (wiseMen)
        {
            clear.push_back(stableAt(s, _v.decemberDay));
        }
        addFamily(s, forest); // behind the presents, nearer
        addPresents(s, 0, _v.animT, clear, !_v.catchGame.on);
        if (_v.catchGame.on)
        {
            addCatchGame(s, _v.catchGame); // Santa's busy with the game
        }
        else
        {
            addSleigh(s, 0, _v.animT);
        }
    }
    addRockets(s, _v, _v.animT);
    addSnow(s, _v.animT);
    if (room)
    {
        if (wiseMen)
        {
            addStarlight(s, starlight, _v.decemberDay, _v.animT);
        }
        addSky(s, _v.animT);
        addWords(s, _v, 0);
    }
    s.paintInto(_out, _v.mode);
}

// The screensaver's reindeer, at Christmas, along the bottom _rows of the
// screen: walking, or head down grazing, in front of whatever is there.
void addReindeer(std::vector<std::string> &_out, const View &_v, int _cols, int _rows)
{
    // ASCII text at (_row, _col), clipped to the screen; spaces show what's behind.
    // _solid: the gaps inside the text cover what's behind too (a body).
    auto put = [&](int _row, int _col, const std::string &_text, int _colour, bool _solid = false)
    {
        if (_row < 0 || _row >= _rows)
        {
            return;
        }
        for (std::size_t i = 0; i < _text.size();)
        {
            if (_text[i] == ' ')
            {
                ++i;
                continue;
            }
            std::size_t end = i;
            while (end < _text.size() && (_solid || _text[end] != ' '))
            {
                ++end;
            }
            int col = _col + static_cast<int>(i);
            std::string run = _text.substr(i, end - i);
            if (col < 0)
            {
                run = -col < static_cast<int>(run.size())
                          ? run.substr(static_cast<std::size_t>(-col))
                          : std::string();
                col = 0;
            }
            if (col + static_cast<int>(run.size()) > _cols)
            {
                run = col < _cols ? run.substr(0, static_cast<std::size_t>(_cols - col))
                                  : std::string();
            }
            if (!run.empty())
            {
                std::string &row = _out[static_cast<std::size_t>(_row)];
                row = textkit::overlayInto(
                    row, col, textkit::paint(run, static_cast<uint8_t>(_colour), _v.mode), _v.mode);
            }
            i = end;
        }
    };

    // The reindeer, head first to the right: walking, or head down grazing.
    for (const Deer &d : herd(_v.saverT, _cols))
    {
        const int x = d.col;
        if (d.grazing)
        {
            put(_rows - 4, x, "    _______", COFFEE, true);
            put(_rows - 3, x, " ~/        \\  \\|/\\|/", COFFEE, true);
            put(_rows - 2, x, "   ||----||\\\\_(o o)", COFFEE, true);
            put(_rows - 1, x, "   ||    ||   \\ /", COFFEE, true);
            put(_rows - 1, x + 15, "@", RED); // the nose, in the grass
        }
        else
        {
            put(_rows - 4, x, "        \\|/\\|/", COFFEE, true);
            put(_rows - 3, x, "   _____(o o)", COFFEE, true);
            put(_rows - 2, x, " ~/      \\ /", COFFEE, true);
            put(_rows - 2, x + 10, "@", RED); // the nose
            put(_rows - 1, x, d.step ? "   ||----||" : "   /\\----/\\", COFFEE, true);
        }
    }
}

// Christmas's greeting, on the sky and in the garland: up to 26 December;
// from the 27th the New Year has the sky.
bool greets(const View &_v)
{
    return _v.season == Season::Christmas && !_v.newYear;
}

// The greeting's letters are red and green in turn, each word's first red.
int greetingColour(int _letter)
{
    return _letter % 2 == 0 ? RED : GREEN;
}

// MERRY over CHRISTMAS on the screensaver's sky, in the big font: at scale 2
// or 1, the first at which CHRISTMAS fits between the star's reach and the
// right edge, the words above the trees. Centred there, MERRY's snow on
// row 4, under the line that says what wakes it and the timers'. Each letter
// red or green, and snow on it: a lower half block over each column whose
// top pixel is lit. Painted into _scene's rows, for the scene to draw over:
// a backdrop. The box the words take; an empty one when there's no room.
Box addGreeting(std::vector<std::string> &_scene, const View &_v, int _cols, int _rows)
{
    const std::string words[] = {"MERRY", "CHRISTMAS"};
    constexpr int TOP = 4;
    const int left = _cols / 6 + starReach() + CLEAR + 1; // past the star, as starCol places it
    const int right = _cols - 2;
    for (int scale = 2; scale >= 1; --scale)
    {
        const int high = hugeRows(scale);
        const int wide = hugeWidth(words[1], scale);
        const int bottom = TOP + 2 * (high + 1) - 1;
        if (wide > right - left + 1 || bottom > _rows - 7)
        {
            continue;
        }
        const int middle = left + (right - left + 1) / 2;
        for (int w = 0; w < 2; ++w)
        {
            const int snowRow = TOP + w * (high + 1);
            Row snow(_v.mode);
            std::vector<Row> lines(static_cast<std::size_t>(high), Row(_v.mode));
            snow.pad(middle - hugeWidth(words[w], scale) / 2);
            for (Row &l : lines)
            {
                l.pad(snow.w);
            }
            for (std::size_t k = 0; k < words[w].size(); ++k)
            {
                const auto glyph = hugeNumber(words[w].substr(k, 1), scale);
                const int colour = greetingColour(static_cast<int>(k));
                for (std::size_t i = 0; i < glyph.size(); ++i)
                {
                    lines[i].add(glyph[i], colour);
                }
                for (const Cell &c : paintedCells(glyph.front()))
                {
                    const bool lit = c.glyph == "\xE2\x96\x80" || c.glyph == "\xE2\x96\x88";
                    if (lit)
                    {
                        snow.add("\xE2\x96\x84", SNOW);
                    }
                    else
                    {
                        snow.add(" ");
                    }
                }
            }
            _scene[static_cast<std::size_t>(snowRow)] = snow.finish(_cols);
            for (int i = 0; i < high; ++i)
            {
                _scene[static_cast<std::size_t>(snowRow + 1 + i)] =
                    lines[static_cast<std::size_t>(i)].finish(_cols);
            }
        }
        return {TOP, middle - wide / 2, bottom, middle - wide / 2 + wide - 1};
    }
    return {};
}

// The screensaver: the time of day in big digits, drifting around the screen
// and changing colour at each edge, with the count under it. The Gina stays
// connected, so a cup on the scale brings the brew screen back.
std::vector<std::string> saverScreen(const View &_v, int _cols, int _rows)
{
    static const int COLOURS[] = {180, 220, 46, 51, 201, 208};
    const int scale = std::clamp(hugeScaleFor("88:88", _cols * 2 / 3, _rows / 2), 1, 3);
    const auto clock = hugeNumber(_v.saverClock.empty() ? "--:--" : _v.saverClock, scale);

    std::string info;
    if (_v.brews > 0)
    {
        info = std::to_string(_v.brews) + (_v.brews == 1 ? " brew" : " brews");
        if (_v.streak > 0)
        {
            info += "  \xC2\xB7  " + std::to_string(_v.streak) + " in a row";
        }
        info += "  \xC2\xB7  ";
    }
    // Disconnected, no weight arrives, so only a key (or a tap) can wake it.
    if (_v.saverConnected)
    {
        info += _v.touch ? "put a cup on, tap or press a key" : "put a cup on or press a key";
    }
    else
    {
        info += _v.touch ? "tap or press a key to brew" : "press a key to brew";
    }

    const int clockW = textkit::displayWidth(clock.front());
    const int timersW = textkit::displayWidth(_v.saverTimers);
    const int boxW = std::max({clockW, textkit::displayWidth(info), timersW});
    const int boxH = static_cast<int>(clock.size()) + 2 + (_v.saverTimers.empty() ? 0 : 1);
    // At Christmas the bottom of the screen is the ground, for the trees and
    // the reindeer; the clock bounces above it.
    if (_v.season == Season::Christmas)
    {
        // The scene is the show: no clock, only what wakes it, up top.
        std::vector<std::string> scene(static_cast<std::size_t>(_rows),
                                       textkit::emptyRow(_cols, _v.mode));
        if (_rows > 2)
        {
            scene[1] = centredRow(_v, _cols, info, DIM);
        }
        if (_rows > 3 && !_v.saverTimers.empty())
        {
            scene[2] = centredRow(_v, _cols, _v.saverTimers, TEXT);
        }
        // The landscape of every other screen, Santa across the sky below
        // the line that says what wakes it, and the reindeer in front.
        const std::vector<std::string> still = scene; // what must stay readable
        const bool room = _rows >= 12 && _cols >= 40;
        // The greeting is a backdrop on the sky, not the screen's own: the
        // scene goes in front of it and nothing keeps clear of it, but the
        // stars don't twinkle among its letters.
        Box greeting = room && greets(_v) ? addGreeting(scene, _v, _cols, _rows) : Box{};
        if (greeting.bottom >= greeting.top)
        {
            greeting = {greeting.top - 1, greeting.left - 1, greeting.bottom + 1,
                        greeting.right + 1};
        }
        Scene world(scene, 0, still);
        world.snowBehind(greeting);
        StarPlace starlight;
        Forest forest;
        if (room)
        {
            forest = addForest(
                world, _v.saverT, _v.decemberDay,
                _v.decemberDay > 0 ? nativityAt(world, _v.decemberDay) : std::vector<Columns>{},
                true, _v.decemberDay > 0 ? stableAt(world, _v.decemberDay) : Columns{});
            const Columns bauble = forest.bauble;
            starlight = addStar(world, 3, _v.decemberDay, _v.saverT);
            addNativity(world, _v.saverT, _v.decemberDay);
            std::vector<Columns> clear{bauble};
            if (_v.decemberDay > 0)
            {
                clear.push_back(stableAt(world, _v.decemberDay));
            }
            addFamily(world, forest); // behind the presents, nearer
            addPresents(world, 3, _v.saverT, clear);
            addSleigh(world, 3, _v.saverT);
        }
        addRockets(world, _v, _v.saverT);
        addSnow(world, _v.saverT);
        if (room)
        {
            addStarlight(world, starlight, _v.decemberDay, _v.saverT);
            addSky(world, _v.saverT, greeting);
            addWords(world, _v, 3); // under the line that says what wakes it, and the timers'
        }
        world.paintInto(scene, _v.mode);
        if (_rows >= 8)
        {
            addReindeer(scene, _v, _cols, _rows);
            if (room)
            {
                // They graze behind the stable, not in front of the holy
                // family, and behind the family out for their tree.
                Scene front(scene, 0, still);
                addStable(front, _v.saverT, _v.decemberDay);
                addFamily(front, forest);
                front.paintInto(scene, _v.mode);
            }
        }
        return scene;
    }
    const Bounce b = bounce(_v.saverT, _cols, _rows, boxW, boxH);
    const int colour = COLOURS[b.bounces % 6];

    std::vector<std::string> out(static_cast<std::size_t>(_rows),
                                 textkit::emptyRow(_cols, _v.mode));
    auto place = [&](int _row, const std::string &_text, int _width, int _colour)
    {
        if (_row < 0 || _row >= _rows)
        {
            return;
        }
        Row r(_v.mode);
        r.add(std::string(static_cast<std::size_t>(b.col + (boxW - _width) / 2), ' '));
        r.add(_text, _colour);
        out[static_cast<std::size_t>(_row)] = r.finish(_cols);
    };
    for (std::size_t i = 0; i < clock.size(); ++i)
    {
        place(b.row + static_cast<int>(i), clock[i], clockW, colour);
    }
    place(b.row + static_cast<int>(clock.size()) + 1, info, textkit::displayWidth(info), DIM);
    place(b.row + static_cast<int>(clock.size()) + 2, _v.saverTimers, timersW, TEXT);
    return out;
}

// At Christmas, the banner's empty middle up to column _to: a string of
// baubles, a star every fourth, the colours moving along it once a second;
// up to 26 December, Merry Christmas in its middle, when there's a bauble's
// spacing of garland either side. Plain ASCII, in colours the Pi's console
// has.
void addGarland(Row &_r, const View &_v, int _to)
{
    constexpr int STRING = 64; // the Pi's dark green, as the saver's trees
    constexpr int MARGIN = 3;
    constexpr int SPACING = 5;
    const int from = _r.w + MARGIN;
    const int n = _to - MARGIN - from;
    if (n < 20)
    {
        return; // no room to be a garland
    }
    static const int BAUBLES[] = {RED, YELLOW, KEY, 90};
    const int shift = static_cast<int>(std::floor(std::max(0.0, _v.animT)));
    _r.pad(from);
    std::string run;
    int runColour = STRING;
    auto put = [&](const char *_glyph, int _colour)
    {
        if (_colour != runColour && !run.empty())
        {
            _r.add(run, runColour);
            run.clear();
        }
        runColour = _colour;
        run += _glyph;
    };
    const std::string words = " Merry Christmas ";
    const int wordsW = static_cast<int>(words.size());
    const int wordsAt = greets(_v) && n >= wordsW + 2 * SPACING ? (n - wordsW) / 2 : -1;
    int letter = 0; // in its word
    for (int i = 0; i < n; ++i)
    {
        if (wordsAt >= 0 && i >= wordsAt && i < wordsAt + wordsW)
        {
            const std::string c = words.substr(static_cast<std::size_t>(i - wordsAt), 1);
            letter = c == " " ? 0 : letter + 1;
            put(c.c_str(), c == " " ? STRING : greetingColour(letter - 1));
            continue;
        }
        if (i % SPACING != SPACING / 2)
        {
            put("~", STRING);
            continue;
        }
        const int k = i / SPACING;
        if (k % 4 == 3)
        {
            put("*", (k + shift) % 2 == 0 ? YELLOW : TEXT); // a star, twinkling
        }
        else
        {
            put("o", BAUBLES[(k + shift) % 4]);
        }
    }
    _r.add(run, runColour);
}

bool playing(const View &_v);

// Whether the top bar shows the scale's weight: on every screen but the brew
// screen and calibrating, where the weight is the screen. Something put on
// the scale shows wherever you are, and t zeroes it, without a brew.
bool weightInTitle(const View &_v)
{
    if (!_v.connected || !_v.hasReading)
    {
        return false;
    }
    if (playing(_v))
    {
        return true; // the game has the body, brew screen or not
    }
    if (_v.overlay == Overlay::Calibrate)
    {
        return false;
    }
    return _v.overlay != Overlay::None || _v.choosingMode || _v.choosingSize || !_v.card.empty();
}

// The timers' countdowns in the top bar, in every mode, soonest first, as
// many as fit before _end.
static void addTimerBar(Row &_left, const View &_v, int _end)
{
    const kitchen::Stopwatch *watch = _v.stopwatch ? &*_v.stopwatch : nullptr;
    const std::string bar = kitchen::timerBar(watch, _v.timers, _v.wallNow, _end - _left.w - 2);
    if (!bar.empty())
    {
        _left.add("  ");
        _left.add(bar, TEXT);
    }
}

// The top bar's left, for a right side _rightW wide: all of it but the
// garland. Each part is there whole or not at all.
static Row titleLeft(const View &_v, int _rightW)
{
    if (_v.timerMode)
    {
        // No scale here: no mark, no name, no battery, no weight.
        Row left(_v.mode);
        left.add("   " + _v.kitchenTitle, TITLE);
        addTimerBar(left, _v, _v.cols - _rightW);
        return left;
    }

    // Left to right, what can't change width first: the mark, the name, the
    // battery's bar (its place left empty until the battery is known). What the link is doing
    // comes after them, so nothing moves when the scale connects.
    Row left(_v.mode);
    left.add(" ");
    if (_v.connected)
    {
        left.add("\xE2\x96\xA0", GREEN); // ■
    }
    else
    {
        left.add("\xC2\xB7", DIM); // ·
    }
    left.add(" " + (_v.scaleName.empty() ? std::string("GINA") : _v.scaleName), TITLE);
    left.add("  ");
    constexpr int CELLS = 5;
    if (_v.battery >= 0)
    {
        const int lit = batteryCells(_v.battery, CELLS);
        left.add(repeated(FULL, lit), scaleBatteryColour(_v));
        left.add(repeated(SHADE, CELLS - lit), TRACK);
    }
    else
    {
        left.add(std::string(CELLS, ' ')); // its place, kept
    }
    left.add(" ");
    if (weightInTitle(_v))
    {
        // Right-aligned in a place of its own: nothing moves as it changes.
        constexpr int FIELD = 10; // " -1234.5 g"
        std::string w = gramsText(_v.net) + " g";
        w.insert(0, static_cast<std::size_t>(std::max(0, FIELD - textkit::displayWidth(w))), ' ');
        if (left.w + textkit::displayWidth(w) + _rightW <= _v.cols)
        {
            left.add(w, TEXT);
        }
    }
    // The countdowns before the link's status: a timer is what the kitchen
    // is waiting on, and the status comes back by itself.
    addTimerBar(left, _v, _v.cols - _rightW);
    if (!_v.connected && !_v.link.empty())
    {
        const std::string status = " " + _v.link;
        if (left.w + textkit::displayWidth(status) + _rightW <= _v.cols)
        {
            left.add(status, DIM);
        }
    }
    return left;
}

std::string titleRow(const View &_v)
{
    // The right side (profile, count, streak) is the game and always shows;
    // the left gives up its least useful part, the calibration, when the two
    // don't fit.
    std::string right = _v.profile != nullptr ? _v.profile->name : "free brew";
    if (_v.timerMode || _v.scale)
    {
        right.clear(); // the brews are coffee's
    }
    else if (_v.brews > 0)
    {
        right += "  \xC2\xB7  " + std::to_string(_v.brews) + (_v.brews == 1 ? " brew" : " brews");
    }
    if (_v.streak > 0 && !_v.timerMode && !_v.scale)
    {
        right += "  \xC2\xB7  " + std::to_string(_v.streak) + " in a row";
    }
    Row left = titleLeft(_v, textkit::displayWidth(right + " "));
    // The proofing box and the weather take only room nothing else wants: a
    // timer, the weight and the link come first, and the box before the
    // weather. Kept if the left comes out the same with it as without.
    const auto addIfRoom = [&](const std::string &_text)
    {
        const std::string with = right + (right.empty() ? "" : "  \xC2\xB7  ") + _text;
        const int withW = textkit::displayWidth(with + " ");
        if (_text.empty() || titleLeft(_v, withW).segs != left.segs || left.w + withW > _v.cols)
        {
            return false;
        }
        right = with;
        return true;
    };
    const bool box = addIfRoom(_v.proofing);
    const std::size_t boxEnd = right.size();
    addIfRoom(_v.weather);
    right += " ";
    const int rightW = textkit::displayWidth(right);
    if (_v.season == Season::Christmas)
    {
        addGarland(left, _v, _v.cols - rightW);
    }
    left.pad(_v.cols - rightW);
    if (box && _v.proofingWrong)
    {
        const std::size_t boxAt = boxEnd - _v.proofing.size();
        left.add(right.substr(0, boxAt), TITLE);
        left.add(_v.proofing, YELLOW);
        left.add(right.substr(boxEnd), TITLE);
    }
    else
    {
        left.add(right, TITLE);
    }
    return left.finish(_v.cols);
}

// Whether a round of the catching game has the screen: at Christmas, with
// nothing open over it.
bool playing(const View &_v)
{
    return _v.catchGame.on && _v.season == Season::Christmas && _v.overlay == Overlay::None;
}

std::string messageRow(const View &_v)
{
    Row r(_v.mode);
    // The quiet screen answers what was typed, and says nothing by itself.
    if (!_v.message.empty() && (_v.verbose || _v.messageAnswersCommand))
    {
        r.add(" " + _v.message, _v.messageIsError ? RED : TEXT);
    }
    else if ((_v.choosingSize || _v.choosingActivity) && !_v.timerList && !_v.showDone &&
             _v.season == Season::Christmas && _v.overlay == Overlay::None && !playing(_v))
    {
        // While the kettle boils: the catching game.
        r.add(" ");
        r.add("Left Right", KEY);
        r.add(" catch the presents Santa throws", DIM);
    }
    return r.finish(_v.cols);
}

std::string commandRow(const View &_v)
{
    Row r(_v.mode);
    r.add(" \xE2\x80\xBA ", KEY); // ›
    r.add(_v.command, TEXT);
    r.add("\xE2\x96\x88", KEY); // █, the cursor
    return r.finish(_v.cols);
}

// The quiet footer: the one key for what comes next, and where the rest is.
std::string quietFooterRow(const View &_v)
{
    if (_v.commandActive)
    {
        return commandRow(_v);
    }
    Row r(_v.mode);
    r.add(" ");
    if (!_v.cue.key.empty())
    {
        r.add(_v.cue.key, KEY);
        r.add(" " + _v.cue.what, TEXT);
    }
    r.pad(_v.cols - 7);
    r.add("h", KEY);
    r.add(" help ", DIM);
    return r.finish(_v.cols);
}

std::string footerRow(const View &_v)
{
    if (playing(_v) && !_v.commandActive)
    {
        Row r(_v.mode);
        r.add(" ");
        r.add("Left Right", KEY);
        r.add(" catch the presents   ", TEXT);
        r.add("Esc", KEY);
        r.add(" stop", TEXT);
        r.pad(_v.cols - 7);
        r.add("h", KEY);
        r.add(" help ", DIM);
        return r.finish(_v.cols);
    }
    if (_v.overlay == Overlay::Devices && !_v.commandActive)
    {
        Row r(_v.mode);
        r.add(" ");
        if (!_v.devices.empty() && _v.deviceProblem.empty())
        {
            r.add("Up Down", KEY);
            r.add(" choose   ", TEXT);
            r.add("Space", KEY);
            r.add(" pick   ", TEXT);
        }
        r.add("Esc", KEY);
        r.add(_v.deviceConnected.empty() ? " back" : " keeps " + _v.deviceConnected, TEXT);
        r.pad(_v.cols - 7);
        r.add("h", KEY);
        r.add(" help ", DIM);
        return r.finish(_v.cols);
    }
    if (_v.overlay == Overlay::Calibrate && !_v.commandActive)
    {
        const View::Calibrate &c = _v.calibrate;
        Row r(_v.mode);
        r.add(" ");
        auto key = [&](const char *_k, const std::string &_what)
        {
            r.add(_k, KEY);
            r.add(" " + _what + "   ", TEXT);
        };
        if (!c.blocked && c.step == 0)
        {
            key("Space", "zero it");
        }
        else if (!c.blocked && c.step == 1)
        {
            key("0-9", "its weight");
            key("Space", "calibrate");
        }
        else if (!c.blocked)
        {
            key("Space", "done");
        }
        if (!c.blocked && _v.calibrationFrom == "local")
        {
            key("r", "the scale's own");
        }
        if (c.blocked || c.step != 2)
        {
            key("Esc", "back");
        }
        return r.finish(_v.cols);
    }
    if (_v.overlay == Overlay::Profiles && !_v.commandActive)
    {
        Row r(_v.mode);
        r.add(" ");
        r.add("Up Down", KEY);
        r.add(" choose   ", TEXT);
        r.add("Space", KEY);
        r.add(" pick   ", TEXT);
        r.add("Esc", KEY);
        r.add(" back", TEXT);
        r.pad(_v.cols - 7);
        r.add("h", KEY);
        r.add(" help ", DIM);
        return r.finish(_v.cols);
    }
    if (_v.showDone && !_v.commandActive)
    {
        Row r(_v.mode);
        r.add(" ");
        r.add("any key", KEY);
        r.add(" put it away", TEXT);
        return r.finish(_v.cols);
    }
    if (_v.scale && _v.overlay == Overlay::None && !_v.commandActive)
    {
        // A tap zeroes it too: the one button a kitchen scale has.
        Row r(_v.mode);
        r.add(" ");
        r.add("Space", KEY);
        r.add(" tare   ", TEXT);
        r.add("Esc", KEY);
        r.add(" back", TEXT);
        r.pad(_v.cols - 7);
        r.add("h", KEY);
        r.add(" help ", DIM);
        return r.finish(_v.cols);
    }
    if ((_v.choosingActivity || _v.timerList || _v.bakingList || _v.sourdough || _v.pizza ||
         _v.musicList) &&
        _v.overlay == Overlay::None && !_v.commandActive)
    {
        Row r(_v.mode);
        r.add(" ");
        r.add("Up Down", KEY);
        r.add(" choose   ", TEXT);
        if (_v.timerList)
        {
            const kitchen::TimerSlot at =
                kitchen::timerSlot(static_cast<std::size_t>(std::max(0, _v.timerIndex)),
                                   _v.timers.size(), _v.recents.size(), _v.stopwatch.has_value());
            using Slot = kitchen::TimerSlot;
            if (at.kind == Slot::New)
            {
                r.add("Left Right", KEY);
                r.add(" time   ", TEXT);
            }
            // A running timer has no pause: stopping one removes it.
            const bool running = at.kind == Slot::Running || at.kind == Slot::Watch;
            r.add(running ? "Space Backspace" : "Space", KEY);
            r.add(at.kind == Slot::Watch                                ? " stop   "
                  : at.kind == Slot::Running                            ? " remove   "
                  : at.kind == Slot::New || at.kind == Slot::StartWatch ? " name and start   "
                                                                        : " start   ",
                  TEXT);
            if (at.kind == Slot::Recent)
            {
                r.add("Backspace", KEY);
                r.add(" remove   ", TEXT);
            }
            // m: the new timer will be a muted one, or this one is from now.
            if (at.kind == Slot::New || at.kind == Slot::Running || at.kind == Slot::Recent)
            {
                const bool muted = at.kind == Slot::New       ? _v.newMuted
                                   : at.kind == Slot::Running ? _v.timers[at.i].muted
                                                              : _v.recents[at.i].muted;
                r.add("m", KEY);
                r.add(muted ? " unmute   " : " mute   ", TEXT);
            }
        }
        else if (_v.sourdough)
        {
            using kitchen::BakeStep;
            const std::optional<std::size_t> running = kitchen::bakeTimer(_v.timers);
            if (_v.doughIndex < 2)
            {
                r.add("Left Right", KEY);
                r.add(" change   ", TEXT);
                r.add("Space", KEY);
                r.add(" type it   ", TEXT);
            }
            else if (static_cast<BakeStep>(_v.doughIndex - 2) == BakeStep::ColdRetard)
            {
                r.add("Space", KEY);
                r.add(" into the fridge   ", TEXT);
            }
            else if (running && kitchen::bakeStepOf(_v.timers[*running].step) ==
                                    static_cast<BakeStep>(_v.doughIndex - 2))
            {
                r.add("Space Backspace", KEY);
                r.add(" start again or remove   ", TEXT);
            }
            else
            {
                r.add("Space", KEY);
                r.add(" start   ", TEXT);
            }
        }
        else if (_v.musicList)
        {
            if (!_v.favorites.empty())
            {
                const bool stop = _v.musicIndex >= static_cast<int>(_v.favorites.size());
                r.add("Space", KEY);
                r.add(stop ? " stop   " : " play   ", TEXT);
            }
            else if (!_v.musicLooking)
            {
                r.add("Space", KEY);
                r.add(" ask again   ", TEXT); // one saved since, or the speakers back
            }
            r.add("Left Right", KEY);
            r.add(" volume   ", TEXT);
        }
        else if (_v.bakingList && _v.phoneLevel == 2)
        {
            // A tap goes round the doughs: the touch screen has no arrows.
            r.add("Space", KEY);
            r.add(" the next one   ", TEXT);
        }
        else if (_v.bakingList && _v.phoneLevel == 1 && _v.phoneDoughs.all.empty())
        {
            // Nothing to open.
        }
        else if (_v.pizza)
        {
            // Enter, Space and a tap do nothing here: a floury hand on the
            // touch screen doesn't change the recipe.
            r.add("Left Right", KEY);
            r.add(" change   ", TEXT);
        }
        else
        {
            r.add("Space", KEY);
            r.add(" open   ", TEXT);
        }
        r.add("Esc", KEY);
        r.add(_v.firstScreen ? " sleep" : " back", TEXT);
        r.pad(_v.cols - 7);
        r.add("h", KEY);
        r.add(" help ", DIM);
        return r.finish(_v.cols);
    }
    const bool picking = _v.choosingMode || _v.choosingSize;
    if ((picking || !_v.card.empty()) && _v.overlay == Overlay::None && !_v.commandActive)
    {
        Row r(_v.mode);
        r.add(" ");
        if (picking)
        {
            r.add("Up Down", KEY);
            r.add(" choose   ", TEXT);
        }
        r.add("Space", KEY);
        r.add(_v.choosingSize && !_v.wife ? " brew" : " next", TEXT);
        r.add("   ");
        const std::string esc = _v.firstScreen ? " sleep" : " back";
        constexpr int T_TARE = 9; // "t tare   "
        constexpr int HELP = 7;   // "h help "
        if (_v.choosingSize && r.w + T_TARE + 3 + textkit::displayWidth(esc) + HELP < _v.cols)
        {
            r.add("t", KEY); // the weight is in the top bar
            r.add(" tare   ", TEXT);
        }
        r.add("Esc", KEY);
        r.add(esc, TEXT);
        r.pad(_v.cols - 7);
        r.add("h", KEY);
        r.add(" help ", DIM);
        return r.finish(_v.cols);
    }
    if (!_v.verbose)
    {
        return quietFooterRow(_v);
    }
    Row r(_v.mode);
    if (!_v.commandActive && !_v.hint.empty())
    {
        // The key for what comes next (a tap does the same). Plain
        // ASCII: the Pi's console font has room for little else.
        r.add(" > ", KEY);
        r.add(_v.hint, TEXT);
        return r.finish(_v.cols);
    }
    if (_v.commandActive)
    {
        return commandRow(_v);
    }
    const std::pair<const char *, const char *> HINTS[] = {
        {"Space", "next"}, {"t", "tare"}, {"p", "profiles"}, {"c", "config"},
        {"/", "command"},  {"h", "help"}, {"v", "quiet"},
    };
    r.add(" ");
    for (const auto &[k, what] : HINTS)
    {
        r.add(k, KEY);
        r.add(std::string(" ") + what + "   ", DIM);
    }
    return r.finish(_v.cols);
}

// The countdown of a dough's running step, as the timers have it: its name
// in _words ("FOLD 2") and what is left in _left ("12:40"). False when its
// timer isn't here, or has ended.
bool doughCountdown(const View &_v, const kitchen::Dough &_d, std::string &_words,
                    std::string &_left)
{
    if (_d.step.empty())
    {
        return false;
    }
    for (const kitchen::Timer &t : _v.timers)
    {
        if (t.step == _d.step && t.endsAt > _v.wallNow)
        {
            const std::string bread = "BREAD ";
            _words = _d.step.compare(0, bread.size(), bread) == 0 ? _d.step.substr(bread.size())
                                                                   : _d.step;
            _left = kitchen::formatLeft(t.endsAt - _v.wallNow);
            return true;
        }
    }
    return false;
}

// DOUGHS: the iPhone app's doughs, by where they are: NOW's first, then the
// ones WAITING, then the BAKES. Until the script answers it says it is
// asking; with none, how one gets here.
std::vector<std::string> doughsBody(const View &_v, int _cols, int _rows)
{
    const std::string headline = "DOUGHS";
    const std::string dot = " \xC2\xB7 ";
    if (!_v.phoneDoughs.all.empty())
    {
        std::vector<RollItem> items;
        for (const kitchen::Dough &d : _v.phoneDoughs.all)
        {
            const std::string name = hugeText(d.name);
            std::string label = kitchen::stageName(d.stage);
            std::string words;
            std::string left;
            if (doughCountdown(_v, d, words, left))
            {
                label += dot + words + " in " + left;
            }
            if (!d.label.empty())
            {
                label += dot + d.label;
            }
            items.push_back({name.empty() ? "BREAD" : name, label});
        }
        const int cursor = std::clamp(_v.phoneIndex, 0, static_cast<int>(items.size()) - 1);
        return rollingList(_v, _cols, _rows, items, cursor, _v.phoneScroll, headline, false, 2,
                           true, kitchen::doughsLine(_v.phoneDoughs));
    }
    std::vector<std::string> out;
    out.push_back(centredRow(_v, _cols, headline, TITLE));
    out.push_back(textkit::emptyRow(_cols, _v.mode));
    if (!_v.phoneKnown)
    {
        out.push_back(centredRow(_v, _cols, "asking for the doughs...", TEXT));
    }
    else
    {
        out.push_back(centredRow(_v, _cols, "No doughs yet.", TEXT));
        out.push_back(textkit::emptyRow(_cols, _v.mode));
        out.push_back(centredRow(_v, _cols,
                                 "Start a bread in the iPhone app, and it shows up here.", DIM));
    }
    centre(out, _v, _cols, _rows);
    return out;
}

// One dough: what it is, the proofing box's temperature through it in half
// blocks, the range the dough wants between two dotted lines, its steps and
// the hours under that, then the countdown of a running step and what else
// is known of it. Only the full and half blocks: the Pi's font has no more.
std::vector<std::string> doughBody(const View &_v, int _cols, int _rows)
{
    const int count = static_cast<int>(_v.phoneDoughs.all.size());
    if (count == 0)
    {
        return doughsBody(_v, _cols, _rows);
    }
    const kitchen::Dough &d =
        _v.phoneDoughs.all[static_cast<std::size_t>(std::clamp(_v.phoneIndex, 0, count - 1))];
    std::vector<std::string> out;
    out.push_back(centredRow(_v, _cols, d.title, TITLE));
    out.push_back(centredRow(_v, _cols, d.sub, TEXT));
    out.push_back(textkit::emptyRow(_cols, _v.mode));

    std::string words;
    std::string left;
    const bool counting = doughCountdown(_v, d, words, left);
    const bool bar = d.bulkPct >= 0;
    // The graph is as wide as the script made it; its marks and hours are
    // laid out for that width.
    constexpr int COLS = 64;
    const bool drawn = !d.temps.empty();
    const int n = drawn ? static_cast<int>(d.temps.size()) : COLS;
    const int gl = std::max(5, (_cols - n) / 2); // the graph's first column
    // Under the graph: its line, the steps, the hours and a gap. What is
    // left after the countdown and the facts is the graph's, 3 to 10 rows;
    // the last facts go first when there's no room.
    constexpr int HEAD = 3;
    constexpr int UNDER = 4;
    const int countdownRows = counting ? 1 + hugeRows(1) : 0;
    int facts = std::min(5, static_cast<int>(d.facts.size()));
    const auto graphRoom = [&]
    { return _rows - HEAD - UNDER - countdownRows - (bar ? 1 : 0) - facts; };
    while (facts > 0 && graphRoom() < 4)
    {
        --facts;
    }
    const int graphRows = std::clamp(graphRoom(), 3, 10);
    const int halves = graphRows * 2;
    const kitchen::DoughSpan span = kitchen::doughSpan(d);
    const int lowHalf = kitchen::doughHalf(d.low, span, halves);
    const int highHalf = kitchen::doughHalf(d.high, span, halves);
    const auto degrees = [](double _c)
    {
        char text[16];
        std::snprintf(text, sizeof text, "%.0f\xC2\xB0", _c);
        return std::string(text);
    };
    for (int y = 0; y < graphRows; ++y)
    {
        Row r(_v.mode);
        if (!drawn)
        {
            if (y == graphRows / 2)
            {
                const std::string none = "the box has no temperatures for this one";
                r.pad(std::max(0, (_cols - textkit::displayWidth(none)) / 2));
                r.add(none, DIM);
            }
            out.push_back(r.finish(_cols));
            continue;
        }
        // The range's two ends, named beside their lines.
        const std::string name = highHalf / 2 == y  ? degrees(d.high)
                                 : lowHalf / 2 == y ? degrees(d.low)
                                                    : std::string();
        r.pad(std::max(0, gl - 1 - textkit::displayWidth(name)));
        r.add(name, DIM);
        r.pad(gl);
        for (int x = 0; x < n; ++x)
        {
            // A cell is two half rows of one colour. Where the curve and
            // a line of the range meet in one, it is the curve's.
            int upper = 0;
            int lower = 0;
            if (x % 2 == 0)
            {
                for (int half : {highHalf, lowHalf})
                {
                    if (half / 2 == y)
                    {
                        (half % 2 == 0 ? upper : lower) = PINE;
                    }
                }
            }
            const std::optional<kitchen::Dough::Reading> &t =
                d.temps[static_cast<std::size_t>(x)];
            if (t)
            {
                // A column is drawn from its warmest minute down to its
                // coldest, so the minutes the lid was off still show. And
                // the curve is one line: a column reaches up or down to
                // where the column before it left off, so a jump between
                // two of them isn't two loose dots.
                int top = kitchen::doughHalf(t->warmest, span, halves);
                int bottom = kitchen::doughHalf(t->coldest, span, halves);
                if (x > 0 && d.temps[static_cast<std::size_t>(x - 1)])
                {
                    const kitchen::Dough::Reading &b = *d.temps[static_cast<std::size_t>(x - 1)];
                    const int beforeTop = kitchen::doughHalf(b.warmest, span, halves);
                    const int beforeBottom = kitchen::doughHalf(b.coldest, span, halves);
                    if (beforeTop > bottom + 1)
                    {
                        bottom = beforeTop - 1; // the one before lies wholly under it
                    }
                    else if (beforeBottom < top - 1)
                    {
                        top = beforeBottom + 1; // or wholly over it
                    }
                }
                // Green inside the range's two lines, yellow outside them.
                const auto colourOf = [&](int _half)
                { return _half >= highHalf && _half <= lowHalf ? GREEN : YELLOW; };
                const bool inksUpper = top <= 2 * y && 2 * y <= bottom;
                const bool inksLower = top <= 2 * y + 1 && 2 * y + 1 <= bottom;
                if (inksUpper || inksLower)
                {
                    upper = inksUpper ? colourOf(2 * y) : 0;
                    lower = inksLower ? colourOf(2 * y + 1) : 0;
                }
            }
            if (upper != 0 && lower != 0 && upper != lower)
            {
                // The curve crossing a line of the range in one cell: one
                // colour a cell, and out of the range is what to see.
                r.add("\xE2\x96\x88", YELLOW);
            }
            else if (upper != 0 && lower != 0)
            {
                r.add("\xE2\x96\x88", upper); // █: the curve going up or down through the cell
            }
            else if (upper != 0)
            {
                r.add("\xE2\x96\x80", upper); // ▀
            }
            else if (lower != 0)
            {
                r.add("\xE2\x96\x84", lower); // ▄
            }
            else
            {
                r.add(" ");
            }
        }
        out.push_back(r.finish(_cols));
    }
    {
        // The line of time, a + where something happened.
        std::string line(static_cast<std::size_t>(n), '-');
        for (const kitchen::Dough::Mark &m : d.marks)
        {
            if (m.col < n)
            {
                line[static_cast<std::size_t>(m.col)] = '+';
            }
        }
        Row r(_v.mode);
        r.pad(gl);
        r.add(line, TRACK);
        out.push_back(r.finish(_cols));
    }
    {
        Row r(_v.mode);
        for (const kitchen::Dough::Mark &m : d.marks)
        {
            if (gl + m.left < r.w)
            {
                continue; // no room beside the one before
            }
            r.pad(gl + m.left);
            r.add(m.text, m.kind == kitchen::Dough::Mark::Kind::Now      ? SHEEN
                          : m.kind == kitchen::Dough::Mark::Kind::Fridge ? KEY
                          : m.kind == kitchen::Dough::Mark::Kind::Next   ? DIM
                                                                         : TEXT);
        }
        out.push_back(r.finish(_cols));
    }
    {
        Row r(_v.mode);
        for (const kitchen::Dough::Hour &h : d.hours)
        {
            if (gl + h.left < r.w)
            {
                continue;
            }
            r.pad(gl + h.left);
            r.add(h.text, DIM);
        }
        out.push_back(r.finish(_cols));
    }
    out.push_back(textkit::emptyRow(_cols, _v.mode));

    if (counting)
    {
        out.push_back(centredRow(_v, _cols, words + " IN", DIM));
        for (const std::string &glyphs : hugeNumber(left, 1))
        {
            Row r(_v.mode);
            r.pad(std::max(0, (_cols - hugeWidth(left, 1)) / 2));
            r.add(glyphs, TEXT);
            out.push_back(r.finish(_cols));
        }
    }
    // The facts, their names in a column that ends where the graph begins.
    constexpr int NAME_W = 8;
    const int fl = std::max(0, gl - 4);
    const auto named = [&](const std::string &_name)
    {
        Row r(_v.mode);
        r.pad(fl + std::max(0, NAME_W - textkit::displayWidth(_name)));
        r.add(_name, DIM);
        r.pad(fl + NAME_W + 2);
        return r;
    };
    if (bar)
    {
        constexpr int BAR_W = 20;
        const int done = std::clamp((d.bulkPct * BAR_W + 50) / 100, 0, BAR_W);
        Row r = named("bulk");
        r.add(repeated("\xE2\x96\x88", done), GREEN);
        r.add(repeated("\xE2\x96\x88", BAR_W - done), TRACK);
        r.add("  " + d.bulkText, TEXT);
        out.push_back(r.finish(_cols));
    }
    for (int i = 0; i < facts; ++i)
    {
        const kitchen::Dough::Fact &f = d.facts[static_cast<std::size_t>(i)];
        Row r = named(f.name);
        r.add(f.text, TEXT);
        out.push_back(r.finish(_cols));
    }
    while (static_cast<int>(out.size()) < _rows)
    {
        out.push_back(textkit::emptyRow(_cols, _v.mode));
    }
    out.resize(static_cast<std::size_t>(std::max(0, _rows)));
    return out;
}

// Everything between the title and the message row: which screen is up.
std::vector<std::string> bodyFor(const View &_v, int cols, int bodyRows)
{
    std::vector<std::string> body;
    if (_v.showDone)
    {
        body = doneBody(_v, cols, bodyRows);
    }
    else if (_v.overlay == Overlay::None)
    {
        body = _v.choosingActivity ? activityBody(_v, cols, bodyRows)
               : _v.timerList      ? timerBody(_v, cols, bodyRows)
               : _v.bakingList     ? (_v.phoneLevel == 2   ? doughBody(_v, cols, bodyRows)
                                      : _v.phoneLevel == 1 ? doughsBody(_v, cols, bodyRows)
                                                           : bakingBody(_v, cols, bodyRows))
               : _v.musicList      ? musicBody(_v, cols, bodyRows)
               : _v.scale          ? scaleBody(_v, cols, bodyRows)
               : _v.sourdough      ? sourdoughBody(_v, cols, bodyRows)
               : _v.pizza          ? pizzaBody(_v, cols, bodyRows)
               : _v.choosingMode   ? modeBody(_v, cols, bodyRows)
               : _v.choosingSize   ? sizeBody(_v, cols, bodyRows)
               : !_v.card.empty()  ? cardBody(_v, cols, bodyRows)
               : _v.verbose        ? mainBody(_v, cols, bodyRows)
                                   : quietBody(_v, cols, bodyRows);
    }
    else if (_v.overlay == Overlay::Profiles)
    {
        body = profileBody(_v, cols, bodyRows);
    }
    else if (_v.overlay == Overlay::Devices)
    {
        body = deviceBody(_v, cols, bodyRows);
    }
    else if (_v.overlay == Overlay::Calibrate)
    {
        body = calibrateBody(_v, cols, bodyRows);
    }
    else
    {
        std::vector<Line> lines = _v.overlay == Overlay::Help        ? helpLines()
                                  : _v.overlay == Overlay::Telemetry ? telemetryLines(_v)
                                                                     : settingsLines(_v);
        lines.insert(lines.begin(), Line());
        for (int i = 0; i < bodyRows; ++i)
        {
            Row r(_v.mode);
            r.add(" ");
            if (i < static_cast<int>(lines.size()))
            {
                for (const auto &[text, colour] : lines[static_cast<std::size_t>(i)].segs)
                {
                    r.add(text, colour);
                }
            }
            body.push_back(r.finish(cols));
        }
    }
    return body;
}

} // namespace

std::vector<std::string> render(const View &_v)
{
    const int cols = std::max(0, _v.cols);
    const int rows = std::max(0, _v.rows);
    if (_v.asleep)
    {
        // Dark: whatever the backlight can or can't do, nothing is drawn.
        return std::vector<std::string>(static_cast<std::size_t>(rows),
                                        std::string(static_cast<std::size_t>(cols), ' '));
    }
    if (_v.saver)
    {
        return saverScreen(_v, cols, rows);
    }
    if (_v.batteryScreen)
    {
        std::vector<std::string> out = batteryScreen(_v, cols, rows);
        if (_v.season == Season::Christmas && rows > 1)
        {
            const std::vector<std::string> still(out.begin(), out.end() - 1);
            addChristmasScene(out, 0, still, _v);
        }
        return out;
    }
    std::vector<std::string> out;
    if (rows == 0)
    {
        return out;
    }

    // Title, body, message, footer: the rule under the title went, the
    // weight needs the row. A round of the catching game has the body to
    // itself, so nothing hides the presents as they fall.
    const int bodyRows = std::max(0, rows - 3);
    const bool game = playing(_v);
    const std::vector<std::string> body =
        game ? std::vector<std::string>(static_cast<std::size_t>(bodyRows),
                                        textkit::emptyRow(cols, _v.mode))
             : bodyFor(_v, cols, bodyRows);

    // Title and footer win when the terminal is too short for everything.
    out.push_back(titleRow(_v));
    if (rows >= 4)
    {
        out.insert(out.end(), body.begin(), body.end());
        out.push_back(messageRow(_v));
    }
    if (rows >= 2)
    {
        out.push_back(footerRow(_v));
    }
    while (static_cast<int>(out.size()) < rows)
    {
        out.insert(out.end() - 1, textkit::emptyRow(cols, _v.mode));
    }
    if (rows >= 4 && _v.season == Season::Christmas)
    {
        View still = _v;
        still.animate = false;
        // The snow an arrow shook off the sizes lay on the list as it stood.
        std::vector<Lying> shaken;
        if (onAList(_v) && _v.shakenIndex >= 0 && _v.shakenAgoS < SHAKEN_S)
        {
            View stood = still;
            standAt(stood, _v.shakenIndex);
            shaken = lyingOn(bodyFor(stood, cols, bodyRows), _v.shakenStoodS);
        }
        // A recipe's list as it stood before each change of its numbers.
        std::vector<std::pair<std::vector<std::string>, double>> were;
        if (onAList(_v) && (_v.sourdough || _v.pizza))
        {
            for (const View::NumbersWere &w : _v.numbersWere)
            {
                View stood = still;
                stood.bake = w.bake;
                stood.pizzaDough = w.pizza;
                were.emplace_back(bodyFor(stood, cols, bodyRows), w.agoS);
            }
        }
        addChristmasScene(out, 1, game ? body : bodyFor(still, cols, bodyRows), _v, shaken, were);
    }
    // Fireworks over everything, for all the water in on time.
    for (const Spark &sp : fireworks(cols, rows, _v.fireworksT, 1379, _v.fireworksSmall))
    {
        std::string &row = out[static_cast<std::size_t>(sp.row)];
        row = textkit::overlayInto(
            row, sp.col,
            textkit::paint(std::string(1, sp.glyph), static_cast<uint8_t>(sp.colour), _v.mode),
            _v.mode);
    }
    return out;
}

} // namespace gina
