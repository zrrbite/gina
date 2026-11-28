#include "screen.hpp"

#include "art.hpp"
#include "textkit/figures.hpp"
#include "textkit/panel.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>

namespace gina
{

namespace
{

using textkit::Row;

// ANSI-256 slots. The console owns its palette; textkit only paints.
constexpr int DIM = 244;
constexpr int TEXT = 252;
constexpr int TITLE = 180; // a warm tan, for Gina and her name
constexpr int KEY = 110;
constexpr int YELLOW = 220;
constexpr int GREEN = 46;
constexpr int RED = 196;

// Below this width Gina gives her room to the numbers.
constexpr int ART_MIN_COLS = 96;

// One line of the right-hand column, as painted segments.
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

// The brew clock in big digits. bigDigits has no colon, so one is spliced in:
// a dot at the bottom of the first row and the top of the third.
std::vector<std::string> bigClock(double _seconds)
{
    const std::string label = clockLabel(_seconds);
    const auto colon = label.find(':');
    const auto mins = textkit::bigDigits(label.substr(0, colon));
    const auto secs = textkit::bigDigits(label.substr(colon + 1));
    static const char *const DOTS[3] = {"\xE2\x96\x84 ", "  ", "\xE2\x96\x80 "}; // ▄ ▀
    std::vector<std::string> out(3);
    for (std::size_t i = 0; i < 3; ++i)
    {
        out[i] = mins[i] + DOTS[i] + secs[i];
    }
    return out;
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

std::string stepPrompt(const View &_v, const Step &_s)
{
    std::string p = describe(_s);
    if (endsOnTap(_s))
    {
        p += "  -- Enter when done";
    }
    else if (_s.action == Action::Wait && _v.phase == Phase::Brewing)
    {
        p += "  (" + clockLabel(_s.untilS - _v.elapsed) + " to go)";
    }
    return p;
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
            return gramsText(_v.net) + " g: add more, to " + range + ". Enter locks it as it is.";
        }
        if (_v.net > _v.doseMaxG)
        {
            // Short enough for the column beside Gina; the tare advice first.
            return gramsText(_v.net) + " g, over " + range +
                   ": t tares if not coffee; Enter locks it.";
        }
        return "Holding steady...";
    case Phase::Ready:
        if (_v.waitingForTap && step != nullptr)
        {
            return stepPrompt(_v, *step);
        }
        return _v.autoStart ? "Pour: the clock starts with the first water"
                            : "Enter starts the clock";
    case Phase::Brewing:
        if (step != nullptr)
        {
            return stepPrompt(_v, *step);
        }
        return _v.profile == nullptr ? "Pour to " + wholeGrams(_v.target) + " g" : "Profile done";
    case Phase::Done:
        if (_v.abandoned)
        {
            return "Nobody finished that brew, so it ended after 10 quiet minutes.";
        }
        return "Done in " + clockLabel(_v.elapsed) + ". t tares for the next brew.";
    }
    return std::string();
}

// The headline: water (or coffee, while dosing) and the clock, the band, the
// target and dose line, and what to do now.
std::vector<Line> mainLines(const View &_v, int _width)
{
    std::vector<Line> out;
    const bool dosing = !brewStarted(_v);
    const double shown = dosing ? _v.net : _v.water;
    const std::string value = _v.hasReading ? gramsText(shown) : "---";
    const auto big = textkit::bigDigits(value);
    const auto clock = bigClock(_v.elapsed);
    const int bigW = std::max(textkit::displayWidth(big[0]), 20);

    const Zone zone = zoneFor(_v.water, _v.target, _v.toleranceG);
    const int zc = dosing ? DIM : zoneColour(zone);
    const bool clockRunning = _v.phase == Phase::Brewing;

    out.push_back(Line()
                      .add(textkit::padDisplay(dosing ? "COFFEE  g" : "WATER  g", bigW + 4), DIM)
                      .add("TIME", DIM));
    for (std::size_t i = 0; i < 3; ++i)
    {
        out.push_back(Line()
                          .add(textkit::padDisplay(big[i], bigW + 4), dosing ? TEXT : zc)
                          .add(clock[i], clockRunning ? TEXT : DIM));
    }
    out.emplace_back();

    // The band: the colour that can be read out of the corner of an eye.
    const int bandW = std::max(4, std::min(24, _width / 3));
    std::string band;
    std::string label;
    if (dosing)
    {
        for (int i = 0; i < bandW; ++i)
        {
            band += "\xE2\x96\x91"; // ░
        }
        label = "weighing the coffee";
    }
    else
    {
        for (int i = 0; i < bandW; ++i)
        {
            band += "\xE2\x96\x88"; // █
        }
        switch (zone)
        {
        case Zone::Under:
            label = "UNDER  " + wholeGrams(_v.target - _v.water) + " g to go";
            break;
        case Zone::On:
            label = "ON TARGET";
            break;
        case Zone::Over:
            label = "OVER by " + wholeGrams(_v.water - _v.target) + " g";
            break;
        }
    }
    out.push_back(Line().add(band, zc).add("  ").add(label, zc));

    Line facts;
    facts.add("target " + wholeGrams(_v.target) + " g +-" + printf1("%g", _v.toleranceG) + " g",
              DIM);
    if (_v.dose)
    {
        facts.add("     ");
        if (_v.doseInRange)
        {
            facts.add("coffee " + gramsText(*_v.dose) + " g ok", GREEN);
        }
        else
        {
            facts.add("coffee " + gramsText(*_v.dose) + " g, outside " +
                          printf1("%g", _v.doseMinG) + "-" + printf1("%g", _v.doseMaxG) + " g",
                      RED);
        }
    }
    out.push_back(facts);
    out.push_back(Line().add(prompt(_v), TEXT));
    return out;
}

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

std::vector<Line> helpLines()
{
    std::vector<Line> out;
    out.push_back(Line().add("HELP", TITLE));
    out.emplace_back();
    auto key = [&](const char *_k, const char *_what)
    { out.push_back(Line().add(textkit::padDisplay(_k, 12), KEY).add(_what, TEXT)); };
    key("Enter", "the next thing: lock the dose, confirm a step, start the clock");
    key("t", "tare (not while the clock runs)");
    key("p", "profiles");
    key("s", "settings");
    key("?", "this help");
    key("q", "quit");
    key("Esc", "close this, or cancel a command");
    out.emplace_back();
    out.push_back(Line().add("Commands: type / and then", DIM));
    key("/tare", "zero the scale and start over");
    key("/start", "start the clock by hand");
    key("/stop", "stop the clock");
    key("/profile", "[number | name] pick a profile, or list them");
    key("/settings", "show the settings");
    key("/set", "<key> <value> change one, e.g. /set auto-start off");
    key("/quit", "leave");
    return out;
}

std::vector<Line> settingsLines(const View &_v)
{
    static const char *const ABOUT[] = {
        "start the clock on the first water",
        "grams of water that count as the first",
        "smallest accepted coffee dose",
        "largest accepted coffee dose",
        "a free brew's target",
        "green within this either side of a target",
        "counts per kg: device, or a number",
        "the profile to start with",
        "screen off after this many unused minutes; 0 never",
        "auto, none, or a /sys/class/backlight path",
    };
    std::vector<Line> out;
    out.push_back(Line().add("SETTINGS", TITLE));
    out.emplace_back();
    const auto &keys = settingKeys();
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        out.push_back(Line()
                          .add(textkit::padDisplay(keys[i], 17), KEY)
                          .add(textkit::padDisplay(settingValue(_v.settings, keys[i]), 26), TEXT)
                          .add(i < std::size(ABOUT) ? ABOUT[i] : "", DIM));
    }
    out.emplace_back();
    out.push_back(Line().add("/set <key> <value> changes one. Saved to " + _v.settingsPath, DIM));
    return out;
}

std::vector<Line> profileLines(const View &_v)
{
    std::vector<Line> out;
    out.push_back(Line().add("PROFILES", TITLE));
    out.emplace_back();
    const auto mark = [&](const Profile *_p) { return _p == _v.profile ? "> " : "  "; };
    out.push_back(
        Line()
            .add(mark(nullptr), YELLOW)
            .add("0  ", KEY)
            .add("Free brew: pour to " + wholeGrams(_v.settings.waterG) + " g, no steps", TEXT));
    const auto &all = builtinProfiles();
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        const Profile &p = all[i];
        out.push_back(
            Line()
                .add(mark(&p), YELLOW)
                .add(std::to_string(i + 1) + "  ", KEY)
                .add(textkit::padDisplay(p.name, 26), TEXT)
                .add(p.method + ", " + p.grind + ", " + std::to_string(p.tempC) + " C", DIM));
    }
    out.emplace_back();
    out.push_back(Line().add("A number picks one. Esc closes.", DIM));
    return out;
}

std::string titleRow(const View &_v)
{
    Row left(_v.mode);
    left.add(" GINA ", TITLE);
    left.add("  ");
    left.add(_v.link.empty() ? "not connected" : _v.link, TEXT);
    if (_v.battery >= 0)
    {
        left.add("  \xC2\xB7  battery " + std::to_string(_v.battery) + " %", DIM); // ·
    }
    if (_v.countsPerKg > 0)
    {
        left.add("  \xC2\xB7  " + std::to_string(_v.countsPerKg) + " counts/kg (" +
                     _v.calibrationFrom + ")",
                 DIM);
    }
    const std::string right = (_v.profile != nullptr ? _v.profile->name : "free brew") + " ";
    const int rightW = textkit::displayWidth(right);
    left.pad(_v.cols - rightW);
    left.add(right, TITLE);
    return left.finish(_v.cols);
}

std::string ruleRow(const View &_v)
{
    std::string rule;
    for (int i = 0; i < _v.cols; ++i)
    {
        rule += "\xE2\x94\x80"; // ─
    }
    Row r(_v.mode);
    r.add(rule, DIM);
    return r.finish(_v.cols);
}

std::string messageRow(const View &_v)
{
    Row r(_v.mode);
    if (!_v.message.empty())
    {
        r.add(" " + _v.message, _v.messageIsError ? RED : TEXT);
    }
    return r.finish(_v.cols);
}

std::string footerRow(const View &_v)
{
    Row r(_v.mode);
    if (!_v.commandActive && !_v.tapHint.empty())
    {
        // With touch on, the footer says what a tap does. Plain ASCII: the
        // Pi's console font has room for little else.
        r.add(" > ", KEY);
        r.add(_v.tapHint, TEXT);
        return r.finish(_v.cols);
    }
    if (_v.commandActive)
    {
        r.add(" \xE2\x80\xBA ", KEY); // ›
        r.add(_v.command, TEXT);
        r.add("\xE2\x96\x88", KEY); // █, the cursor
        return r.finish(_v.cols);
    }
    const std::pair<const char *, const char *> HINTS[] = {
        {"Enter", "next"}, {"t", "tare"}, {"p", "profiles"}, {"s", "settings"},
        {"/", "command"},  {"?", "help"}, {"q", "quit"},
    };
    r.add(" ");
    for (const auto &[k, what] : HINTS)
    {
        r.add(k, KEY);
        r.add(std::string(" ") + what + "   ", DIM);
    }
    return r.finish(_v.cols);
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
    std::vector<std::string> out;
    if (rows == 0)
    {
        return out;
    }

    const bool showArt = cols >= ART_MIN_COLS;
    const auto &art = mascotArt();
    const int artW = showArt ? static_cast<int>(art.front().size()) + 3 : 1;
    const int rightW = std::max(0, cols - artW);
    const int bodyRows = std::max(0, rows - 4);

    std::vector<Line> right;
    switch (_v.overlay)
    {
    case Overlay::None:
    {
        right = mainLines(_v, rightW);
        right.emplace_back();
        const int left = bodyRows - static_cast<int>(right.size());
        for (Line &l : stepLines(_v, left))
        {
            right.push_back(std::move(l));
        }
        break;
    }
    case Overlay::Help:
        right = helpLines();
        break;
    case Overlay::Settings:
        right = settingsLines(_v);
        break;
    case Overlay::Profiles:
        right = profileLines(_v);
        break;
    }

    std::vector<std::string> body;
    for (int i = 0; i < bodyRows; ++i)
    {
        Row r(_v.mode);
        if (showArt)
        {
            r.add(" ");
            if (i < static_cast<int>(art.size()))
            {
                r.add(art[static_cast<std::size_t>(i)], TITLE);
            }
            r.pad(artW);
        }
        else
        {
            r.add(" ");
        }
        if (i < static_cast<int>(right.size()))
        {
            for (const auto &[text, colour] : right[static_cast<std::size_t>(i)].segs)
            {
                r.add(text, colour);
            }
        }
        body.push_back(r.finish(cols));
    }

    // Title and footer win when the terminal is too short for everything.
    out.push_back(titleRow(_v));
    if (rows >= 4)
    {
        out.push_back(ruleRow(_v));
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
    return out;
}

} // namespace gina
