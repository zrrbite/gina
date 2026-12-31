/*
 * gina-console: a full-screen brew display for the Goat Story Gina.
 *
 *   gina-console                      the first Gina in range, over Bluetooth
 *   gina-console --demo [--speed N]   a built-in pour-over, no Gina needed
 *   gina-console --replay <csv>       a capture from tools/log_session.py
 *
 * The loop, 20 times a second: drain the source's events into the session,
 * let the profile catch up, handle keys, draw. The logic is all in
 * console/core; this file only wires it to a terminal.
 */

#include "backlight.hpp"
#include "gina/battery.hpp"
#include "gina/calibration.hpp"
#include "gina/command.hpp"
#include "gina/decode.hpp"
#include "gina/deglitch.hpp"
#include "gina/guide.hpp"
#include "gina/history.hpp"
#include "gina/hold.hpp"
#include "gina/idle.hpp"
#include "gina/live.hpp"
#include "gina/nearby.hpp"
#include "gina/pourgoal.hpp"
#include "gina/profile.hpp"
#include "gina/recipe.hpp"
#include "gina/scales.hpp"
#include "gina/session.hpp"
#include "gina/settings.hpp"
#include "gina/sleep.hpp"
#include "gina/tap.hpp"
#include "keyinput.hpp"
#include "kitchen/inbox.hpp"
#include "kitchen/music.hpp"
#include "kitchen/ntfy.hpp"
#include "kitchen/pizza.hpp"
#include "kitchen/doughs.hpp"
#include "kitchen/proofing.hpp"
#include "kitchen/sourdough.hpp"
#include "kitchen/timerlog.hpp"
#include "kitchen/timers.hpp"
#include "kitchen/voice.hpp"
#include "kitchen/weather.hpp"
#include "mouse.hpp"
#include "newyear.hpp"
#include "roll.hpp"
#include "savefile.hpp"
#include "saver.hpp"
#include "screen.hpp"
#include "source.hpp"
#include "termio/term.hpp"
#include "textkit/keys.hpp"
#include "touchscreen.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <optional>
#include <spawn.h>
#include <sstream>
#include <string>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <utility>
#include <vector>

extern char **environ; // for curl: the console's own environment

namespace
{

using namespace gina;

std::string defaultSettingsPath()
{
    if (const char *xdg = std::getenv("XDG_CONFIG_HOME"); xdg != nullptr && *xdg != '\0')
    {
        return std::string(xdg) + "/gina/settings";
    }
    const char *home = std::getenv("HOME");
    return std::string(home != nullptr ? home : ".") + "/.config/gina/settings";
}

bool readFile(const std::string &_path, std::string &_out)
{
    std::ifstream in(_path);
    if (!in)
    {
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    _out = ss.str();
    return true;
}

struct Options
{
    enum class Mode
    {
        Live,
        Demo,
        Replay
    } mode = Mode::Live;
    std::string replayPath;
    double speed = 1.0;
    std::string settingsPath = defaultSettingsPath();
    std::string logPath;   // raw events, before any filtering
    std::string address;   // a scale to start with, until one is picked on screen
    std::string livePath;  // the brew as it stands, for the phone's page
    std::string tracePath; // why the screen woke, slept, or stayed on
    bool touch = false;    // taps: mouse clicks, and on Linux the touchscreen
    std::string touchDevice = "auto";
    double exitAfter = -1;  // seconds; < 0 runs until quit
    int cols = 0, rows = 0; // forced size, for frames printed off a terminal
    std::vector<std::pair<double, std::string>> presses; // scripted keys, for testing
    std::string date; // a day (and time) to pretend it is, to see a season before it comes
    std::string ntfyServer = "https://ntfy.sh"; // where a timer's push goes; tests point it home
    // What chimes the Sonos speakers: the repo's own, found where it was built.
    std::string chimeCommand = GINA_TOOLS_DIR "/sonos_chime.py";
    // What plays the speakers' favorites, for MUSIC.
    std::string musicCommand = GINA_TOOLS_DIR "/sonos_music.py";
    // What asks for the top bar's weather.
    std::string weatherCommand = GINA_TOOLS_DIR "/weather.py";
    // What asks for the proofing box's temperature there.
    std::string proofingCommand = GINA_TOOLS_DIR "/proofing.py";
    // What tells of the iPhone app's doughs, for DOUGHS.
    std::string doughsCommand = GINA_TOOLS_DIR "/doughs.py";
};

void usage()
{
    std::printf("usage: gina-console [--demo | --replay <capture.csv>] [--speed N]\n"
                "                    [--settings <path>] [--exit-after S] [--size COLSxROWS]\n"
                "                    [--log <capture.csv>] [--press S=KEYS]...\n"
                "                    [--date YYYY-MM-DD[THH:MM]]\n"
                "                    [--touch [--touch-device <path>]]\n"
                "\n"
                "  (no source)      connect to the first Gina in range over Bluetooth\n"
                "  --demo           a built-in pour-over brew, no Gina needed\n"
                "  --replay <csv>   play back a capture from tools/log_session.py\n"
                "  --speed N        demo or replay at N times real time\n"
                "  --settings <p>   the settings file (default ~/.config/gina/settings)\n"
                "  --address <a>    a scale to start with, by Bluetooth address (Linux);\n"
                "                   one picked on screen (c, then d) replaces it\n"
                "  --touch          a tap anywhere does the next thing: mouse clicks, and on\n"
                "                   Linux the touchscreen, read from /dev/input\n"
                "  --touch-device p the touchscreen's evdev device (default: the first found)\n"
                "  --trace <file>   log every input, activity and screen change, for\n"
                "                   finding out why the screen did or didn't sleep\n"
                "  --log <csv>      record every raw event, before filtering, in the\n"
                "                   tools/log_session.py format, so --replay plays it back\n"
                "  --live-file <p>  where the brew is told to the phone's page (default, on\n"
                "                   Linux with a real scale: /dev/shm/gina-brew)\n"
                "  --exit-after S   quit after S seconds; off a terminal, print the last frame\n"
                "  --size CxR       the frame size off a terminal (default 100x30)\n"
                "  --press S=KEYS   type KEYS at S seconds on the source's clock: enter,\n"
                "                   space, esc, a /command, or literal keys\n"
                "  --ntfy-server u  where a timer's push goes (default https://ntfy.sh)\n"
                "  --chime-command p  what chimes the speakers (tools/sonos_chime.py)\n"
                "  --music-command p  what plays their favorites (tools/sonos_music.py)\n"
                "  --weather-command p  what asks for the weather (tools/weather.py)\n"
                "  --proofing-command p what asks the proofing box (tools/proofing.py)\n"
                "  --doughs-command p what tells of the phone's doughs (tools/doughs.py)\n"
                "  --date D         pretend it is day D (and time, 2026-12-31T23:58), the\n"
                "                   clock running on from there: the season and its\n"
                "                   fireworks, before they come\n");
}

bool parseArgs(int _argc, char **_argv, Options &_o)
{
    for (int i = 1; i < _argc; ++i)
    {
        const std::string a = _argv[i];
        auto next = [&](std::string &_v)
        {
            if (i + 1 >= _argc)
            {
                std::fprintf(stderr, "gina-console: %s needs a value\n", a.c_str());
                return false;
            }
            _v = _argv[++i];
            return true;
        };
        std::string v;
        if (a == "--demo")
        {
            _o.mode = Options::Mode::Demo;
        }
        else if (a == "--replay")
        {
            if (!next(_o.replayPath))
            {
                return false;
            }
            _o.mode = Options::Mode::Replay;
        }
        else if (a == "--speed" || a == "--exit-after")
        {
            if (!next(v))
            {
                return false;
            }
            (a == "--speed" ? _o.speed : _o.exitAfter) = std::atof(v.c_str());
        }
        else if (a == "--address")
        {
            if (!next(_o.address))
            {
                return false;
            }
        }
        else if (a == "--touch")
        {
            _o.touch = true;
        }
        else if (a == "--touch-device")
        {
            if (!next(_o.touchDevice))
            {
                return false;
            }
            _o.touch = true;
        }
        else if (a == "--ntfy-server")
        {
            if (!next(_o.ntfyServer))
            {
                return false;
            }
        }
        else if (a == "--chime-command")
        {
            if (!next(_o.chimeCommand))
            {
                return false;
            }
        }
        else if (a == "--music-command")
        {
            if (!next(_o.musicCommand))
            {
                return false;
            }
        }
        else if (a == "--weather-command")
        {
            if (!next(_o.weatherCommand))
            {
                return false;
            }
        }
        else if (a == "--proofing-command")
        {
            if (!next(_o.proofingCommand))
            {
                return false;
            }
        }
        else if (a == "--doughs-command")
        {
            if (!next(_o.doughsCommand))
            {
                return false;
            }
        }
        else if (a == "--live-file")
        {
            if (!next(_o.livePath))
            {
                return false;
            }
        }
        else if (a == "--trace")
        {
            if (!next(_o.tracePath))
            {
                return false;
            }
        }
        else if (a == "--log")
        {
            if (!next(_o.logPath))
            {
                return false;
            }
        }
        else if (a == "--settings")
        {
            if (!next(_o.settingsPath))
            {
                return false;
            }
        }
        else if (a == "--size")
        {
            if (!next(v) || std::sscanf(v.c_str(), "%dx%d", &_o.cols, &_o.rows) != 2)
            {
                std::fprintf(stderr, "gina-console: --size is COLSxROWS, e.g. 100x30\n");
                return false;
            }
        }
        else if (a == "--press")
        {
            if (!next(v) || v.find('=') == std::string::npos)
            {
                std::fprintf(stderr, "gina-console: --press is SECONDS=KEYS\n");
                return false;
            }
            const auto eq = v.find('=');
            std::string keys = v.substr(eq + 1);
            if (keys == "enter")
            {
                keys = "\r";
            }
            else if (keys == "space")
            {
                keys = " ";
            }
            else if (keys == "esc")
            {
                keys = "\x1b";
            }
            else if (keys == "left")
            {
                keys = "\x1b[D";
            }
            else if (keys == "right")
            {
                keys = "\x1b[C";
            }
            else if (keys == "up")
            {
                keys = "\x1b[A";
            }
            else if (keys == "down")
            {
                keys = "\x1b[B";
            }
            else if (!keys.empty() && keys[0] == '/')
            {
                keys += "\r"; // a command is typed and entered
            }
            _o.presses.emplace_back(std::atof(v.substr(0, eq).c_str()), keys);
        }
        else if (a == "--date")
        {
            std::tm probe{};
            if (!next(_o.date) || !parseDate(_o.date, probe))
            {
                std::fprintf(stderr, "gina-console: --date is YYYY-MM-DD or YYYY-MM-DDTHH:MM\n");
                return false;
            }
        }
        else if (a == "-h" || a == "--help")
        {
            usage();
            std::exit(0);
        }
        else
        {
            std::fprintf(stderr, "gina-console: unknown option %s\n", a.c_str());
            usage();
            return false;
        }
    }
    return true;
}

// Raw events as tools/log_session.py writes them, so a session can be
// replayed (--replay) and its glitches turned into tests.
class EventLog
{
public:
    explicit EventLog(const std::string &_path)
    {
        if (_path.empty())
        {
            return;
        }
        out_.open(_path);
        if (out_)
        {
            out_ << std::fixed << std::setprecision(3);
            out_ << "wall_time,t_s,source,char,hex,uint_le\n";
        }
    }

    bool failed() const
    {
        return !out_.is_open() || !out_;
    }

    void write(const std::vector<Event> &_events)
    {
        if (!out_.is_open())
        {
            return;
        }
        for (const Event &e : _events)
        {
            const char *source = "notify";
            const char *ch = nullptr;
            int bytes = 4;
            switch (e.kind)
            {
            case Event::Kind::Weight:
                ch = "1522";
                break;
            case Event::Kind::Calibration:
                source = "read";
                ch = "1523";
                break;
            case Event::Kind::Battery:
                ch = "battery";
                bytes = 1;
                break;
            case Event::Kind::Disconnected:
                out_ << wallTime() << ',' << e.t << ",event,disconnect,,\n";
                continue;
            default:
                continue;
            }
            char hex[9];
            for (int i = 0; i < bytes; ++i)
            {
                std::snprintf(hex + 2 * i, 3, "%02x", (e.value >> (8 * i)) & 0xffu);
            }
            out_ << wallTime() << ',' << e.t << ',' << source << ',' << ch << ',' << hex << ','
                 << e.value << '\n';
        }
        out_.flush();
    }

private:
    static std::string wallTime()
    {
        using namespace std::chrono;
        const auto now = system_clock::now();
        const std::time_t tt = system_clock::to_time_t(now);
        std::tm tm{};
        localtime_r(&tt, &tm);
        const long ms =
            static_cast<long>(duration_cast<milliseconds>(now.time_since_epoch()).count() % 1000);
        char buf[32];
        std::snprintf(buf, sizeof buf, "%02d:%02d:%02d.%03ld", tm.tm_hour, tm.tm_min, tm.tm_sec,
                      ms);
        return buf;
    }

    std::ofstream out_;
};

// Local time as the logs write it.
std::string nowStamp()
{
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
    localtime_r(&t, &tm);
    char when[32];
    std::strftime(when, sizeof when, "%Y-%m-%d %H:%M", &tm);
    return when;
}

std::string printGrams(double _g)
{
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.1f", _g);
    return buf;
}

class Console
{
public:
    Console(const Options &_o, Source &_source) : opts_(_o), source_(_source)
    {
        if (!opts_.date.empty())
        {
            // The clock runs on from the day it pretends it is.
            const std::time_t now = std::time(nullptr);
            std::tm tm{};
            localtime_r(&now, &tm);
            if (parseDate(opts_.date, tm))
            {
                clockShiftS_ = std::difftime(std::mktime(&tm), now);
            }
        }
        std::string text;
        if (readFile(opts_.settingsPath, text))
        {
            std::vector<std::string> errors;
            settings_ = parseSettings(text, &errors);
            if (!errors.empty())
            {
                say("settings: " + errors.front(), true);
            }
        }
        runner_ = ProfileRunner(findProfile(settings_.profile));
        applySettings();
        const auto dir = std::filesystem::path(opts_.settingsPath).parent_path();
        historyPath_ = (dir / "brews.csv").string();
        checksPath_ = (dir / "checks.csv").string();
        catchBestPath_ = (dir / "catch-best").string();
        if (readFile(catchBestPath_, text))
        {
            catch_.setBest(std::max(0, std::atoi(text.c_str())));
        }
        if (readFile(historyPath_, text))
        {
            history_ = parseHistory(text);
        }
        stats_ = brewStats(history_, settings_.pour);
        if (!opts_.tracePath.empty())
        {
            trace_.open(opts_.tracePath);
        }
        // The timer mode: what was running and lately run, kept beside the
        // settings, so a restart (a deploy's too) loses nothing.
        timersPath_ = (dir / "timers").string();
        inboxPath_ = (dir / "inbox").string();
        recentsPath_ = (dir / "recent-timers").string();
        watchPath_ = (dir / "stopwatch").string();
        activityPath_ = (dir / "activity").string();
        bakePath_ = (dir / "sourdough").string();
        if (readFile(bakePath_, text))
        {
            bake_ = kitchen::parseBake(text);
        }
        pizzaPath_ = (dir / "pizza").string();
        if (readFile(pizzaPath_, text))
        {
            pizzaDough_ = kitchen::parsePizza(text);
        }
        if (readFile(timersPath_, text))
        {
            timers_.set(kitchen::parseTimers(text));
        }
        timerLogPath_ = (dir / "timer-log").string();
        timerLog_.load(timers_.all(), readFile(timerLogPath_, text)
                                          ? kitchen::parseTimerLog(text)
                                          : std::vector<kitchen::TimerRun>{});
        if (readFile(recentsPath_, text))
        {
            recents_ = kitchen::parseRecents(text);
        }
        if (readFile(watchPath_, text))
        {
            watch_ = kitchen::parseStopwatch(text);
        }
        const std::string activity = readFile(activityPath_, text) ? text : "";
        chooseSize(); // the first screen, by the settings just read
        if (activity.rfind("timer", 0) == 0)
        {
            openTimers();
        }
        else if (activity.rfind("sourdough", 0) == 0)
        {
            openSourdough();
        }
        else if (activity.rfind("pizza", 0) == 0)
        {
            openPizza();
        }
        else if (activity.rfind("baking", 0) == 0)
        {
            openBaking(BAKING_SOURDOUGH);
        }
        else if (activity.rfind("music", 0) == 0)
        {
            openMusic();
        }
        else if (activity.rfind("scale", 0) == 0)
        {
            openScale();
            if (needsScale())
            {
                openDevices(); // no scale chosen yet: that comes first
            }
        }
        else if (needsScale())
        {
            openDevices(); // no scale chosen yet: that comes first
        }
        backlight_ = std::make_unique<Backlight>(settings_.backlight);
        if (!backlight_->problem().empty())
        {
            say(backlight_->problem(), true);
        }
        if (opts_.touch)
        {
            std::string problem;
            touch_ = openTouchscreen(opts_.touchDevice, problem);
            if (!problem.empty())
            {
                say(problem, true);
            }
        }
    }

    bool quit() const
    {
        return quit_;
    }

    void handle(const std::vector<Event> &_events, double _now)
    {
        for (const Event &e : _events)
        {
            switch (e.kind)
            {
            case Event::Kind::Status:
                link_ = e.text;
                break;
            case Event::Kind::Connected:
                link_ = "connected";
                connected_ = true;
                connectedName_ = e.text;
                // The banner shows the name before the scale connects too, so
                // it is kept: a scale set up by its address has none until now.
                if (opts_.mode == Options::Mode::Live && settings_.scaleName != e.text)
                {
                    settings_.scaleName = e.text;
                    save();
                }
                // Whatever the last scale's factor was, this one brings its own.
                deviceCountsPerKg_ = 0;
                deviceFactorFixed_ = false;
                applySettings();
                break;
            case Event::Kind::Disconnected:
                link_ = !linkActive_ ? "let go of the scale to save its battery"
                                     : "disconnected, looking again";
                connected_ = false;
                battery_.lost(e.t);
                deglitch_.reset();
                break;
            case Event::Kind::Calibration:
                deviceCountsPerKg_ = e.value;
                deviceFactorFixed_ = e.text == "fixed";
                applySettings();
                break;
            case Event::Kind::Battery:
                if (e.text == "read")
                {
                    battery_.read(static_cast<int>(e.value), e.t);
                }
                else
                {
                    battery_.notified(static_cast<int>(e.value));
                }
                trace(e.t, "battery " + std::to_string(e.value) + " % (" +
                               (e.text == "read" ? "read" : "notified") + "), showing " +
                               std::to_string(battery_.percent(e.t)) + " %" +
                               (battery_.isOld(e.t) ? " (old)" : ""));
                break;
            case Event::Kind::Leftover:
                trace(e.t, "ended a link to the scale that the kernel had kept");
                break;
            case Event::Kind::Heard:
                // Not traced: what is heard stays in memory, for ten minutes.
                if (const auto p = decodePods(e.bytes.data(), e.bytes.size()))
                {
                    nearby_.heard(*p, e.t);
                }
                break;
            case Event::Kind::Found:
            {
                const std::size_t before = found_.list(e.t).size();
                found_.found(e.id, e.text, scaleModelFor(e.text, {}), e.t);
                if (found_.list(e.t).size() != before)
                {
                    trace(e.t, "found a scale: " + e.text); // not its id: an address
                }
                break;
            }
            case Event::Kind::Weight:
                // For the telemetry: how many arrive a second.
                weightTimes_.push_back(e.t);
                while (weightTimes_.size() > 1 && weightTimes_.front() < e.t - 1.0)
                {
                    weightTimes_.pop_front();
                }
                if (auto raw = deglitch_.push(e.value))
                {
                    const Phase before = session_.phase();
                    session_.update(*raw, e.t);
                    if (before != Phase::Brewing && session_.phase() == Phase::Brewing &&
                        session_.startedByPour())
                    {
                        startedByPour(before, e.t);
                    }
                    if (before == Phase::Brewing && session_.phase() != Phase::Brewing)
                    {
                        // Only the weight ends one here: stopping is a key's.
                        session_.calledOff() ? notAPour(e.t) : moreCoffee(e.t);
                    }
                    // Live, no weight arrives while asleep (the link is let go);
                    // a demo or replay keeps streaming, and a cup wakes it.
                    const bool moved = activity_.weight(session_.net(), e.t);
                    if (moved)
                    {
                        trace(e.t, "weight activity, net " + printGrams(session_.net()) + " g");
                    }
                    if (moved && (sleep_.asleep() || sleep_.saving()))
                    {
                        const bool wasOff = sleep_.asleep();
                        sleep_.wake(e.t);
                        if (wasOff)
                        {
                            wake();
                        }
                    }
                }
                break;
            }
        }
        follow(_now);
    }

    void keys(const std::string &_k, double _now)
    {
        if (!_k.empty())
        {
            std::string hex;
            for (const unsigned char c : _k)
            {
                char b[4];
                std::snprintf(b, sizeof b, "%02x ", c);
                hex += b;
            }
            trace(_now, "input " + hex);
        }
        for (std::size_t i = 0; i < _k.size();)
        {
            std::size_t used = 1;
            const char c = _k[i];
            if (c == '\x1b')
            {
                const MouseReport m = parseMouse(_k, i, used);
                if (m.kind != MouseReport::Kind::None)
                {
                    if (m.kind == MouseReport::Kind::Press)
                    {
                        tap(_now);
                    }
                    i += used;
                    continue;
                }
                const textkit::ArrowKey arrow = textkit::parseArrowKey(_k, i, used);
                if (arrow != textkit::ArrowKey::NONE)
                {
                    // The arrows choose the brew's size, and nothing else;
                    // at Christmas, left and right play the catching game.
                    const bool live = admit(_now) && !commandActive_;
                    const bool sideways =
                        arrow == textkit::ArrowKey::LEFT || arrow == textkit::ArrowKey::RIGHT;
                    if (live && doneShowing())
                    {
                        putAwayDone(_now); // a key puts it away, and does nothing else
                    }
                    else if (live && sideways && mayPlay())
                    {
                        catch_.arrow(arrow == textkit::ArrowKey::LEFT, termCols_, _now);
                    }
                    else if (live && overlay_ == Overlay::Devices)
                    {
                        const bool up =
                            arrow == textkit::ArrowKey::LEFT || arrow == textkit::ArrowKey::UP;
                        const int last = static_cast<int>(pickable(_now).size()) - 1;
                        deviceCursor_ =
                            std::clamp(deviceCursor_ + (up ? -1 : 1), 0, std::max(0, last));
                    }
                    else if (live && overlay_ == Overlay::Settings)
                    {
                        // The theme, round and round, and kept.
                        const bool back =
                            arrow == textkit::ArrowKey::LEFT || arrow == textkit::ArrowKey::UP;
                        settings_.theme = nextTheme(settings_.theme, back ? -1 : 1);
                        save();
                        say("theme " + settingValue(settings_, "theme"));
                    }
                    else if (live && overlay_ == Overlay::Profiles)
                    {
                        const bool up =
                            arrow == textkit::ArrowKey::LEFT || arrow == textkit::ArrowKey::UP;
                        const int last = static_cast<int>(builtinProfiles().size());
                        profileCursor_ = std::clamp(profileCursor_ + (up ? -1 : 1), 0, last);
                    }
                    else if (live && overlay_ == Overlay::None && !catch_.on())
                    {
                        // A round of the game hides the lists: nothing to move.
                        const bool back =
                            arrow == textkit::ArrowKey::LEFT || arrow == textkit::ArrowKey::UP;
                        if (choosingActivity_)
                        {
                            const int was = activityIndex_;
                            activityIndex_ = std::clamp(activityIndex_ + (back ? -1 : 1), 0, 4);
                            if (activityIndex_ != was)
                            {
                                listMoved(was, _now);
                            }
                        }
                        else if (timerList_)
                        {
                            const int was = timerIndex_;
                            timerArrow(arrow);
                            if (timerIndex_ != was)
                            {
                                listMoved(was, _now);
                            }
                        }
                        else if (sourdough_)
                        {
                            doughArrow(arrow, _now);
                        }
                        else if (pizza_)
                        {
                            pizzaArrow(arrow, _now);
                        }
                        else if (bakingList_ && phoneLevel_ > 0)
                        {
                            // DOUGHS: any arrow goes to the one before or
                            // after, on the list and on a dough's own screen.
                            const int was = phoneIndex_;
                            const int last = static_cast<int>(phoneDoughs_.all.size()) - 1;
                            phoneIndex_ =
                                std::clamp(phoneIndex_ + (back ? -1 : 1), 0, std::max(0, last));
                            if (phoneLevel_ == 2)
                            {
                                phoneScroll_ = phoneIndex_; // a screen, not a list: nothing rolls
                            }
                            else if (phoneIndex_ != was)
                            {
                                listMoved(was, _now);
                            }
                        }
                        else if (bakingList_)
                        {
                            // SOURDOUGH, PIZZA or DOUGHS.
                            const int was = bakingIndex_;
                            bakingIndex_ =
                                std::clamp(bakingIndex_ + (back ? -1 : 1), 0, BAKING_RECIPES - 1);
                            if (bakingIndex_ != was)
                            {
                                listMoved(was, _now);
                            }
                        }
                        else if (musicList_)
                        {
                            // Up and Down choose; Left and Right are the volume.
                            if (arrow == textkit::ArrowKey::LEFT ||
                                arrow == textkit::ArrowKey::RIGHT)
                            {
                                volumePress(arrow == textkit::ArrowKey::RIGHT ? 1 : -1);
                            }
                            else
                            {
                                const int was = musicIndex_;
                                musicIndex_ = std::clamp(musicIndex_ + (back ? -1 : 1), 0,
                                                         static_cast<int>(favorites_.size()));
                                if (musicIndex_ != was)
                                {
                                    listMoved(was, _now);
                                }
                            }
                        }
                        else if (choosingMode_)
                        {
                            const int was = modeIndex_;
                            modeIndex_ = back ? 0 : 1;
                            if (modeIndex_ != was)
                            {
                                picked(_now);
                            }
                        }
                        else if (choosing_)
                        {
                            const int was = sizeIndex_;
                            sizeIndex_ =
                                std::clamp(sizeIndex_ + (back ? -1 : 1), 0, BREW_SIZES - 1);
                            if (sizeIndex_ != was && sizeStillSince_ >= 0.0)
                            {
                                // Moving the list shakes off the snow settled on it.
                                shakenIndex_ = was;
                                shakenStoodS_ = _now - sizeStillSince_;
                                shakenAt_ = _now;
                            }
                            if (sizeIndex_ != was)
                            {
                                sizeStillSince_ = -1.0;
                                picked(_now);
                            }
                        }
                    }
                    i += used;
                    continue;
                }
            }
            // A whole key: ø is one, and so is Delete, which isn't Esc.
            const std::size_t length = keyLength(_k, i);
            const bool unknown = c == '\x1b' && length > 1;
            if (!admit(_now))
            {
                i += length; // it woke the screen, and does nothing else
                continue;
            }
            if (doneShowing())
            {
                putAwayDone(_now); // any key puts it away, and does nothing else
            }
            else if (unknown)
            {
                // Delete, Home, F5: nothing here is on them.
            }
            else if (commandActive_)
            {
                for (std::size_t k = 0; k < length; ++k)
                {
                    commandKey(_k[i + k], _now);
                }
            }
            else
            {
                plainKey(c, _now);
            }
            i += length;
        }
        follow(_now);
    }

    // Once a frame: taps from the touchscreen.
    void poll(double _now)
    {
        followScale();
        // The catching game: it ends if the screen it's on goes, a brew
        // starting, say, and a new best is kept.
        if (catch_.on() && !mayPlay())
        {
            catch_.stop();
        }
        catch_.update(_now);
        if (catch_.takeNewBest())
        {
            saveFile(catchBestPath_, std::to_string(catch_.best()) + "\n");
        }
        // The swirl turns faster as the water goes in faster.
        if (lastPollT_ >= 0.0)
        {
            const double dt = std::clamp(_now - lastPollT_, 0.0, 0.5);
            const bool brewing = session_.phase() == Phase::Brewing;
            const double rate =
                brewing && dt > 0.0 ? std::max(0.0, (session_.water() - lastWater_) / dt) : 0.0;
            flow_ += (rate - flow_) * (dt / (dt + 0.8));
            swirl_ += dt * (0.3 + 0.25 * flow_);
            // The size list rolls to the chosen one, quickly.
            roll(sizeScroll_, sizeIndex_, dt);
            // Snow settles on a list (the sizes, the top list, the timers)
            // from when it comes to rest.
            const bool atRest = choosingActivity_ ? activityScroll_ == activityIndex_
                                : timerList_      ? timerScroll_ == timerIndex_
                                : sourdough_      ? doughScroll_ == doughIndex_
                                : pizza_          ? pizzaScroll_ == pizzaIndex_
                                : bakingList_     ? (phoneLevel_ > 0 ? phoneScroll_ == phoneIndex_
                                                                       : bakingScroll_ == bakingIndex_)
                                : musicList_      ? musicScroll_ == musicIndex_
                                                  : sizeScroll_ == sizeIndex_;
            if (!choosing_ && !choosingActivity_ && !timerList_ && !bakingList_ && !sourdough_ &&
                !pizza_ && !musicList_)
            {
                sizeStillSince_ = -1.0;
                shakenIndex_ = -1;
            }
            else if (atRest && sizeStillSince_ < 0.0)
            {
                sizeStillSince_ = _now;
            }
            // A recipe's number changed where it stands (an arrow, a typed
            // amount): the snow stays where the number's top stays, and for
            // that the screen is told how the numbers stood before.
            const bool recipeUp = sourdough_ || pizza_;
            const bool sameNumbers =
                bake_.flourG == shownBake_.flourG && bake_.waterPct == shownBake_.waterPct &&
                kitchen::formatPizza(pizzaDough_) == kitchen::formatPizza(shownPizza_);
            if (!recipeUp || sizeStillSince_ < 0.0)
            {
                numbersWere_.clear(); // off the recipe, or the list moved: all of it fell
            }
            else if (recipeWasUp_ && !sameNumbers)
            {
                numbersWere_.push_front({shownBake_, shownPizza_, _now});
                if (numbersWere_.size() > NUMBERS_KEPT)
                {
                    numbersWere_.pop_back();
                }
            }
            // Past the longest the snow takes to pile up, how the numbers
            // stood no longer shows.
            while (!numbersWere_.empty() && _now - numbersWere_.back().agoS > SNOW_PILED_S)
            {
                numbersWere_.pop_back();
            }
            shownBake_ = bake_;
            shownPizza_ = pizzaDough_;
            recipeWasUp_ = recipeUp;
            roll(profileScroll_, profileCursor_, dt);
            roll(deviceScroll_, deviceCursor_, dt);
            roll(modeScroll_, modeIndex_, dt);
            roll(activityScroll_, activityIndex_, dt);
            roll(timerScroll_, timerIndex_, dt);
            roll(doughScroll_, doughIndex_, dt);
            roll(pizzaScroll_, pizzaIndex_, dt);
            roll(bakingScroll_, bakingIndex_, dt);
            roll(phoneScroll_, phoneIndex_, dt);
            roll(musicScroll_, musicIndex_, dt);
        }
        lastPollT_ = _now;
        lastWater_ = session_.water();
        // Over the timers, the baking or the music a clock that started by
        // itself has to last a little first: a hand on the scale is gone by
        // then. The clock is backdated, so a pour loses nothing.
        const bool kitchen =
            choosingActivity_ || timerList_ || bakingList_ || musicList_ || sourdough_ || pizza_;
        if (session_.phase() != Phase::Brewing)
        {
            brewingSince_ = -1.0;
        }
        else if (brewingSince_ < 0.0)
        {
            brewingSince_ = _now;
        }
        const bool showBrew =
            session_.phase() == Phase::Brewing &&
            (!kitchen || !session_.startedByItself() || _now - brewingSince_ >= POUR_LASTS_S);
        if (showBrew)
        {
            choosing_ = false; // the water is going in: no question left to ask
            choosingMode_ = false;
            card_ = -1;
            choosingActivity_ = false; // a pour over the timer: coffee it is
            scale_ = false;
            timerList_ = false;
            bakingList_ = false;
            musicList_ = false;
            sourdough_ = false;
            pizza_ = false;
            if (!brewSeen_ && overlay_ != Overlay::Calibrate)
            {
                overlay_ = Overlay::None; // the brew screen, whatever was open
            }
        }
        brewSeen_ = showBrew;
        checkInbox(_now);
        checkTimers(_now);
        checkWeather(_now);
        checkProofing(_now);
        checkDoughs(_now);
        tellLive(_now);

        if (touch_ && touch_->taps() > 0)
        {
            trace(_now, "touchscreen tap");
            tap(_now); // several in one frame are one tap
        }
        follow(_now);
    }

    // What a tap does now: the next thing, whatever the screen shows.
    void tap(double _now)
    {
        if (!admit(_now))
        {
            return;
        }
        if (doneShowing())
        {
            putAwayDone(_now);
        }
        else if (overlay_ != Overlay::None)
        {
            // With a page or a list open over the screen a tap is Space
            // there: it closes the help, picks from "which scale?". It was
            // the next step of what lay underneath, and locked coffee's
            // dose unseen.
            plainKey(' ', _now);
        }
        else if (!timerGate(_now) && !sizeGate())
        {
            act(currentTap(), _now);
        }
        follow(_now);
    }

    // Before every brew: who is brewing (Barista, or Wife for the guide),
    // then the size, then, in the guide, the cards for what comes before the
    // scale matters. True when the key went to one of those: it confirmed a
    // choice, turned a card, or, after a finished brew, started the next
    // one from the top.
    bool sizeGate()
    {
        if (overlay_ != Overlay::None)
        {
            return false;
        }
        if (choosingMode_)
        {
            choosingMode_ = false;
            wife_ = modeIndex_ == 1;
            choosing_ = true;
            sizeIndex_ = 0;
            sizeScroll_ = 0.0;
            return true;
        }
        if (choosing_)
        {
            choosing_ = false;
            if (session_.phase() == Phase::Done)
            {
                tare(); // the next brew starts from here
            }
            else if (session_.unlock())
            {
                // Back here after the coffee was locked (Esc, or asleep and
                // woken): that brew is over. Coffee still on the scale is
                // weighed again, against this size's range.
                trace(now_, "back to the sizes: the locked coffee let go");
            }
            applySettings();
            card_ = wife_ ? 0 : -1;
            return true;
        }
        if (card_ >= 0)
        {
            if (++card_ >= static_cast<int>(cards().size()))
            {
                card_ = -1;
                if (session_.phase() != Phase::Brewing)
                {
                    tare(); // the filter is rinsed and the cup emptied: zero here
                }
            }
            return true;
        }
        if (session_.phase() == Phase::Done)
        {
            chooseSize();
            return true;
        }
        return false;
    }

    // From the top: who is brewing, on Barista. With the guide off (the
    // default) nobody is asked, and the top is the sizes.
    void chooseSize()
    {
        choosingActivity_ = false;
        scale_ = false;
        timerList_ = false;
        bakingList_ = false;
        musicList_ = false;
        sourdough_ = false;
        pizza_ = false;
        choosingMode_ = settings_.guide;
        modeIndex_ = 0;
        modeScroll_ = 0.0;
        choosing_ = !settings_.guide;
        card_ = -1;
        wife_ = false;
        sizeIndex_ = 0;
        sizeScroll_ = 0.0;
    }

    // Esc: one screen back, before the clock runs. False at the first one.
    bool stepBack()
    {
        if (choosingMode_ || session_.phase() == Phase::Brewing)
        {
            return false;
        }
        if (choosing_)
        {
            if (!settings_.guide)
            {
                return false; // the sizes are the first screen
            }
            choosing_ = false;
            choosingMode_ = true;
        }
        else if (card_ > 0)
        {
            --card_;
        }
        else
        {
            card_ = -1;
            choosing_ = true; // back to the sizes, on the one that was chosen
        }
        return true;
    }

    std::vector<std::string> cards() const
    {
        return prepCards(size().doseMinG, size().doseMaxG);
    }

    // The sizes (gina/recipe.hpp): the water setting and up from it
    // (250, 375, 500, 750), then RATIO.
    BrewSize sizeAt(int _index) const
    {
        return brewSize(_index, settings_.waterG, settings_.doseMinG, settings_.doseMaxG);
    }

    BrewSize size() const
    {
        return sizeAt(sizeIndex_);
    }

    // A free brew's water: the size's, whatever the coffee weighs; RATIO's
    // follows the coffee once it is locked.
    double freeWater() const
    {
        return brewWater(size(), session_.dose());
    }

    // The finish goal is set for the smallest size; a free brew with more
    // water gets as much more time. A profile keeps it as set. The pour goal
    // is the same for every size (Martin: "we're aiming for 1:45-2:00 for
    // pours, regardless of brew size").
    double sized(double _goalS) const
    {
        return runner_.profile() != nullptr || settings_.waterG <= 0.0
                   ? _goalS
                   : goalForSize(_goalS, freeWater() / settings_.waterG);
    }

    // A tap, Space or Enter: the next thing.
    void act(TapAction _action, double _now)
    {
        switch (_action)
        {
        case TapAction::Tare:
            tare();
            break;
        case TapAction::LockDose:
        case TapAction::Brew:
        case TapAction::Start:
            brew(_now);
            break;
        case TapAction::ConfirmStep:
            runner_.confirm();
            break;
        case TapAction::Stop:
            if (stopCounts(session_.elapsed(_now)))
            {
                finish(_now);
            }
            else
            {
                say("Brewing. Space stops the clock once it has drained.");
            }
            break;
        case TapAction::None:
            break;
        }
    }

    // Space was forgotten and the water is going in: the session started the
    // brew, backdated to the first water. After a finished brew it's a new one.
    void startedByPour(Phase _before, double _now)
    {
        if (_before == Phase::Done)
        {
            runner_.reset(); // a new brew: its profile from the first step
            pour_.reset();
            fireworksAt_ = -1.0;
        }
        trace(_now, "started by the pour");
        say(session_.dose()
                ? "Started by the pour, with " + printGrams(*session_.dose()) + " g of coffee."
                : std::string("Started by the pour (the coffee wasn't weighed)."));
    }

    // An arrow moved the sizes or who's brewing: at New Year, rockets.
    void picked(double _now)
    {
        pickedAt_ = _now;
        ++picks_;
    }

    // The clock started by itself on what settled short of a pour: more
    // coffee, or a hand on the dripper. The session waits for the water again.
    void moreCoffee(double _now)
    {
        runner_.reset();
        pour_.reset();
        fireworksAt_ = -1.0;
        trace(_now, "settled short of a pour: more coffee, the clock waits again");
        say(session_.dose() ? "More coffee: " + printGrams(*session_.dose()) +
                                  " g. The clock starts with the water."
                            : std::string("More coffee: zeroed again. The clock starts with "
                                          "the water."));
    }

    // The clock started by itself and the weight went back: a hand on the
    // scale. All is as it was, and nothing goes into the history.
    void notAPour(double _now)
    {
        runner_.reset();
        pour_.reset();
        fireworksAt_ = -1.0;
        trace(_now, "the weight went back: not a pour, the brew is called off");
        say("That wasn't water: the clock is put back.");
    }

    // The coffee's in, brew. A dose on the scale locks as it stands; coffee
    // that went on before the zero is zeroed with, and the brew goes on
    // without a dose.
    void brew(double _now)
    {
        // With auto-start off, the key goes all the way in: the coffee is
        // in, then the water is starting.
        if (session_.phase() == Phase::Ready && !settings_.autoStart)
        {
            session_.start(_now);
            return;
        }
        const bool wasDone = session_.phase() == Phase::Done;
        const char *pour = settings_.autoStart ? " Pour: the clock starts with the water."
                                               : " Space starts the clock.";
        switch (session_.brew())
        {
        case BrewStart::DoseLocked:
            say("Coffee locked at " + printGrams(*session_.dose()) + " g." + pour);
            break;
        case BrewStart::DoseUnknown:
            if (wasDone)
            {
                runner_.reset(); // a new brew: its profile from the first step
                pour_.reset();
                fireworksAt_ = -1.0;
            }
            say(std::string("Zeroed with the coffee in.") + pour);
            break;
        case BrewStart::NotNow:
            break;
        }
    }

    // The brew as it stands, for a phone: four times a second while the scale
    // is connected and in use for coffee. Otherwise there is no file.
    void tellLive(double _now)
    {
        constexpr double EVERY_S = 0.25;
        if (opts_.livePath.empty())
        {
            return;
        }
        if (!connected_ || scale_)
        {
            stopTellingLive();
            return;
        }
        if (liveAt_ >= 0.0 && _now >= liveAt_ && _now - liveAt_ < EVERY_S)
        {
            return;
        }
        liveAt_ = _now;
        LiveBrew b;
        b.phase = session_.phase();
        if (session_.hasReading())
        {
            b.netG = session_.net();
            b.waterG = session_.water();
        }
        b.targetG = runner_.target(freeWater());
        b.doseMinG = session_.config().doseMinG;
        b.doseMaxG = session_.config().doseMaxG;
        b.doseG = session_.dose();
        b.elapsedS = session_.elapsed(_now);
        b.pouredS = pour_.pouredAt();
        if (pourIsTimed(runner_.profile()))
        {
            b.pour = settings_.pour;
        }
        b.zone = zoneFor(b.waterG, b.targetG, settings_.toleranceG);
        b.battery = battery_.percent(_now);
        b.batteryLow = batteryState(b.battery, SCALE_LOW_UNDER) == BatteryState::Low;
        b.batteryOld = battery_.isOld(_now);
        b.abandoned = session_.abandoned();
        if (const Profile *p = runner_.profile())
        {
            const std::size_t i = runner_.index();
            b.profile = p->name;
            b.step = static_cast<int>(i);
            b.steps = static_cast<int>(p->steps.size());
            b.now = i < p->steps.size() ? describe(p->steps[i]) : "";
            b.then = i + 1 < p->steps.size() ? describe(p->steps[i + 1]) : "";
        }
        saveFile(opts_.livePath, formatLive(b)); // one that fails is no loss: the next is near
    }

    void stopTellingLive()
    {
        if (liveAt_ >= 0.0)
        {
            std::error_code ec;
            std::filesystem::remove(opts_.livePath, ec);
            liveAt_ = -1.0;
        }
    }

    // The terminal's size, from each frame: the catching game is thrown for it.
    void sizeIs(int _cols, int _rows)
    {
        termCols_ = _cols;
        termRows_ = _rows;
    }

    View view(int _cols, int _rows, textkit::Mode _mode, double _now) const
    {
        View v;
        v.cols = _cols;
        v.rows = _rows;
        v.catchGame = catch_.view(_now);
        v.mode = _mode;
        v.connected = connected_;
        v.scaleName = connected_ ? connectedName_ : settings_.scaleName;
        v.link = link_;
        for (const double t : weightTimes_)
        {
            v.readingsPerS += t > _now - 1.0 ? 1.0 : 0.0;
        }
        v.battery = battery_.percent(_now);
        v.batteryOld = battery_.isOld(_now);
        v.batteryAgeS = battery_.age(_now);
        v.countsPerKg = session_.countsPerKg();
        v.calibrationFrom = deviceFactorFixed_          ? "device"
                            : settings_.countsPerKg > 0 ? "local"
                            : deviceCountsPerKg_ > 0    ? "device"
                                                        : "default";
        v.phase = session_.phase();
        v.hasReading = session_.hasReading();
        v.net = session_.net();
        v.water = session_.water();
        v.dose = session_.dose();
        v.doseInRange = session_.doseInRange();
        v.doseMinG = session_.config().doseMinG;
        v.doseMaxG = session_.config().doseMaxG;
        v.minDoseG = session_.config().minDoseG;
        v.autoStart = settings_.autoStart;
        v.elapsed = session_.elapsed(_now);
        v.target = runner_.target(freeWater());
        v.choosingSize = choosing_;
        v.sizeIndex = sizeIndex_;
        v.sizeScroll = sizeScroll_;
        v.sizeStillS = sizeStillSince_ >= 0.0 ? _now - sizeStillSince_ : 0.0;
        v.shakenIndex = shakenIndex_;
        v.shakenStoodS = shakenStoodS_;
        v.shakenAgoS = _now - shakenAt_;
        for (const View::NumbersWere &w : numbersWere_)
        {
            v.numbersWere.push_back({w.bake, w.pizza, _now - w.agoS});
        }
        v.pickedAgoS = picks_ > 0 ? _now - pickedAt_ : 1e9;
        v.picks = picks_;
        static const char *const BLURBS[] = {"one big mug", "a mug and a half", "two big mugs",
                                             "three big mugs"};
        static_assert(std::size(BLURBS) == WATER_SIZES, "a blurb for every amount of water");
        for (int i = 0; i < BREW_SIZES; ++i)
        {
            const BrewSize s = sizeAt(i);
            v.sizes.push_back(
                {s.waterG, s.doseMinG, s.doseMaxG, i < WATER_SIZES ? BLURBS[i] : "", s.byRatio});
        }
        v.choosingMode = choosingMode_;
        v.firstScreen = choosingActivity_; // above it all: Esc puts the screen to sleep
        v.choosingActivity = choosingActivity_;
        v.activityIndex = activityIndex_;
        v.activityScroll = activityScroll_;
        v.scale = scale_;
        v.timerMode = timerList_ || bakingList_ || sourdough_ || pizza_ || musicList_;
        v.kitchenTitle = timerList_ ? "TIMER" : musicList_ ? "MUSIC" : "BAKING";
        v.bakingList = bakingList_;
        v.bakingIndex = bakingIndex_;
        v.bakingScroll = bakingScroll_;
        v.phoneLevel = bakingList_ ? phoneLevel_ : 0;
        v.phoneDoughs = phoneDoughs_;
        v.phoneKnown = phoneKnown_;
        v.phoneIndex = phoneIndex_;
        v.phoneScroll = phoneScroll_;
        v.pizza = pizza_;
        v.pizzaIndex = pizzaIndex_;
        v.pizzaScroll = pizzaScroll_;
        v.pizzaDough = pizzaDough_;
        v.musicList = musicList_;
        v.favorites = favorites_;
        v.musicLooking = musicLooking_;
        v.musicProblem = musicProblem_;
        v.musicIndex = musicIndex_;
        v.musicScroll = musicScroll_;
        v.sourdough = sourdough_;
        v.doughIndex = doughIndex_;
        v.doughScroll = doughScroll_;
        v.bake = bake_;
        v.timerList = timerList_;
        v.timerIndex = timerIndex_;
        v.timerScroll = timerScroll_;
        v.timers = timers_.all();
        v.recents = recents_;
        v.stopwatch = watch_;
        v.stopwatchSince = watch_ ? clockAt(watch_->startedAt) : "";
        v.newMinutes = newMinutes_;
        v.newMuted = newMuted_;
        v.wallNow = unixNow();
        v.weather = askWeather_.when.fresh(now_) ? weather_ : "";
        if (askProofing_.when.fresh(now_))
        {
            v.proofing = kitchen::proofingText(proofing_);
            v.proofingWrong = kitchen::proofingWrong(proofing_);
        }
        v.showDone = doneShowing();
        if (v.showDone)
        {
            v.done = done_.front();
            v.doneStarted = clockAt(v.done.endedAt - v.done.lengthS);
        }
        v.saverTimers = saverTimersLine();
        v.modeIndex = modeIndex_;
        v.modeScroll = modeScroll_;
        v.wife = wife_;
        if (card_ >= 0)
        {
            const auto all = cards();
            v.card = all[static_cast<std::size_t>(card_)];
            v.cardNumber = card_ + 1;
            v.cardCount = static_cast<int>(all.size());
        }
        else if (wife_ && !choosingMode_ && !choosing_ && runner_.profile() == nullptr)
        {
            v.guide = guideLine(v.phase, v.water, v.target, v.elapsed,
                                zoneFor(v.water, v.target, settings_.toleranceG),
                                session_.config().doseMinG, session_.config().doseMaxG,
                                settings_.autoStart);
        }
        v.toleranceG = settings_.toleranceG;
        v.profile = runner_.profile();
        v.stepIndex = runner_.index();
        v.waitingForTap = runner_.waitingForTap();
        v.overlay = overlay_;
        v.profileCursor = profileCursor_;
        for (const FoundScale &d : pickable(_now))
        {
            v.devices.push_back({d.name});
        }
        v.deviceConnected = connected_ ? connectedName_ : std::string();
        v.deviceCursor = deviceCursor_;
        v.deviceScroll = deviceScroll_;
        v.deviceProblem = source_.scanProblem();
        v.calibrate = cal_;
        v.batteryScreen = batteryKey_.held(_now);
        v.heard = nearby_.recent(_now);
        v.heardNow = _now;
        v.profileScroll = profileScroll_;
        v.settings = settings_;
        v.settingsPath = opts_.settingsPath;
        v.message = message_;
        v.messageIsError = messageIsError_;
        v.messageAnswersCommand = messageAnswersCommand_;
        v.verbose = verbose_;
        v.animate = true;
        v.animT = _now;
        v.swirl = swirl_;
        v.commandActive = commandActive_;
        v.command = command_;
        v.brews = stats_.brews;
        v.streak = stats_.streak;
        v.bestStreak = stats_.bestStreak;
        v.closestS = stats_.closestS;
        v.pour = settings_.pour;
        v.finishFromS = sized(settings_.finishFromS);
        v.finishToS = sized(settings_.finishToS);
        v.pouredAt = pour_.pouredAt();
        v.fireworksT = fireworksAt_ >= 0.0 ? _now - fireworksAt_ : -1.0;
        v.fireworksSmall = fireworksSmall_;
        v.asleep = sleep_.asleep();
        v.saver = sleep_.saving();
        v.saverT = _now - saverAt_;
        v.saverConnected = linkActive_;
        {
            // The season is for the brew screen too: at Christmas it snows.
            const auto wall = wallNow();
            const std::time_t t = std::chrono::system_clock::to_time_t(wall);
            std::tm tm{};
            localtime_r(&t, &tm);
            const double fraction =
                std::chrono::duration<double>(wall - std::chrono::system_clock::from_time_t(t))
                    .count();
            const double dayS = tm.tm_hour * 3600.0 + tm.tm_min * 60.0 + tm.tm_sec + fraction;
            char hm[8];
            std::strftime(hm, sizeof hm, "%H:%M", &tm);
            v.saverClock = hm;
            v.season = seasonNow();
            v.decemberDay = tm.tm_mon == 11 ? tm.tm_mday : 0;
            // New Year is Christmas with fireworks, as many as the time says,
            // or as many as late on New Year's Eve when the theme says so.
            const double fromNewYear = fromNewYearS(tm.tm_mon + 1, tm.tm_mday, dayS);
            if (settings_.theme == Theme::Seasonal)
            {
                v.rocketsPerS = rocketsPerS(fromNewYear);
                v.newYear = isNewYear(fromNewYear);
                v.wordsT = wordsT(fromNewYear);
            }
            else if (settings_.theme == Theme::NewYear)
            {
                v.rocketsPerS = NY_EVENING_PER_S;
                const double words = std::fmod(dayS, NY_WORDS_EVERY_S);
                v.wordsT = words < NY_WORDS_S ? words : -1.0;
                v.newYear = true;
            }
        }
        v.abandoned = session_.abandoned();
        v.hint = hint();
        v.cue = keyCue(session_.phase(), currentTap());
        v.touch = touch_ != nullptr;
        return v;
    }

private:
    void trace(double _now, const std::string &_what)
    {
        if (trace_.is_open())
        {
            char t[32];
            std::snprintf(t, sizeof t, "%9.2f ", _now);
            trace_ << t << _what << " (quiet " << printGrams(activity_.quietFor(_now))
                   << " s, phase " << static_cast<int>(session_.phase()) << ")\n";
            trace_.flush();
        }
    }

    // The time, for the season and the time of day: now, or as --date has it.
    std::chrono::system_clock::time_point wallNow() const
    {
        using namespace std::chrono;
        return system_clock::now() +
               duration_cast<system_clock::duration>(duration<double>(clockShiftS_));
    }

    // New Year's Eve, six o'clock to two, when the theme goes by the calendar.
    bool newYearsNight() const
    {
        if (settings_.theme != Theme::Seasonal)
        {
            return false;
        }
        const std::time_t t = std::chrono::system_clock::to_time_t(wallNow());
        std::tm tm{};
        localtime_r(&t, &tm);
        return isNewYearsNight(fromNewYearS(tm.tm_mon + 1, tm.tm_mday,
                                            tm.tm_hour * 3600.0 + tm.tm_min * 60.0 + tm.tm_sec));
    }

    // The season, by today's date (Christmas from 25 November to New Year's Day).
    Season seasonNow() const
    {
        switch (settings_.theme)
        {
        case Theme::Christmas:
        case Theme::NewYear: // Christmas, with fireworks
            return Season::Christmas;
        case Theme::None:
            return Season::None;
        case Theme::Seasonal:
            break;
        }
        const std::time_t t = std::chrono::system_clock::to_time_t(wallNow());
        std::tm tm{};
        localtime_r(&t, &tm);
        return seasonFor(tm.tm_mon + 1, tm.tm_mday);
    }

    // Whether the catching game may be played now: at Christmas, before a brew
    // (the size screen, or a finished brew's), with nothing open over it and
    // room on the screen for it.
    bool mayPlay() const
    {
        // Not on the timer list: its left and right set the time.
        const bool between = choosing_ || choosingActivity_ || session_.phase() == Phase::Done;
        return between && !timerList_ && !bakingList_ && !sourdough_ && !pizza_ && !musicList_ &&
               !doneShowing() && !choosingMode_ && overlay_ == Overlay::None && !commandActive_ &&
               !sleep_.saving() && termCols_ >= 40 && termRows_ >= 16 &&
               seasonNow() == Season::Christmas;
    }

    // The message line fades after MESSAGE_SECONDS: on a screen colleagues
    // walk up to, yesterday's notice is just noise.
    static constexpr double MESSAGE_SECONDS = 15.0;

    // _show: on the quiet screen too, which otherwise only answers what was
    // typed. The timers' own words, said to a key or by themselves.
    void say(const std::string &_m, bool _error = false, bool _show = false)
    {
        if (!_error && saveFailedAt_ == now_)
        {
            return; // "RICE started" mustn't hide that it wasn't saved
        }
        message_ = _m;
        messageIsError_ = _error;
        messageAnswersCommand_ = answering_ || _show;
        messageAt_ = now_;
    }

    // Settings and the profile decide the session's rules and calibration.
    void applySettings()
    {
        SessionConfig c = session_.config();
        const Profile *p = runner_.profile();
        // The size scales a free brew's coffee with its water; a profile
        // brings its own amounts.
        c.doseMinG = p != nullptr ? p->doseMinG : size().doseMinG;
        c.doseMaxG = p != nullptr ? p->doseMaxG : size().doseMaxG;
        c.autoStart = settings_.autoStart;
        c.startThresholdG = settings_.startThresholdG;
        session_.setConfig(c);
        // A scale that sends grams has a factor that is a fact about its
        // messages; the local one was measured on a Gina's load cell.
        session_.setCountsPerKg(deviceFactorFixed_          ? deviceCountsPerKg_
                                : settings_.countsPerKg > 0 ? settings_.countsPerKg
                                : deviceCountsPerKg_ > 0    ? deviceCountsPerKg_
                                                            : DEFAULT_COUNTS_PER_KG);
    }

    void save()
    {
        writeText(opts_.settingsPath, formatSettings(settings_));
    }

    // Let the profile catch up with the readings, and end the brew with it;
    // then give up on a brew nobody came back to, and sleep when nobody's here.
    void follow(double _now)
    {
        // The session weighs exactly while SCALE is up, whichever way it
        // closed: Esc, the screen going off, /music, a brew.
        if (scale_ && !session_.weighing())
        {
            weigh(); // refused in a brew, which closes SCALE anyway
        }
        else if (!scale_ && session_.weighing())
        {
            session_.stopWeighing(_now);
        }
        const bool running = session_.phase() == Phase::Brewing;
        runner_.update(session_.water(), session_.elapsed(_now), running, settings_.toleranceG);
        if (running)
        {
            // The pour goal: all the water in at 1:45-2:00 earns fireworks.
            const double full =
                runner_.profile() != nullptr ? runner_.profile()->waterG : freeWater();
            if (pour_.update(session_.water(), full, settings_.toleranceG, session_.elapsed(_now)))
            {
                const double at = *pour_.pouredAt();
                // Fireworks: the full show for on time, a short one for
                // simply landing on the target.
                fireworksAt_ = _now;
                fireworksSmall_ = !onTime(at, settings_.pour);
                if (!fireworksSmall_)
                {
                    say("All water in " + clockLabel(at) + ", right on time!");
                }
                else if (settings_.pour.on())
                {
                    say("All water in " + clockLabel(at) + " (goal " +
                        settingValue(settings_, "pour-goal") + ")");
                }
            }
        }
        if (running && runner_.done())
        {
            finish(_now);
        }
        now_ = _now;
        if (!message_.empty() && _now - messageAt_ > MESSAGE_SECONDS)
        {
            message_.clear();
        }
        const double quiet = activity_.quietFor(_now);
        if (shouldAbandon(session_.phase(), quiet))
        {
            session_.abandon(_now);
            message_.clear();
            if (pour_.pouredAt())
            {
                record(-1.0); // all the water went in: it counts
            }
        }
        // Short idle: the screensaver, still connected so a cup wakes it.
        // Long idle: off and disconnected.
        // A timer running holds the screen as it is, the countdown in its top
        // bar: no saver, never off. Only the saver's other job is done then,
        // letting go of the Gina. One that has ended doesn't: checkTimers
        // counted its end as activity, so it has the usual minutes on the
        // screen, and it is still there when a key or a tap wakes it. A
        // recipe on the screen holds it the same way for RECIPE_HOLD_S after
        // the last key: it is read while the dough is weighed out.
        IdleStage stage = idleStage(
            session_.phase(), quiet, settings_.saverAfterMin * 60.0, settings_.sleepAfterMin * 60.0,
            timers_.any() || watch_.has_value(), sourdough_ || pizza_);
        if (stage == IdleStage::Off && newYearsNight())
        {
            // New Year's Eve: the fireworks stay up all evening, and a dark
            // screen comes on for them. The Gina is let go of as ever.
            stage = IdleStage::Saver;
            if (sleep_.asleep())
            {
                trace(_now, "woken by the New Year");
                sleep_.wake(_now);
                backlight_->set(true);
            }
            if (sleep_.saving())
            {
                setLink(false);
            }
        }
        if (stage == IdleStage::Off && !sleep_.asleep())
        {
            trace(_now, "screen off");
            goToSleep();
        }
        else if (stage == IdleStage::Saver && !sleep_.asleep() && !sleep_.saving())
        {
            trace(_now, "screensaver on");
            startSaver(_now);
        }
        else if (stage == IdleStage::Held && linkActive_ && settings_.saverDisconnect)
        {
            trace(_now, "scale let go (the screen is held)");
            setLink(false); // a 12-hour cold retard doesn't flatten her battery
        }
    }

    void startSaver(double _now)
    {
        sleep_.saver();
        saverAt_ = _now;
        if (settings_.saverDisconnect)
        {
            setLink(false); // a cup can't wake it now: only a tap
        }
        overlay_ = Overlay::None;
        commandActive_ = false;
        command_.clear();
        verbose_ = false; // a stray v doesn't keep the words on for good
        if (!timerList_ && !choosingActivity_ && !bakingList_ && !sourdough_ && !pizza_ &&
            !musicList_ && !scale_)
        {
            chooseSize(); // whoever comes next picks their own size
        }
        applySettings();
    }

    // A tap, key or command: activity, and through the sleep gate. False when
    // it only woke the screen.
    bool admit(double _now)
    {
        if (sleep_.asleep() || sleep_.saving())
        {
            trace(_now, "woken by input");
        }
        activity_.input(_now);
        const bool wasDark = sleep_.asleep() || sleep_.saving();
        const bool act = sleep_.admit(_now);
        if (wasDark)
        {
            wake();
        }
        else if (!linkActive_)
        {
            setLink(true); // the screen was woken or is held without the scale: a key brings it
        }
        return act;
    }

    // Dark, and let go of the Gina: a connected Gina streams weight ten times
    // a second, which costs her battery. The next person starts from the
    // owner's default profile.
    void goToSleep()
    {
        sleep_.sleep();
        backlight_->set(false);
        setLink(false);
        overlay_ = Overlay::None;
        commandActive_ = false;
        command_.clear();
        message_.clear();
        verbose_ = false;
        chooseSize();
        saveActivity("coffee");
        runner_ = ProfileRunner(findProfile(settings_.profile));
        applySettings();
    }

    // Weigh a known weight: log how far off the scale is, and with _calibrate
    // set a local factor that makes it right. The Gina itself is never written.
    // False when the weight gave a factor no scale has, and nothing was set.
    bool checkScale(double _knownG, bool _calibrate)
    {
        CheckRecord r;
        r.when = nowStamp();
        r.knownG = _knownG;
        r.measuredG = session_.net();
        r.countsPerKg = session_.countsPerKg();
        r.action = _calibrate ? "calibrate" : "check";
        appendLine(checksPath_, checksHeader(), formatCheck(r));

        const double err = errorPercent(r.measuredG, _knownG);
        char line[160];
        if (!_calibrate)
        {
            const bool off = std::fabs(err) > RECALIBRATE_ABOVE_PCT;
            std::snprintf(line, sizeof line, "Check: %.1f g for %.1f g, %+.2f %%%s", r.measuredG,
                          _knownG, err, off ? ": /calibrate would set it right" : ", within 0.5 %");
            say(line, off);
            return true;
        }
        const uint32_t factor = factorFor(session_.netCounts(), _knownG);
        if (factor < 5000 || factor > 100000)
        {
            say("That gives an odd factor; is the known weight what's on the scale?", true);
            return false;
        }
        settings_.countsPerKg = factor;
        applySettings();
        save();
        std::snprintf(
            line, sizeof line,
            "Calibrated: %u -> %u counts/kg, kept here (/set calibration device undoes it)",
            r.countsPerKg, factor);
        say(line);
        return true;
    }

    // The calibration screen (k in the settings, or /calibrate): first the
    // empty scale is zeroed, then a known weight goes on and its weight is
    // typed. It opens on the weight used last time.
    void openCalibrate()
    {
        overlay_ = Overlay::Calibrate;
        cal_ = View::Calibrate();
        calTyped_ = false;
        if (deviceFactorFixed_)
        {
            cal_.blocked = true;
            cal_.problem = "This scale sends its weight in grams: there is nothing to calibrate.";
            return;
        }
        if (session_.phase() == Phase::Brewing)
        {
            cal_.blocked = true;
            cal_.problem = "A brew is running. Stop it first.";
            return;
        }
        std::string log;
        if (readFile(checksPath_, log))
        {
            const double last = lastKnownWeight(log);
            if (last >= KNOWN_MIN_G && last <= KNOWN_MAX_G)
            {
                cal_.known = printGrams(last);
                if (cal_.known.size() > 2 &&
                    cal_.known.compare(cal_.known.size() - 2, 2, ".0") == 0)
                {
                    cal_.known.resize(cal_.known.size() - 2); // "209", as it would be typed
                }
            }
        }
    }

    void calibrateKey(char _c, double _now)
    {
        (void)_now;
        const bool go = _c == '\r' || _c == '\n' || _c == ' ';
        if (_c == '\x1b' || (go && (cal_.blocked || cal_.step == 2)))
        {
            overlay_ = Overlay::None;
            return;
        }
        if (cal_.blocked)
        {
            return;
        }
        if (_c == 'r' && settings_.countsPerKg > 0)
        {
            // Back to the factor the scale itself reports.
            settings_.countsPerKg = 0;
            applySettings();
            save();
            cal_.problem.clear();
            cal_.step = std::min(cal_.step, 1);
            say("The scale's own factor again: " + std::to_string(session_.countsPerKg()) +
                " counts/kg");
            return;
        }
        if (!go)
        {
            if (cal_.step == 1)
            {
                // The weight from last time is an offer: the first digit
                // typed replaces it.
                std::string text =
                    !calTyped_ && _c >= '0' && _c <= '9' ? std::string() : cal_.known;
                if (editGrams(text, _c))
                {
                    cal_.known = text;
                    calTyped_ = true;
                    cal_.problem.clear();
                }
            }
            return;
        }
        if (session_.phase() == Phase::Brewing)
        {
            cal_.problem = "A brew is running. Stop it first.";
        }
        else if (!session_.hasReading())
        {
            cal_.problem = "No reading from the scale yet.";
        }
        else if (cal_.step == 0)
        {
            session_.tare();
            runner_.reset();
            pour_.reset();
            fireworksAt_ = -1.0;
            cal_.problem.clear();
            cal_.step = 1;
        }
        else if (const double known = typedGrams(cal_.known); known <= 0.0)
        {
            cal_.problem = "Type the weight first: 10 to 2000 g.";
        }
        else if (session_.net() < 5.0)
        {
            cal_.problem = "Nothing is on the scale.";
        }
        else
        {
            cal_.before = session_.countsPerKg();
            cal_.wasG = session_.net();
            if (checkScale(known, true))
            {
                cal_.problem.clear();
                cal_.step = 2;
            }
            else
            {
                cal_.problem = "That gives an odd factor. Is that what is on the scale?";
            }
        }
    }

    // Appends a row to a CSV log, writing its header when the file is new.
    bool appendLine(const std::string &_path, const std::string &_header, const std::string &_row)
    {
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(_path).parent_path(), ec);
        const bool fresh = !std::filesystem::exists(_path);
        std::ofstream out(_path, std::ios::app);
        if (fresh)
        {
            out << _header;
        }
        out << _row;
        out.close(); // only now is it known to have been written
        return static_cast<bool>(out);
    }

    // A brew that ended properly: stop the clock, count it, keep a row of it.
    // An abandoned brew never comes through here.
    void finish(double _now)
    {
        session_.stop(_now);
        record(session_.elapsed(_now));
        message_.clear(); // the prompt says "Brew #N, done in m:ss"
    }

    // Counts a brew and keeps a row of it. _seconds < 0: its end is unknown
    // (abandoned, but all the water went in, so it counts).
    void record(double _seconds)
    {
        BrewRecord r;
        r.when = nowStamp();
        r.profile = runner_.profile() != nullptr ? runner_.profile()->name : "";
        r.doseG = session_.dose();
        r.waterG = session_.water();
        r.seconds = _seconds;
        r.pourS = pour_.pouredAt();
        if (r.pourS && settings_.pour.on())
        {
            r.onTime = onTime(*r.pourS, settings_.pour);
        }

        const bool saved = appendLine(historyPath_, historyHeader(), formatRecord(r));
        history_.push_back(r);
        stats_ = brewStats(history_, settings_.pour);
        if (!saved)
        {
            say("couldn't save the brew to " + historyPath_, true);
        }
    }

    void wake()
    {
        backlight_->set(true);
        setLink(true);
        if (needsScale() && !timerList_)
        {
            openDevices();
        }
    }

    // Live, with no scale picked before or named on the command line: there
    // is nothing to connect to until one is chosen.
    bool needsScale() const
    {
        return opts_.mode == Options::Mode::Live && wantedScale().empty();
    }

    // The scale to connect to: the one picked (the scale setting), or else
    // the one named with --address, which is how the Pi was first set up.
    const std::string &wantedScale() const
    {
        return settings_.scale.empty() ? opts_.address : settings_.scale;
    }

    // The "which scale?" screen, from an empty list.
    void openDevices()
    {
        overlay_ = Overlay::Devices;
        found_.clear();
        deviceCursor_ = 0;
        deviceScroll_ = 0.0;
    }

    // The scales to choose from: those in range, without the one in use. It
    // stays connected while the list is up, and picking it again would be
    // asking for a second connection to a scale that takes one.
    std::vector<FoundScale> pickable(double _now) const
    {
        std::vector<FoundScale> out;
        for (const FoundScale &d : found_.list(_now))
        {
            if (!(connected_ && d.id == chosenScale_))
            {
                out.push_back(d);
            }
        }
        return out;
    }

    // Space or Enter on the "which scale?" screen: connect to the one the
    // marker is on, now and from now on.
    void pickDevice(double _now)
    {
        const auto list = pickable(_now);
        if (list.empty())
        {
            return; // still looking
        }
        const FoundScale &d = list[static_cast<std::size_t>(
            std::clamp(deviceCursor_, 0, static_cast<int>(list.size()) - 1))];
        overlay_ = Overlay::None;
        if (opts_.mode != Options::Mode::Live)
        {
            say("Scale: " + d.name + " (a demo: nothing to connect to)");
            return;
        }
        settings_.scale = d.id;
        settings_.scaleName = d.name;
        save();
        say("Scale: " + d.name + ", from now on");
    }

    // Keeps the source to what the screen and the settings say: scanning
    // while the "which scale?" screen is up (and the console awake), and
    // connecting to the chosen scale whenever that changes, whether it was
    // picked there or set with /set scale.
    void followScale()
    {
        const bool scan = overlay_ == Overlay::Devices && !sleep_.asleep();
        if (scan != scanning_)
        {
            scanning_ = scan;
            source_.setScanning(scan);
        }
        // AirPods only say their battery for half a minute after their case
        // opens, so the listening goes on whatever is on the screen, and while
        // it sleeps: the scale is let go then, so the radio is free.
        const bool listen = true;
        if (listen != listening_)
        {
            listening_ = listen;
            source_.setListening(listen);
        }
        if (wantedScale() != chosenScale_)
        {
            chosenScale_ = wantedScale();
            source_.choose(chosenScale_);
        }
    }

    // Holds the Gina's connection, or lets it go to save her battery.
    void setLink(bool _active)
    {
        if (_active != linkActive_)
        {
            linkActive_ = _active;
            source_.setActive(_active);
        }
    }

    // -- the timer mode (kitchen/timers.hpp) ----------------------------------

    // Unix seconds, for the timers: as --date has it, so a demo's agree.
    double unixNow() const
    {
        // The real clock, never --date's: the timers' end times are kept in a
        // file a normal run reads too, and a countdown is a difference anyway.
        return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch())
            .count();
    }

    static std::string clockAt(double _unix)
    {
        const std::time_t t = static_cast<std::time_t>(std::llround(_unix));
        std::tm tm{};
        localtime_r(&t, &tm);
        char b[8];
        std::strftime(b, sizeof b, "%H:%M", &tm);
        return b;
    }

    // A timer that has ended is on the screen over everything but a brew.
    bool doneShowing() const
    {
        const Phase p = session_.phase();
        return !done_.empty() && p != Phase::Ready && p != Phase::Brewing;
    }

    // An arrow moved the list from _was: the snow on it is shaken off, and
    // at New Year a rocket goes up.
    void listMoved(int _was, double _now)
    {
        if (sizeStillSince_ >= 0.0)
        {
            shakenIndex_ = _was;
            shakenStoodS_ = _now - sizeStillSince_;
            shakenAt_ = _now;
        }
        sizeStillSince_ = -1.0;
        picked(_now);
    }

    // The top: WHAT'S ON?, its marker on _index.
    void openActivities(int _index)
    {
        sizeStillSince_ = -1.0; // another list: no snow on it yet
        shakenIndex_ = -1;
        choosingActivity_ = true;
        scale_ = false;
        timerList_ = false;
        bakingList_ = false;
        musicList_ = false;
        sourdough_ = false;
        pizza_ = false;
        choosing_ = false;
        choosingMode_ = false;
        card_ = -1;
        activityIndex_ = _index;
        activityScroll_ = _index;
    }

    void openTimers()
    {
        sizeStillSince_ = -1.0;
        shakenIndex_ = -1;
        choosingActivity_ = false;
        choosing_ = false;
        choosingMode_ = false;
        card_ = -1;
        bakingList_ = false;
        musicList_ = false;
        sourdough_ = false;
        pizza_ = false;
        scale_ = false;
        timerList_ = true;
        // On NEW TIMER: the running ones are above, the recents and steps below.
        timerIndex_ = newSlot();
        timerScroll_ = timerIndex_;
    }

    // Baking's recipes, the marker on _index: BAKING_SOURDOUGH or BAKING_PIZZA.
    void openBaking(int _index)
    {
        sizeStillSince_ = -1.0;
        shakenIndex_ = -1;
        choosingActivity_ = false;
        timerList_ = false;
        sourdough_ = false;
        pizza_ = false;
        choosing_ = false;
        choosingMode_ = false;
        card_ = -1;
        musicList_ = false;
        scale_ = false;
        bakingList_ = true;
        phoneLevel_ = 0;
        bakingIndex_ = std::clamp(_index, 0, BAKING_RECIPES - 1);
        bakingScroll_ = bakingIndex_;
        saveActivity("baking");
    }

    // DOUGHS, inside WHAT ARE WE BAKING?: the iPhone app's doughs, asked for
    // at once and then while it is up (checkDoughs()).
    void openDoughs()
    {
        sizeStillSince_ = -1.0;
        shakenIndex_ = -1;
        phoneLevel_ = 1;
        phoneIndex_ = 0;
        phoneScroll_ = 0.0;
        askDoughs_.change(false);
    }

    // MUSIC: the Sonos favorites and playlists, asked of the speakers each
    // time it opens.
    void openMusic()
    {
        sizeStillSince_ = -1.0;
        shakenIndex_ = -1;
        choosingActivity_ = false;
        timerList_ = false;
        bakingList_ = false;
        sourdough_ = false;
        pizza_ = false;
        choosing_ = false;
        choosingMode_ = false;
        card_ = -1;
        scale_ = false;
        musicList_ = true;
        musicScroll_ = musicIndex_;
        saveActivity("music");
        music({"list"});
    }

    // SCALE: the weight of the scale in use, and nothing made of it: the
    // session only weighs while it is up (follow() keeps that so).
    void openScale()
    {
        sizeStillSince_ = -1.0;
        shakenIndex_ = -1;
        choosingActivity_ = false;
        timerList_ = false;
        bakingList_ = false;
        musicList_ = false;
        sourdough_ = false;
        pizza_ = false;
        choosing_ = false;
        choosingMode_ = false;
        card_ = -1;
        scale_ = true;
        weigh(); // at once, before another reading comes
        saveActivity("scale");
    }

    // SCALE takes the scale: the session just weighs. A brew it lets go of
    // (a finished one, a locked dose) takes the console's share with it, as
    // tare() does: the profile's steps, the pour's time and the fireworks.
    // Kept, they would be the next brew's: a profile already at its last
    // step, the last pour's time in the history.
    void weigh()
    {
        if (session_.weigh())
        {
            runner_.reset();
            pour_.reset();
            fireworksAt_ = -1.0;
        }
    }

    // SOURDOUGH, with the cursor where the bake is.
    void openSourdough()
    {
        sizeStillSince_ = -1.0;
        shakenIndex_ = -1;
        choosingActivity_ = false;
        timerList_ = false;
        bakingList_ = false;
        musicList_ = false;
        pizza_ = false;
        choosing_ = false;
        choosingMode_ = false;
        card_ = -1;
        scale_ = false;
        sourdough_ = true;
        bakingIndex_ = BAKING_SOURDOUGH; // WHAT ARE WE BAKING? opens on it next
        if (kitchen::expireBake(bake_, kitchen::bakeTimer(timers_.all()).has_value(), unixNow()))
        {
            saveBake(); // forgotten in the fridge: the next bake starts on FLOUR
        }
        doughIndex_ = doughCursor();
        doughScroll_ = doughIndex_;
        saveActivity("sourdough");
    }

    // On the bake's running step; else on the step it waits for; else, with
    // no bake under way, on FLOUR.
    int doughCursor() const
    {
        const std::optional<std::size_t> running = kitchen::bakeTimer(timers_.all());
        if (running)
        {
            if (const auto step = kitchen::bakeStepOf(timers_.all()[*running].step))
            {
                return 2 + static_cast<int>(*step);
            }
        }
        return bake_.next ? 2 + static_cast<int>(*bake_.next) : 0;
    }

    // Up and down choose; left and right change the flour or the water.
    void doughArrow(textkit::ArrowKey _arrow, double _now)
    {
        const bool sideways =
            _arrow == textkit::ArrowKey::LEFT || _arrow == textkit::ArrowKey::RIGHT;
        if (!sideways)
        {
            const int was = doughIndex_;
            doughIndex_ = std::clamp(doughIndex_ + (_arrow == textkit::ArrowKey::UP ? -1 : 1), 0,
                                     1 + kitchen::BAKE_STEPS);
            if (doughIndex_ != was)
            {
                listMoved(was, _now);
            }
            return;
        }
        const int dir = _arrow == textkit::ArrowKey::RIGHT ? 1 : -1;
        if (doughIndex_ == 0)
        {
            bake_.flourG = kitchen::adjustFlour(bake_.flourG, dir);
        }
        else if (doughIndex_ == 1)
        {
            bake_.waterPct = kitchen::adjustWater(bake_.waterPct, dir);
        }
        else
        {
            return;
        }
        saveBake();
    }

    // Enter, Space or a tap on SOURDOUGH: the line to type the flour or the
    // water in, or a step.
    void doughGate(double _now)
    {
        if (doughIndex_ < 2)
        {
            commandActive_ = true;
            command_ = doughIndex_ == 0 ? "/flour " : "/water ";
        }
        else
        {
            stepGate(static_cast<kitchen::BakeStep>(doughIndex_ - 2), _now);
        }
    }

    // One step at a time: starting any step replaces the bake's running
    // timer, so a step skipped ends there and its alarm never rings under
    // the next. COLD RETARD ends the bake, and its fold with it: a fridge
    // doesn't ring. The cursor stays on the step started.
    void stepGate(kitchen::BakeStep _step, double _now)
    {
        if (_now - actedAt_ < DOUBLE_PRESS_S) // one Enter pressed twice
        {
            return;
        }
        const double wall = unixNow();
        const std::optional<std::size_t> running = kitchen::bakeTimer(timers_.all());
        if (kitchen::expireBake(bake_, running.has_value(), wall))
        {
            saveBake();
        }
        if (_step == kitchen::BakeStep::ColdRetard)
        {
            if (running)
            {
                trace(_now, "timer stopped for the cold retard: " + timers_.all()[*running].step);
                timers_.stop(*running);
                saveTimers();
            }
            kitchen::endBake(bake_);
            saveBake();
            doughIndex_ = 0;
            actedAt_ = _now;
            trace(_now, "the bake is done (COLD RETARD)");
            say("into the fridge: the bake is done", false, true);
            return;
        }
        if (!running && timers_.all().size() >= kitchen::Timers::MAX)
        {
            say("three timers are running: stop one first", true, true);
            return;
        }
        if (running)
        {
            trace(_now, "timer replaced: " + timers_.all()[*running].step);
            timers_.stop(*running);
        }
        const std::string title = kitchen::startStep(bake_, _step, wall);
        startTimer(title, kitchen::stepMinutes(_step), _now, false);
        saveBake();
        actedAt_ = _now;
    }

    // Backspace on SOURDOUGH, on the running step: its timer goes, and a
    // fold removed isn't counted (removeRunning, as on TIMERS).
    void removeStep(double _now)
    {
        if (_now - actedAt_ < DOUBLE_PRESS_S || doughIndex_ < 2) // a held key repeats
        {
            return;
        }
        const auto step = static_cast<kitchen::BakeStep>(doughIndex_ - 2);
        const std::optional<std::size_t> running = kitchen::bakeTimer(timers_.all());
        if (!running || kitchen::bakeStepOf(timers_.all()[*running].step) != step)
        {
            return;
        }
        removeRunning(*running, _now);
    }

    // A key, an arrow or a tap puts the front done screen away. A bake
    // step's opens SOURDOUGH on the step after it, whatever was open: the
    // next fold is one press away, with dough on the hands.
    // A second press in the next moment doesn't start that step (DOUBLE_PRESS_S).
    void putAwayDone(double _now)
    {
        const bool step = kitchen::bakeStepOf(done_.front().step).has_value();
        done_.pop_front();
        if (step)
        {
            openSourdough();
            actedAt_ = _now;
        }
    }

    void saveBake()
    {
        writeText(bakePath_, kitchen::formatBake(bake_));
    }

    // PIZZA: the dough ball calculator, its cursor on BALLS.
    void openPizza()
    {
        sizeStillSince_ = -1.0;
        shakenIndex_ = -1;
        choosingActivity_ = false;
        timerList_ = false;
        bakingList_ = false;
        musicList_ = false;
        sourdough_ = false;
        choosing_ = false;
        choosingMode_ = false;
        card_ = -1;
        scale_ = false;
        pizza_ = true;
        bakingIndex_ = BAKING_PIZZA; // WHAT ARE WE BAKING? opens on it next
        pizzaIndex_ = 0;
        pizzaScroll_ = 0.0;
        saveActivity("pizza");
    }

    // Up and down choose a line; left and right change it, and the recipe
    // with it. Nothing else does: Enter, Space and a tap leave PIZZA alone.
    void pizzaArrow(textkit::ArrowKey _arrow, double _now)
    {
        if (_arrow == textkit::ArrowKey::UP || _arrow == textkit::ArrowKey::DOWN)
        {
            const int was = pizzaIndex_;
            const int lines = static_cast<int>(kitchen::pizzaLines(pizzaDough_).size());
            pizzaIndex_ =
                std::clamp(pizzaIndex_ + (_arrow == textkit::ArrowKey::UP ? -1 : 1), 0, lines - 1);
            if (pizzaIndex_ != was)
            {
                listMoved(was, _now);
            }
            return;
        }
        const std::string was = kitchen::formatPizza(pizzaDough_);
        kitchen::adjustPizza(pizzaDough_, pizzaIndex_, _arrow == textkit::ArrowKey::RIGHT ? 1 : -1);
        if (kitchen::formatPizza(pizzaDough_) != was) // at an end of its range: nothing to keep
        {
            savePizza();
        }
    }

    void savePizza()
    {
        writeText(pizzaPath_, kitchen::formatPizza(pizzaDough_));
    }

    kitchen::TimerSlot slotNow() const
    {
        return kitchen::timerSlot(static_cast<std::size_t>(std::max(0, timerIndex_)),
                                  timers_.all().size(), recents_.size(), watch_.has_value());
    }

    int lastTimerIndex() const
    {
        return static_cast<int>(kitchen::timerListSize(timers_.all().size(), recents_.size(),
                                                       watch_.has_value())) -
               1;
    }

    // Where NEW TIMER is: under the stopwatch, if one runs, and the timers.
    int newSlot() const
    {
        return (watch_ ? 1 : 0) + static_cast<int>(timers_.all().size());
    }

    // The first recent one: under NEW TIMER, and STOPWATCH when none runs.
    int firstRecentSlot() const
    {
        return newSlot() + 1 + (watch_ ? 0 : 1);
    }

    // Enter, Space or a tap on the top list or the timer list. False when
    // neither is up.
    bool timerGate(double _now)
    {
        if (overlay_ != Overlay::None)
        {
            return false;
        }
        if (scale_)
        {
            tare(); // the one button a kitchen scale has
            return true;
        }
        if (choosingActivity_)
        {
            if (activityIndex_ == 1)
            {
                openTimers();
                saveActivity("timer");
            }
            else if (activityIndex_ == 2)
            {
                openBaking(bakingIndex_); // on the recipe it was on last
            }
            else if (activityIndex_ == 3)
            {
                openMusic();
            }
            else if (activityIndex_ == 4)
            {
                openScale();
                if (needsScale())
                {
                    openDevices();
                }
            }
            else
            {
                chooseSize();
                saveActivity("coffee");
                if (needsScale())
                {
                    openDevices();
                }
            }
            return true;
        }
        if (bakingList_ && phoneLevel_ == 2)
        {
            // A dough's own screen: the next one, round and round. The touch
            // screen has no arrows.
            const int count = static_cast<int>(phoneDoughs_.all.size());
            phoneIndex_ = count > 0 ? (phoneIndex_ + 1) % count : 0;
            phoneScroll_ = phoneIndex_;
            return true;
        }
        if (bakingList_ && phoneLevel_ == 1)
        {
            if (!phoneDoughs_.all.empty())
            {
                phoneLevel_ = 2;
                phoneScroll_ = phoneIndex_;
            }
            return true;
        }
        if (bakingList_)
        {
            if (bakingIndex_ == BAKING_DOUGHS)
            {
                openDoughs();
            }
            else if (bakingIndex_ == BAKING_PIZZA)
            {
                openPizza();
            }
            else
            {
                openSourdough();
            }
            return true;
        }
        if (pizza_)
        {
            return true; // nothing to confirm: a tap changes no recipe, and isn't coffee's
        }
        if (musicList_)
        {
            // The chosen one, by its number and the name it showed with, so
            // the script plays that or nothing; STOP; or, with no list, the
            // speakers asked again.
            const int n = static_cast<int>(favorites_.size());
            if (n == 0)
            {
                if (!musicLooking_)
                {
                    music({"list"});
                }
            }
            else if (musicIndex_ >= n)
            {
                music({"stop"});
            }
            else
            {
                music(kitchen::playListed(musicIndex_ + 1,
                                          favorites_[static_cast<std::size_t>(musicIndex_)]));
            }
            return true;
        }
        if (sourdough_)
        {
            doughGate(_now);
            return true;
        }
        if (!timerList_)
        {
            return false;
        }
        // A second Enter or tap right after a stop would stop the timer that
        // moved up under the cursor; right after a start, the one just made.
        if (_now - actedAt_ < DOUBLE_PRESS_S)
        {
            return true;
        }
        const kitchen::TimerSlot at = slotNow();
        if (at.kind == kitchen::TimerSlot::Running)
        {
            removeRunning(at.i, _now);
            return true;
        }
        if (at.kind == kitchen::TimerSlot::Watch)
        {
            stopWatch(_now);
            return true;
        }
        if (at.kind == kitchen::TimerSlot::StartWatch)
        {
            commandActive_ = true; // its name, then Enter
            command_ = "/stopwatch ";
            return true;
        }
        if (at.kind == kitchen::TimerSlot::New)
        {
            if (timers_.all().size() >= kitchen::Timers::MAX)
            {
                say("three timers are running: stop one first", true, true);
                return true;
            }
            // Its time is set; the line to type its name opens with it, and
            // with "mute" if m made it a muted one.
            commandActive_ = true;
            command_ = "/timer " + std::to_string(newMinutes_) + (newMuted_ ? " mute " : " ");
            return true;
        }
        if (at.kind == kitchen::TimerSlot::Recent)
        {
            const kitchen::RecentTimer r = recents_[at.i];
            startTimer(r.title, r.minutes, _now, true, r.message, r.voice, r.muted);
        }
        return true;
    }

    void timerArrow(textkit::ArrowKey _a)
    {
        if (_a == textkit::ArrowKey::LEFT || _a == textkit::ArrowKey::RIGHT)
        {
            const kitchen::TimerSlot at = slotNow();
            const int dir = _a == textkit::ArrowKey::RIGHT ? 1 : -1;
            if (at.kind == kitchen::TimerSlot::New)
            {
                newMinutes_ = kitchen::adjustMinutes(newMinutes_, dir);
            }
            return;
        }
        const int step = _a == textkit::ArrowKey::UP ? -1 : 1;
        timerIndex_ = std::clamp(timerIndex_ + step, 0, std::max(0, lastTimerIndex()));
    }

    // A running timer has no pause: stopping one takes it off the list.
    void removeRunning(std::size_t _i, double _now)
    {
        const std::string step = timers_.all()[_i].step;
        timers_.stop(_i);
        saveTimers();
        if (const auto bakeStep = kitchen::bakeStepOf(step))
        {
            // A bake's timer, here or on SOURDOUGH: a fold removed isn't counted.
            kitchen::stepRemoved(bake_, *bakeStep, unixNow());
            saveBake();
        }
        actedAt_ = _now;
        trace(_now, "timer stopped: " + step);
        say(step + " removed", false, true);
        timerIndex_ = std::min(timerIndex_, lastTimerIndex());
    }

    // Backspace on the timer list: a running timer or a recent one goes.
    // The steps and NEW TIMER always stay.
    void removeTimerItem(double _now)
    {
        if (_now - actedAt_ < DOUBLE_PRESS_S) // a held key repeats
        {
            return;
        }
        const kitchen::TimerSlot at = slotNow();
        if (at.kind == kitchen::TimerSlot::Running)
        {
            removeRunning(at.i, _now);
        }
        else if (at.kind == kitchen::TimerSlot::Watch)
        {
            stopWatch(_now);
        }
        else if (at.kind == kitchen::TimerSlot::Recent)
        {
            const std::string title = recents_[at.i].title;
            recents_.erase(recents_.begin() + static_cast<std::ptrdiff_t>(at.i));
            saveRecents();
            actedAt_ = _now;
            trace(_now, "recent timer removed: " + title);
            say(title + " removed", false, true);
            timerIndex_ = std::min(timerIndex_, lastTimerIndex());
        }
    }

    void startWatch(const std::string &_name, double _now)
    {
        if (watch_)
        {
            say("a stopwatch is running: " + watch_->name, true, true);
            return;
        }
        watch_ = kitchen::Stopwatch{_name, unixNow()};
        saveWatch();
        trace(_now, "stopwatch started: " + _name);
        say(_name + " started: counting up", false, true);
        if (timerList_)
        {
            // Martin: the new one is the focus. At the top; a second Enter
            // right away doesn't stop it (DOUBLE_PRESS_S).
            timerIndex_ = 0;
            actedAt_ = _now;
        }
    }

    // Stopped: its total on the screen and, quietly, on the phone, the
    // record of the bake. Then it's gone.
    void stopWatch(double _now)
    {
        if (!watch_)
        {
            return;
        }
        const double now = unixNow();
        const kitchen::Stopwatch w = *watch_;
        const int minutes = static_cast<int>(std::max(0.0, now - w.startedAt) / 60.0);
        watch_.reset();
        saveWatch();
        actedAt_ = _now;
        trace(_now, "stopwatch stopped: " + w.name + " after " +
                        kitchen::formatElapsed(now - w.startedAt));
        say(w.name + ": " + kitchen::formatLength(minutes) + " (" +
                kitchen::formatElapsed(now - w.startedAt) + ")",
            false, true);
        if (!settings_.ntfy.empty())
        {
            sendPush(kitchen::ntfyStopwatch(opts_.ntfyServer, settings_.ntfy, w, now,
                                            clockAt(w.startedAt)));
        }
        if (timerList_)
        {
            timerIndex_ = newSlot();
        }
    }

    void saveWatch()
    {
        writeText(watchPath_, kitchen::formatStopwatch(watch_ ? &*watch_ : nullptr));
    }

    // _title by value: it may be a recent's, and the recents change below.
    // _recent: false for a bake's step, which has SOURDOUGH for a home and
    // would push OVEN and the pizza out of the recents. _message: said
    // instead of "<title> is done"; _voice: the dk or en asked for; _muted:
    // the speakers stay silent when it ends, the phone alone is told.
    bool startTimer(std::string _title, int _minutes, double _now, bool _recent = true,
                    std::string _message = "", std::optional<kitchen::Voice> _voice = std::nullopt,
                    bool _muted = false)
    {
        std::size_t at = 0;
        if (timers_.start(_title, _minutes * 60, unixNow(), &at, _message, _voice, _muted) ==
            kitchen::TimerStart::Full)
        {
            say("three timers are running: stop one first", true, true);
            return false;
        }
        if (timerList_)
        {
            // Martin: "when we create a new timer let that be the new focus",
            // wherever soonest-first put it. A second Enter right away
            // doesn't remove it (DOUBLE_PRESS_S).
            timerIndex_ = (watch_ ? 1 : 0) + static_cast<int>(at);
            actedAt_ = _now;
        }
        saveTimers();
        if (_recent)
        {
            recents_ = kitchen::addRecent(recents_, {_title, _minutes, _message, _voice, _muted});
            saveRecents();
        }
        if (!settings_.ntfy.empty())
        {
            const kitchen::Timer t{_title,   _minutes * 60, unixNow() + _minutes * 60.0,
                                   _message, _voice,        _muted};
            sendPush(kitchen::ntfyStarted(opts_.ntfyServer, settings_.ntfy, t, clockAt(t.endsAt)));
        }
        trace(_now, "timer started: " + _title + (_muted ? " (muted)" : ""));
        newMuted_ = false; // the next new one rings, unless m says otherwise
        if (_muted)
        {
            // Martin: "timers that are muted, e.g. do not play a sound, but
            // only notify via ntfy". With no topic set there is no phone
            // to tell: said now, as a problem, while it can be put right.
            const bool phone = !settings_.ntfy.empty();
            say(_title + " started: " + kitchen::formatLength(_minutes) +
                    (phone ? " \xC2\xB7 muted: only the phone is told"
                           : " \xC2\xB7 muted, and no phone is set: /set ntfy <topic>"),
                !phone, true);
            return true;
        }
        // Which voice it will get, where a voice will say it: the guess can
        // be seen, and put right with dk or en, before it rings.
        const std::string voice = settings_.sonos.empty()
                                      ? ""
                                      : " · " + kitchen::voiceName(kitchen::alarmVoice(
                                                    _title, _message, _voice, defaultVoice()));
        say(_title + " started: " + kitchen::formatLength(_minutes) + voice, false, true);
        return true;
    }

    kitchen::Voice defaultVoice() const
    {
        return kitchen::parseVoice(settings_.voice).value_or(kitchen::Voice::English);
    }

    // Once a second: what a phone has asked for, oldest first. Each is read
    // once and gone, taken or not. The screen stays as it is, asleep or on a
    // recipe; the timer shows in the top bar.
    void checkInbox(double _now)
    {
        constexpr std::size_t MAX_FILES = 20;
        if (inboxAt_ >= 0.0 && _now - inboxAt_ < 1.0)
        {
            return;
        }
        inboxAt_ = _now;
        std::error_code ec;
        std::vector<std::string> files;
        for (std::filesystem::directory_iterator it(inboxPath_, ec), end; !ec && it != end;
             it.increment(ec))
        {
            // Still being written: ".new" until it is whole.
            if (it->path().extension() == ".ask")
            {
                files.push_back(it->path().string());
            }
        }
        std::sort(files.begin(), files.end()); // named by when they came
        files.resize(std::min(files.size(), MAX_FILES));
        for (const std::string &file : files)
        {
            std::string text;
            const bool read = readFile(file, text);
            if (!std::filesystem::remove(file, ec))
            {
                continue; // one that stays would be done again each second
            }
            const auto r = read ? kitchen::parsePhoneRequest(text, unixNow()) : std::nullopt;
            if (!r)
            {
                trace(_now, "a phone's request was turned away");
            }
            else if (r->kind == kitchen::PhoneRequest::Start)
            {
                startFromPhone(*r, _now);
            }
            else if (r->kind == kitchen::PhoneRequest::Stop)
            {
                stopFromPhone(*r, _now);
            }
            else if (const auto i = kitchen::timerMeant(timers_.all(), *r))
            {
                const bool muted = r->kind == kitchen::PhoneRequest::Mute;
                timers_.mute(*i, muted);
                saveTimers();
                trace(_now,
                      std::string(muted ? "muted" : "unmuted") + " from the phone: " + r->title);
                say(r->title + (muted ? " muted" : " unmuted") + " from the phone", false, true);
            }
        }
    }

    // Already counting on the phone, so it keeps the end it has there. Not
    // among the recents here, and no push to the phone that sent it.
    void startFromPhone(const kitchen::PhoneRequest &_r, double _now)
    {
        if (kitchen::timerMeant(timers_.all(), _r))
        {
            return; // asked twice, when the first answer got lost
        }
        const kitchen::TimerSlot was = slotNow();
        std::size_t at = 0;
        if (timers_.start(_r.title, _r.lengthS, _r.endsAt - _r.lengthS, &at) ==
            kitchen::TimerStart::Full)
        {
            say(_r.title + " from the phone: no room, three timers are running", true, true);
            return;
        }
        // The cursor stays on what it was on.
        if (was.kind != kitchen::TimerSlot::Watch &&
            (was.kind != kitchen::TimerSlot::Running || was.i >= at))
        {
            ++timerIndex_;
        }
        saveTimers();
        trace(_now, "timer started from the phone: " + _r.title);
        say(_r.title + " from the phone: " + kitchen::formatLength(_r.lengthS / 60), false, true);
    }

    void stopFromPhone(const kitchen::PhoneRequest &_r, double _now)
    {
        const auto i = kitchen::timerMeant(timers_.all(), _r);
        if (!i)
        {
            return;
        }
        const kitchen::TimerSlot was = slotNow();
        timers_.stop(*i);
        if (was.kind == kitchen::TimerSlot::Running && was.i == *i)
        {
            timerIndex_ = newSlot(); // never onto another running timer
        }
        else if (was.kind != kitchen::TimerSlot::Watch &&
                 (was.kind != kitchen::TimerSlot::Running || was.i > *i))
        {
            --timerIndex_;
        }
        saveTimers();
        trace(_now, "timer stopped from the phone: " + _r.title);
        say(_r.title + " removed from the phone", false, true);
    }

    // Once a frame: the timers that have ended. Each is shown, pushed to the
    // phone and taken off the file; the screen wakes for them, the scale
    // doesn't (a key brings it back).
    void checkTimers(double _now)
    {
        reapPushes();
        reapMusic();
        const bool late = !timersChecked_; // ended while the console was off
        timersChecked_ = true;
        const kitchen::TimerSlot was = slotNow();
        const std::vector<kitchen::Timer> ended = timers_.due(unixNow());
        if (ended.empty())
        {
            return;
        }
        for (const kitchen::Timer &t : ended)
        {
            if (kitchen::isBread(t.step))
            {
                coldWatch_.rang(_now - (unixNow() - t.endsAt));
            }
            if (const auto step = kitchen::bakeStepOf(t.step))
            {
                // The bake moves on: the cursor waits on the next step.
                kitchen::stepEnded(bake_, *step, t.endsAt);
                saveBake();
                if (sourdough_)
                {
                    doughIndex_ = 2 + static_cast<int>(kitchen::stepAfter(*step));
                }
            }
            done_.push_back({t.step, t.lengthS, t.endsAt, late, t.message, t.voice, t.muted});
            trace(_now, "timer done: " + t.step + (late ? " (while the console was off)" : ""));
            pushDone(done_.back());
        }
        saveTimers();
        // due() takes the soonest, the top of the list: everything under them
        // moved up. A cursor on one that ended goes below the running ones,
        // never onto another running timer, where Enter would stop it.
        const int k = static_cast<int>(ended.size());
        if (was.kind == kitchen::TimerSlot::Running && static_cast<int>(was.i) < k)
        {
            timerIndex_ = newSlot();
        }
        else if (was.kind != kitchen::TimerSlot::Watch) // the stopwatch is above them
        {
            timerIndex_ -= k;
        }
        timerIndex_ = std::clamp(timerIndex_, 0, std::max(0, lastTimerIndex()));
        timerScroll_ = std::max(0.0, timerScroll_ - k);
        overlay_ = Overlay::None;
        commandActive_ = false;
        command_.clear();
        if (catch_.on())
        {
            catch_.stop();
        }
        activity_.input(_now);
        if (sleep_.asleep() || sleep_.saving())
        {
            trace(_now, "woken by a timer");
            sleep_.wake(_now);
            backlight_->set(true);
        }
    }

    std::string saverTimersLine() const
    {
        std::string line =
            kitchen::timerBar(watch_ ? &*watch_ : nullptr, timers_.all(), unixNow(), 60);
        for (const kitchen::TimerDone &d : done_)
        {
            line += (line.empty() ? "" : " \xC2\xB7 ") + d.step + " done " + clockAt(d.endedAt);
        }
        return line;
    }

    void pushDone(const kitchen::TimerDone &_d)
    {
        if (!settings_.ntfy.empty())
        {
            Push p;
            p.push = kitchen::ntfyDone(opts_.ntfyServer, settings_.ntfy, _d,
                                       clockAt(_d.endedAt - _d.lengthS));
            p.step = _d.step;
            p.endedAt = _d.endedAt;
            p.alarm = true;
            sendPush(std::move(p));
        }
        if (_d.muted)
        {
            trace(now_, "chime not asked: " + _d.step + " is muted");
            return;
        }
        const kitchen::Voice v = kitchen::alarmVoice(_d.step, _d.message, _d.voice, defaultVoice());
        chime(kitchen::alarmSentence(_d.step, _d.message, v), v);
    }

    // Martin: "press m when you start a new timer, which would indicate
    // visaully that you're creating a muted/unmuted timer, and the resulting
    // text comamnd would then reflect that", and "if you change your mind,
    // you can then press m to mute/unmute ongoing timers". m on the timer
    // list: on NEW TIMER, whether the next one is muted; on a running timer
    // or a recent one, whether that one is.
    void muteTimerItem(double _now)
    {
        const kitchen::TimerSlot at =
            kitchen::timerSlot(static_cast<std::size_t>(std::max(0, timerIndex_)),
                               timers_.all().size(), recents_.size(), watch_.has_value());
        const bool phone = !settings_.ntfy.empty();
        const auto told = [&](bool _muted)
        {
            return !_muted ? std::string(settings_.sonos.empty() ? "unmuted"
                                                                 : "unmuted: the speakers ring")
                   : phone ? std::string("muted: only the phone is told")
                           : std::string("muted, and no phone is set: /set ntfy <topic>");
        };
        if (at.kind == kitchen::TimerSlot::New)
        {
            newMuted_ = !newMuted_;
            say("the new timer is " + told(newMuted_), newMuted_ && !phone, true);
        }
        else if (at.kind == kitchen::TimerSlot::Running)
        {
            const kitchen::Timer t = timers_.all()[at.i];
            const bool muted = !t.muted;
            timers_.mute(at.i, muted);
            saveTimers();
            // The recent one it was started from is as this one is now.
            for (kitchen::RecentTimer &r : recents_)
            {
                if (r.title == t.step && r.minutes * 60 == t.lengthS)
                {
                    r.muted = muted;
                }
            }
            saveRecents();
            trace(_now, "timer " + std::string(muted ? "muted: " : "unmuted: ") + t.step);
            say(t.step + " " + told(muted), muted && !phone, true);
        }
        else if (at.kind == kitchen::TimerSlot::Recent)
        {
            kitchen::RecentTimer &r = recents_[at.i];
            r.muted = !r.muted;
            saveRecents();
            say(r.title + " " + told(r.muted), r.muted && !phone, true);
        }
    }

    // The speakers' alarm, by tools/sonos_chime.py, not waited for either;
    // after the sound a voice, _v, says _say: which timer it is, or its
    // message.
    bool chime(const std::string &_say, kitchen::Voice _v)
    {
        if (settings_.sonos.empty())
        {
            return false;
        }
        std::string error;
        // "--say=..." as one: a title may start with "-h", which as an argument
        // of its own the script would take for its help, and lose the alarm.
        const pid_t pid = spawnQuiet({opts_.chimeCommand, "--speakers", settings_.sonos,
                                      "--say=" + _say, "--voice=" + kitchen::voiceCode(_v)},
                                     error);
        if (pid <= 0)
        {
            trace(now_, "chime: couldn't run " + opts_.chimeCommand + ": " + error);
            say("the speakers didn't chime: no " + opts_.chimeCommand, true, true);
            return false;
        }
        chimes_.push_back(pid);
        trace(now_, "chime asked: " + settings_.sonos);
        return true;
    }

    // A program of its own, its input and output nowhere; 0 if it can't start.
    // Each argument is its own, so nothing in them reaches a shell.
    static pid_t spawnQuiet(std::vector<std::string> _args, std::string &_error)
    {
        std::vector<char *> argv;
        for (std::string &a : _args)
        {
            argv.push_back(a.data());
        }
        argv.push_back(nullptr);
        posix_spawn_file_actions_t fa;
        posix_spawn_file_actions_init(&fa);
        posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
        posix_spawn_file_actions_addopen(&fa, 1, "/dev/null", O_WRONLY, 0);
        posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
        pid_t pid = 0;
        const int err = posix_spawnp(&pid, argv[0], &fa, nullptr, argv.data(), environ);
        posix_spawn_file_actions_destroy(&fa);
        if (err != 0)
        {
            _error = std::strerror(err);
            return 0;
        }
        return pid;
    }

    // A run of tools/sonos_music.py, for MUSIC.
    struct MusicRun
    {
        pid_t pid = 0;
        int fd = -1;     // its stdout, never blocking
        std::string out; // what it has said so far
        bool list = false;
        int serial = 0;      // a list's: only the newest one's answer counts
        bool volume = false; // louder or quieter: the next one waits for it
    };

    // As spawnQuiet, but what it prints comes back on _fd, which never
    // blocks: read a little each frame, so a long answer can't fill the pipe
    // and stop the program.
    static pid_t spawnReading(std::vector<std::string> _args, int &_fd, std::string &_error)
    {
        int ends[2];
        if (pipe(ends) != 0)
        {
            _error = std::strerror(errno);
            return 0;
        }
        std::vector<char *> argv;
        for (std::string &a : _args)
        {
            argv.push_back(a.data());
        }
        argv.push_back(nullptr);
        posix_spawn_file_actions_t fa;
        posix_spawn_file_actions_init(&fa);
        posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
        posix_spawn_file_actions_adddup2(&fa, ends[1], 1);
        posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
        posix_spawn_file_actions_addclose(&fa, ends[0]);
        posix_spawn_file_actions_addclose(&fa, ends[1]);
        pid_t pid = 0;
        const int err = posix_spawnp(&pid, argv[0], &fa, nullptr, argv.data(), environ);
        posix_spawn_file_actions_destroy(&fa);
        close(ends[1]);
        if (err != 0)
        {
            close(ends[0]);
            _error = std::strerror(err);
            return 0;
        }
        fcntl(ends[0], F_SETFL, fcntl(ends[0], F_GETFL) | O_NONBLOCK);
        fcntl(ends[0], F_SETFD, FD_CLOEXEC);
        _fd = ends[0];
        return pid;
    }

    // tools/sonos_music.py, not waited for: what it says is read as it
    // comes and shown when it ends (reapMusic). _args as kitchen::musicArgs
    // or kitchen::playListed make them: options, what, and its words, which
    // go after "--", so none is taken for an option.
    bool music(std::vector<std::string> _args, bool _volume = false)
    {
        const bool list = !_args.empty() && _args[0] == "list";
        if (settings_.sonos.empty())
        {
            const std::string why = "name the speakers first: /set sonos Kitchen, Living Room";
            say(why + " (or all)", true, true);
            if (list)
            {
                musicProblem_ = why;
            }
            return false;
        }
        const auto what = std::find_if(_args.begin(), _args.end(), [](const std::string &_a)
                                       { return _a.compare(0, 2, "--") != 0; });
        const std::string asked = what == _args.end() ? "" : *what;
        if (what != _args.end() && what + 1 != _args.end())
        {
            _args.insert(what + 1, "--");
        }
        std::vector<std::string> argv = {opts_.musicCommand, "--speakers", settings_.sonos};
        argv.insert(argv.end(), _args.begin(), _args.end());
        std::string error;
        int fd = -1;
        const pid_t pid = spawnReading(std::move(argv), fd, error);
        if (pid <= 0)
        {
            trace(now_, "music: couldn't run " + opts_.musicCommand + ": " + error);
            say("no music: couldn't run " + opts_.musicCommand, true, true);
            if (list)
            {
                musicProblem_ = "couldn't run " + opts_.musicCommand;
            }
            return false;
        }
        musicRuns_.push_back({pid, fd, "", list, list ? ++listsAsked_ : 0, _volume});
        if (list)
        {
            musicLooking_ = true;
            musicProblem_.clear();
        }
        trace(now_, "music asked: " + asked);
        return true;
    }

    // Left or Right on MUSIC, or /music louder: said at once, and run one
    // at a time (kitchen::VolumeSteps), so a held arrow can't turn the
    // speakers to full.
    void volumePress(int _dir)
    {
        const std::vector<std::string> now = volume_.press(_dir);
        say(_dir > 0 ? "louder\xE2\x80\xA6" : "quieter\xE2\x80\xA6", false, true);
        if (!now.empty() && !music(now, true))
        {
            volume_.reset();
        }
    }

    // What a script has said on _fd since the last frame. Past a megabyte
    // it's read and dropped: the script is never left waiting on a full
    // pipe.
    static void readSome(int _fd, std::string &_out)
    {
        char buf[4096];
        for (;;)
        {
            const ssize_t n = read(_fd, buf, sizeof buf);
            if (n <= 0)
            {
                return; // the end, or nothing more for now
            }
            if (_out.size() < (1u << 20))
            {
                _out.append(buf, static_cast<std::size_t>(n));
            }
        }
    }

    static void drainMusic(MusicRun &_r)
    {
        readSome(_r.fd, _r.out);
    }

    // Once a frame: the music runs read, and the ended ones answered. A
    // list becomes MUSIC's; the others say their line.
    void reapMusic()
    {
        bool volumeEnded = false;
        for (auto it = musicRuns_.begin(); it != musicRuns_.end();)
        {
            drainMusic(*it);
            int status = 0;
            const pid_t r = waitpid(it->pid, &status, WNOHANG);
            if (r == 0)
            {
                ++it;
                continue;
            }
            drainMusic(*it); // what came between the read and the end
            close(it->fd);
            const bool ok = r == it->pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
            const std::string otherwise =
                ok ? "done" : "the speakers didn't answer: try tools/sonos_music.py by hand";
            if (it->list && it->serial != listsAsked_)
            {
                trace(now_, "music: an older list, set aside"); // a newer one is out
            }
            else if (it->list)
            {
                // On STOP, still on STOP: Enter there mustn't play what a
                // longer list put in its place.
                const bool onStop =
                    !favorites_.empty() && musicIndex_ >= static_cast<int>(favorites_.size());
                musicLooking_ = false;
                favorites_ =
                    ok ? kitchen::parseFavorites(it->out) : std::vector<kitchen::Favorite>{};
                musicProblem_ = ok ? "" : kitchen::musicReply(it->out, otherwise);
                const int last = static_cast<int>(favorites_.size());
                musicIndex_ = onStop ? last : std::clamp(musicIndex_, 0, last);
                trace(now_, "music: " + std::to_string(favorites_.size()) + " favorites" +
                                (ok ? "" : ", " + musicProblem_));
            }
            else
            {
                const std::string line = kitchen::musicReply(it->out, otherwise);
                say(line, !ok, true);
                trace(now_, "music: " + line);
            }
            volumeEnded = volumeEnded || it->volume;
            it = musicRuns_.erase(it);
        }
        if (volumeEnded)
        {
            // The presses while it ran, as one run.
            const std::vector<std::string> next = volume_.ended();
            if (!next.empty() && !music(next, true))
            {
                volume_.reset();
            }
        }
    }

    // A run of a script that asks for something the top bar shows:
    // tools/weather.py or tools/proofing.py.
    struct AskRun
    {
        pid_t pid = 0;
        int fd = -1;       // its stdout, never blocking
        std::string out;   // what it has said so far
        int place = 0;     // Asking::place when it started: an older one's is set aside
        bool tell = false; // the first after /set: what came of it is said
    };

    // One such thing: what it is called in the trace, its runs, and when to
    // ask. place counts the changes of whom to ask.
    struct Asking
    {
        std::string what;
        kitchen::AskSchedule when;
        std::vector<AskRun> runs;
        int place = 0;
        bool tell = false;

        // Somebody else to ask, after /set, or nobody.
        void change(bool _tell)
        {
            when.reset();
            ++place;
            tell = _tell;
        }
    };

    // Once a frame: _a's runs read, the ended one's answer given to _took
    // (its output, and whether to say what came; false when it can't be
    // read), and the next started when the schedule says so. Never waited
    // for: the screen doesn't stop for the network. _whom empty: nobody to
    // ask.
    template <class Took>
    void checkAsking(double _now, Asking &_a, const std::string &_command, const std::string &_whom,
                     Took _took)
    {
        for (auto it = _a.runs.begin(); it != _a.runs.end();)
        {
            readSome(it->fd, it->out);
            int status = 0;
            const pid_t r = waitpid(it->pid, &status, WNOHANG);
            if (r == 0)
            {
                ++it;
                continue;
            }
            readSome(it->fd, it->out); // what came between the read and the end
            close(it->fd);
            const bool ok = r == it->pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
            if (it->place != _a.place)
            {
                trace(_now, _a.what + ": an older one's, set aside");
            }
            else if (ok && _took(it->out, it->tell))
            {
                _a.when.answered(_now, true);
            }
            else
            {
                _a.when.answered(_now, false);
                const std::string why =
                    kitchen::musicReply(it->out, "no " + _a.what + " from " + _command);
                trace(_now, _a.what + ": " + why);
                if (it->tell)
                {
                    say(why, true, true);
                }
            }
            it = _a.runs.erase(it);
        }
        if (_whom.empty() || !_a.when.due(_now))
        {
            return;
        }
        _a.when.asked(_now);
        std::string error;
        int fd = -1;
        const pid_t pid = spawnReading({_command, "--", _whom}, fd, error);
        const bool tell = _a.tell;
        _a.tell = false;
        if (pid <= 0)
        {
            _a.when.answered(_now, false);
            trace(_now, _a.what + ": couldn't run " + _command + ": " + error);
            if (tell)
            {
                say("no " + _a.what + ": couldn't run " + _command, true, true);
            }
            return;
        }
        _a.runs.push_back({pid, fd, "", _a.place, tell});
        trace(_now, _a.what + " asked");
    }

    // DOUGHS: the script is asked while its screens are up, and told whom to
    // ask for the box's minutes ("-": nobody). A dough that is gone when it
    // answers leaves the marker on the last.
    void checkDoughs(double _now)
    {
        const bool up = bakingList_ && phoneLevel_ > 0;
        const std::string whom =
            !up ? std::string() : settings_.proofing.empty() ? "-" : settings_.proofing;
        checkAsking(_now, askDoughs_, opts_.doughsCommand, whom,
                    [&](const std::string &_out, bool)
                    {
                        const std::optional<kitchen::Doughs> d = kitchen::parseDoughs(_out);
                        if (!d)
                        {
                            return false;
                        }
                        phoneDoughs_ = *d;
                        phoneKnown_ = true;
                        const int last = static_cast<int>(phoneDoughs_.all.size()) - 1;
                        if (phoneIndex_ > std::max(0, last))
                        {
                            phoneIndex_ = std::max(0, last);
                            phoneScroll_ = phoneIndex_;
                        }
                        trace(_now, "doughs: " + kitchen::doughsLine(*d));
                        return true;
                    });
    }

    void checkWeather(double _now)
    {
        checkAsking(_now, askWeather_, opts_.weatherCommand, settings_.weather,
                    [&](const std::string &_out, bool _tell)
                    {
                        const std::optional<kitchen::Weather> w = kitchen::parseWeather(_out);
                        if (!w)
                        {
                            return false;
                        }
                        weather_ = kitchen::weatherText(*w);
                        trace(_now, "weather: " + weather_);
                        const std::string place = kitchen::weatherPlace(_out);
                        if (_tell && !place.empty())
                        {
                            // Where it was found: a town of the same name
                            // elsewhere shows here, not only as the wrong
                            // weather.
                            say("weather for " + place + ": " + weather_, false, true);
                        }
                        return true;
                    });
    }

    void checkProofing(double _now)
    {
        const bool on = !settings_.proofing.empty() && coldWatch_.on(_now, baking());
        if (silentWatch_.silent(_now, on))
        {
            tellSilent(_now);
        }
        checkAsking(_now, askProofing_, opts_.proofingCommand, settings_.proofing,
                    [&](const std::string &_out, bool _tell)
                    {
                        const std::optional<kitchen::Proofing> p = kitchen::parseProofing(_out);
                        if (!p)
                        {
                            return false;
                        }
                        proofing_ = *p;
                        const std::string text = kitchen::proofingText(*p);
                        trace(_now, "proofing: " + text);
                        if (_tell)
                        {
                            say("proofing at " + settings_.proofing + ": " + text, false, true);
                        }
                        if (p->state == kitchen::Proofing::State::Ok)
                        {
                            silentWatch_.heard(_now);
                        }
                        if (coldWatch_.cold(_now, *p, baking()))
                        {
                            tellCold(*p);
                        }
                        // On for as long as the cold one's: it knows of the timers that rang.
                        if (warmWatch_.warm(_now, *p, coldWatch_.on(_now, baking())))
                        {
                            tellWarm(*p);
                        }
                        // Before that, and at once: it is on its way there.
                        if (nearWatch_.near(*p, coldWatch_.on(_now, baking())))
                        {
                            tellNear(*p);
                        }
                        return true;
                    });
    }

    // Whether something is in the proofing box: a bake is under way, this one's
    // or the phone's, or the phone's STARTER or PIZZA RISE runs. Of the phone's
    // only the timer that runs is known here.
    bool baking() const
    {
        const std::vector<kitchen::Timer> &all = timers_.all();
        return bake_.next.has_value() ||
               std::any_of(all.begin(), all.end(),
                           [](const kitchen::Timer &_t)
                           {
                               return kitchen::isBread(_t.step) || _t.step == "STARTER" ||
                                      _t.step == "PIZZA RISE";
                           });
    }

    void tellCold(const kitchen::Proofing &_p)
    {
        trace(now_, std::string("the proofing box is too cold") +
                        (settings_.ntfy.empty() ? ", and no phone is set" : ""));
        alarmPush(kitchen::ntfyCold(opts_.ntfyServer, settings_.ntfy, _p));
    }

    void tellWarm(const kitchen::Proofing &_p)
    {
        trace(now_, std::string("the proofing box is too warm") +
                        (settings_.ntfy.empty() ? ", and no phone is set" : ""));
        alarmPush(kitchen::ntfyWarm(opts_.ntfyServer, settings_.ntfy, _p));
    }

    void tellNear(const kitchen::Proofing &_p)
    {
        trace(now_, std::string("the proofing box is getting warm") +
                        (settings_.ntfy.empty() ? ", and no phone is set" : ""));
        alarmPush(kitchen::ntfyNear(opts_.ntfyServer, settings_.ntfy, _p));
    }

    void tellSilent(double _now)
    {
        trace(_now, std::string("no readings from the proofing box") +
                        (settings_.ntfy.empty() ? ", and no phone is set" : ""));
        const std::optional<kitchen::Proofing> last =
            askProofing_.when.fresh(_now) ? std::optional<kitchen::Proofing>(proofing_) : std::nullopt;
        alarmPush(kitchen::ntfySilent(opts_.ntfyServer, settings_.ntfy, last));
    }

    void alarmPush(kitchen::NtfyPush _push)
    {
        if (!settings_.ntfy.empty())
        {
            Push p;
            p.push = std::move(_push);
            p.alarm = true;
            sendPush(std::move(p));
        }
    }

    // A push on its way, or waiting for its next try.
    struct Push
    {
        pid_t pid = 0;
        kitchen::NtfyPush push;
        bool alarm = false; // a timer's end, the proofing box: tried again when it fails
        std::string step;   // whose, with endedAt, for its done screen
        double endedAt = 0.0;
        int failed = 0;     // tries that did
        double again = 0.0; // when the next is due
    };

    void sendPush(const kitchen::NtfyPush &_p)
    {
        Push p;
        p.push = _p;
        sendPush(std::move(p));
    }

    // What the done screen says of the phone, if it is still up or waiting.
    void phoneIs(const Push &_p, kitchen::PhoneTold _told)
    {
        for (kitchen::TimerDone &d : done_)
        {
            if (d.step == _p.step && d.endedAt == _p.endedAt)
            {
                d.phone = _told;
            }
        }
    }

    void pushFailed(Push _p, const std::string &_why)
    {
        trace(now_, "push failed: " + _why);
        if (!_p.alarm)
        {
            say("the push to the phone failed", true, true);
            return;
        }
        const std::optional<double> wait = kitchen::pushRetryAfter(++_p.failed);
        phoneIs(_p, wait ? kitchen::PhoneTold::Trying : kitchen::PhoneTold::Failed);
        if (!wait)
        {
            trace(now_, "push given up: " + _p.push.title);
            say("the phone wasn't told: " + _p.push.title, true, true);
            return;
        }
        if (_p.failed == 1)
        {
            say("the push to the phone failed: trying again", true, true);
        }
        _p.again = now_ + *wait;
        waiting_.push_back(std::move(_p));
    }

    // curl, not waited for: the screen never stops for the network. Each
    // argument is its own, so nothing in them reaches a shell.
    void sendPush(Push _push)
    {
        const kitchen::NtfyPush &p = _push.push;
        std::vector<std::string> args = {"curl", "-sf",       "-m", "10",
                                         "-o",   "/dev/null", "-H", "Title: " + p.title};
        if (!p.priority.empty())
        {
            args.push_back("-H");
            args.push_back("Priority: " + p.priority);
        }
        if (!p.tags.empty())
        {
            args.push_back("-H");
            args.push_back("Tags: " + p.tags);
        }
        args.push_back("-d");
        args.push_back(p.body);
        args.push_back(p.url);
        std::string error;
        const pid_t pid = spawnQuiet(std::move(args), error);
        if (pid <= 0)
        {
            pushFailed(std::move(_push), "couldn't run curl: " + error);
            return;
        }
        trace(now_, "push sent: " + p.title);
        _push.pid = pid;
        pushes_.push_back(std::move(_push));
    }

    void reapPushes()
    {
        // The ones whose next try is due; one that fails at once waits again.
        std::vector<Push> due;
        for (auto it = waiting_.begin(); it != waiting_.end();)
        {
            if (it->again > now_)
            {
                ++it;
                continue;
            }
            due.push_back(std::move(*it));
            it = waiting_.erase(it);
        }
        for (Push &p : due)
        {
            sendPush(std::move(p));
        }
        for (auto it = pushes_.begin(); it != pushes_.end();)
        {
            int status = 0;
            const pid_t r = waitpid(it->pid, &status, WNOHANG);
            if (r == 0)
            {
                ++it;
                continue;
            }
            if (r == it->pid && !(WIFEXITED(status) && WEXITSTATUS(status) == 0))
            {
                const int code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
                pushFailed(std::move(*it), "curl exit " + std::to_string(code));
            }
            else if (it->failed > 0)
            {
                phoneIs(*it, kitchen::PhoneTold::Fine);
                trace(now_, "push got through: " + it->push.title);
                say("the phone is told now: " + it->push.title, false, true);
            }
            it = pushes_.erase(it);
        }
        for (auto it = chimes_.begin(); it != chimes_.end();)
        {
            int status = 0;
            const pid_t r = waitpid(*it, &status, WNOHANG);
            if (r == 0)
            {
                ++it;
                continue;
            }
            if (r == *it && !(WIFEXITED(status) && WEXITSTATUS(status) == 0))
            {
                const int code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
                trace(now_, "chime failed: exit " + std::to_string(code));
                say("the speakers didn't chime: try tools/sonos_chime.py by hand", true, true);
            }
            it = chimes_.erase(it);
        }
    }

    void writeText(const std::string &_path, const std::string &_text)
    {
        if (!saveFile(_path, _text))
        {
            trace(now_, "couldn't save " + _path);
            say("couldn't save " + _path, true, true);
            saveFailedAt_ = now_;
        }
    }

    void saveTimers()
    {
        writeText(timersPath_, kitchen::formatTimers(timers_.all()));
        // Every timer that comes or goes passes here.
        if (timerLog_.note(timers_.all(), unixNow()))
        {
            writeText(timerLogPath_, kitchen::formatTimerLog(timerLog_.all()));
        }
    }

    void saveRecents()
    {
        writeText(recentsPath_, kitchen::formatRecents(recents_));
    }

    void saveActivity(const std::string &_activity)
    {
        writeText(activityPath_, _activity + "\n");
    }

    TapAction currentTap() const
    {
        return tapAction(session_.phase(), runner_.waitingForTap(), runner_.profile() == nullptr,
                         settings_.autoStart, session_.net() >= session_.config().minDoseG);
    }

    // The footer's line: the key for what comes next.
    std::string hint() const
    {
        const TapAction enter = currentTap();
        const std::string step = enter == TapAction::ConfirmStep
                                     ? describe(runner_.profile()->steps[runner_.index()])
                                     : std::string();
        return keyHint(session_.phase(), enter, step);
    }

    void tare()
    {
        if (session_.phase() == Phase::Brewing)
        {
            say("The clock is running: /stop first, then tare", true);
            return;
        }
        session_.tare();
        runner_.reset();
        pour_.reset();
        fireworksAt_ = -1.0;
        say(session_.hasReading() && !scale_ ? "Tared. Add the coffee." : "Tared.");
    }

    // Where the profile in use sits in the profiles menu: 0 the free brew,
    // then the profiles in order.
    int profileIndex() const
    {
        const auto &all = builtinProfiles();
        for (std::size_t i = 0; i < all.size(); ++i)
        {
            if (&all[i] == runner_.profile())
            {
                return static_cast<int>(i) + 1;
            }
        }
        return 0;
    }

    void pickProfile(const Profile *_p)
    {
        if (session_.phase() == Phase::Brewing)
        {
            say("A brew is running: /stop first, then pick a profile", true);
            return;
        }
        // For this brew only: a colleague's pick must not become everyone's
        // default. /set profile changes that, and sleep goes back to it.
        runner_ = ProfileRunner(_p);
        applySettings();
        overlay_ = Overlay::None;
        say((_p != nullptr ? "Profile: " + _p->name : std::string("Free brew")) +
            " for this brew (/set profile makes a default)");
    }

    void plainKey(char _c, double _now)
    {
        // b, held: the battery screen, over whatever is up, for as long as
        // the key keeps arriving.
        if (_c == 'b')
        {
            batteryKey_.press(_now);
            return;
        }
        batteryKey_.release();
        if (overlay_ == Overlay::Calibrate)
        {
            calibrateKey(_c, _now);
            return;
        }

        if (overlay_ == Overlay::Profiles && _c >= '0' && _c <= '9')
        {
            if (_c == '0')
            {
                pickProfile(nullptr);
            }
            else if (const Profile *p = findProfile(std::string(1, _c)))
            {
                pickProfile(p);
            }
            return;
        }
        if (overlay_ == Overlay::Devices && (_c == '\r' || _c == '\n' || _c == ' '))
        {
            pickDevice(_now);
            return;
        }

        if (overlay_ == Overlay::Profiles && (_c == '\r' || _c == '\n' || _c == ' '))
        {
            // Enter or Space picks what the arrows are on.
            const auto &all = builtinProfiles();
            pickProfile(profileCursor_ <= 0 || profileCursor_ > static_cast<int>(all.size())
                            ? nullptr
                            : &all[static_cast<std::size_t>(profileCursor_ - 1)]);
            return;
        }
        switch (_c)
        {
        case '\r':
        case '\n':
        case ' ': // one key under three names: Space, Enter and a tap
            if (overlay_ != Overlay::None)
            {
                overlay_ = Overlay::None;
            }
            else if (!timerGate(_now) && !sizeGate())
            {
                act(currentTap(), _now);
            }
            break;
        case '\x1b':
            if (catch_.on())
            {
                catch_.stop(); // the game, and nothing else
            }
            else if (overlay_ != Overlay::None)
            {
                overlay_ = Overlay::None;
            }
            else if (choosingActivity_)
            {
                // Nothing above it: Esc there is "I'm done". With a timer
                // running the screen stays on, under the screensaver: put
                // up by hand here, it doesn't come on by itself then.
                if (timers_.any() || watch_ || !done_.empty())
                {
                    trace(_now, "screensaver on (Esc, a timer running)");
                    startSaver(_now);
                }
                else
                {
                    trace(_now, "screen off (Esc on the first screen)");
                    goToSleep();
                }
            }
            else if (timerList_)
            {
                openActivities(1);
            }
            else if (sourdough_)
            {
                openBaking(BAKING_SOURDOUGH);
            }
            else if (pizza_)
            {
                openBaking(BAKING_PIZZA);
            }
            else if (bakingList_ && phoneLevel_ == 2)
            {
                // Back to the list of the doughs, on the one that was up.
                phoneLevel_ = 1;
                phoneScroll_ = phoneIndex_;
                sizeStillSince_ = -1.0;
                shakenIndex_ = -1;
            }
            else if (bakingList_ && phoneLevel_ == 1)
            {
                openBaking(BAKING_DOUGHS);
            }
            else if (bakingList_)
            {
                openActivities(2);
            }
            else if (musicList_)
            {
                openActivities(3);
            }
            else if (scale_)
            {
                openActivities(4);
            }
            else if (choosingMode_ || (choosing_ && !settings_.guide))
            {
                openActivities(0); // coffee's first screen: up to the top
            }
            else
            {
                stepBack();
            }
            break;
        case '/':
            commandActive_ = true;
            command_ = "/";
            break;
        case 0x7f: // Backspace
        case '\b':
            if (timerList_ && overlay_ == Overlay::None)
            {
                removeTimerItem(_now);
            }
            else if (sourdough_ && overlay_ == Overlay::None)
            {
                removeStep(_now);
            }
            break;
        case 'm':
        case 'M':
            if (timerList_ && overlay_ == Overlay::None)
            {
                muteTimerItem(_now);
            }
            break;
        case 't':
            tare();
            break;
        case 'p':
            overlay_ = overlay_ == Overlay::Profiles ? Overlay::None : Overlay::Profiles;
            profileCursor_ = profileIndex(); // the marker starts on the one in use
            profileScroll_ = profileCursor_;
            break;
        // The settings' three screens, from anywhere: nobody should have to
        // find the settings first to calibrate.
        case 'k':
            openCalibrate();
            break;
        case 'd':
            openDevices();
            break;
        case 'i': // info
            overlay_ = overlay_ == Overlay::Telemetry ? Overlay::None : Overlay::Telemetry;
            break;
        case 'c': // config
        case 's': // what it was called first
            overlay_ = overlay_ == Overlay::Settings ? Overlay::None : Overlay::Settings;
            break;
        case '?':
        case 'h':
            overlay_ = overlay_ == Overlay::Help ? Overlay::None : Overlay::Help;
            break;
        case 'v': // verbose: every word, or just the numbers
            overlay_ = Overlay::None;
            verbose_ = !verbose_;
            break;
        // No q to quit: on the Pi's keyboard a stray one would end a
        // colleague's brew. /quit still does.
        default:
            break;
        }
    }

    void commandKey(char _c, double _now)
    {
        if (_c == '\r' || _c == '\n')
        {
            commandActive_ = false;
            answering_ = true; // what run() says answers it, quiet screen or not
            run(parseCommand(command_), _now);
            answering_ = false;
            command_.clear();
        }
        else if (_c == '\x1b' || _c == 3) // Esc, or Ctrl-C
        {
            commandActive_ = false;
            command_.clear();
        }
        else if (_c == 0x7f || _c == '\b')
        {
            if (command_.size() > 1)
            {
                popLetter(command_);
            }
            else
            {
                commandActive_ = false;
                command_.clear();
            }
        }
        else if (static_cast<unsigned char>(_c) >= 0x20)
        {
            command_ += _c;
        }
    }

    void run(const Command &_cmd, double _now)
    {
        switch (_cmd.cmd)
        {
        case Cmd::None:
            break;
        case Cmd::Tare:
            tare();
            break;
        case Cmd::Start:
            if (session_.phase() == Phase::Brewing)
            {
                say("The clock is already running");
            }
            else
            {
                session_.start(_now);
                say(session_.phase() == Phase::Brewing ? "Clock started" : "Nothing to start yet",
                    session_.phase() != Phase::Brewing);
            }
            break;
        case Cmd::Stop:
            if (session_.phase() == Phase::Brewing)
            {
                finish(_now);
            }
            else
            {
                say("The clock isn't running");
            }
            break;
        case Cmd::Settings:
            overlay_ = Overlay::Settings;
            break;
        case Cmd::Help:
            overlay_ = Overlay::Help;
            break;
        case Cmd::Ntfy:
            if (settings_.ntfy.empty())
            {
                say("set a topic first: /set ntfy <topic>", true);
            }
            else
            {
                sendPush(kitchen::ntfyTest(opts_.ntfyServer, settings_.ntfy));
                say("a test push to ntfy.sh/" + settings_.ntfy);
            }
            break;
        case Cmd::Sonos:
            if (settings_.sonos.empty())
            {
                say("name the speakers first: /set sonos Kitchen, Living Room (or all)", true);
            }
            else if (chime(kitchen::testSentence(defaultVoice()), defaultVoice()))
            {
                say("a test chime on " + settings_.sonos);
            }
            break;
        case Cmd::Timer:
        {
            const kitchen::TimerRequest asked = kitchen::timerRequest(_cmd.args);
            const int minutes = asked.minutes;
            const std::string title =
                kitchen::timerTitle(asked.title.empty() ? "timer" : asked.title);
            if (minutes < 1 || minutes > 24 * 60 || title.empty())
            {
                say("/timer <minutes> <title>, like /timer 40 oven, or /timer 40 mute oven", true);
            }
            else
            {
                // the focus, on the list
                startTimer(title, minutes, _now, true, kitchen::timerMessage(asked.message),
                           asked.voice, asked.muted);
            }
            break;
        }
        case Cmd::Flour:
        case Cmd::Water:
        {
            // SOURDOUGH's recipe, from any screen but PIZZA. PIZZA has a
            // water of its own, set with the arrows: a /water typed there
            // would change the loaf unseen and leave the pizza as it was.
            const bool flour = _cmd.cmd == Cmd::Flour;
            if (pizza_)
            {
                say(std::string("the arrows set PIZZA; ") + (flour ? "/flour" : "/water") +
                        " is SOURDOUGH's",
                    true);
                break;
            }
            const int lo = flour ? kitchen::FLOUR_MIN_G : kitchen::WATER_MIN_PCT;
            const int hi = flour ? kitchen::FLOUR_MAX_G : kitchen::WATER_MAX_PCT;
            const std::optional<int> asked = kitchen::parseAmount(
                _cmd.args.empty() ? "" : _cmd.args[0], flour ? "g" : "%", lo, hi);
            if (!asked)
            {
                say(std::string(flour ? "the flour is " : "the water is ") + std::to_string(lo) +
                        " to " + std::to_string(hi) + (flour ? " g" : " %"),
                    true);
                break;
            }
            (flour ? bake_.flourG : bake_.waterPct) = *asked;
            saveBake();
            say(kitchen::amountsLine(bake_.flourG, bake_.waterPct), false, true);
            break;
        }
        case Cmd::Stopwatch:
        {
            std::string words;
            for (std::size_t k = 0; k < _cmd.args.size(); ++k)
            {
                words += (k > 0 ? " " : "") + _cmd.args[k];
            }
            const std::string name = kitchen::timerTitle(words.empty() ? "stopwatch" : words);
            if (name.empty())
            {
                say("/stopwatch <name>, like /stopwatch dough", true);
            }
            else
            {
                startWatch(name, _now);
            }
            break;
        }
        case Cmd::Quit:
            quit_ = true;
            break;
        case Cmd::Profile:
        {
            if (_cmd.args.empty())
            {
                overlay_ = Overlay::Profiles;
                break;
            }
            std::string name;
            for (const auto &a : _cmd.args)
            {
                name += (name.empty() ? "" : " ") + a;
            }
            if (name == "0" || name == "none" || name == "free")
            {
                pickProfile(nullptr);
            }
            else if (const Profile *p = findProfile(name))
            {
                pickProfile(p);
            }
            else
            {
                say("No profile called " + name + " (p lists them)", true);
            }
            break;
        }
        case Cmd::Set:
        {
            if (_cmd.args.size() < 2)
            {
                say("/set <key> <value>, e.g. /set auto-start off (s shows the keys)", true);
                break;
            }
            std::string value;
            for (std::size_t i = 1; i < _cmd.args.size(); ++i)
            {
                value += (i > 1 ? " " : "") + _cmd.args[i];
            }
            std::string error;
            if (!setSetting(settings_, _cmd.args[0], value, error))
            {
                say(error, true);
                break;
            }
            if (_cmd.args[0] == "profile")
            {
                runner_ = ProfileRunner(findProfile(settings_.profile));
            }
            if (_cmd.args[0] == "guide" && session_.phase() != Phase::Brewing)
            {
                chooseSize(); // show it, or stop showing it, from now
            }
            if (_cmd.args[0] == "backlight")
            {
                backlight_ = std::make_unique<Backlight>(settings_.backlight);
            }
            if (_cmd.args[0] == "weather")
            {
                // A new town: its weather, asked at once; the old one's gone.
                askWeather_.change(!settings_.weather.empty());
            }
            if (_cmd.args[0] == "proofing")
            {
                askProofing_.change(!settings_.proofing.empty());
                coldWatch_ = kitchen::ColdWatch();
                warmWatch_ = kitchen::ColdWatch();
                nearWatch_ = kitchen::NearWatch();
                silentWatch_ = kitchen::SilentWatch();
            }
            applySettings();
            save();
            say(_cmd.args[0] + " is " + settingValue(settings_, _cmd.args[0]));
            break;
        }
        case Cmd::Check:
        case Cmd::Calibrate:
        {
            if (_cmd.cmd == Cmd::Calibrate && _cmd.args.empty())
            {
                openCalibrate(); // no weight given: the screen asks for it
                break;
            }
            const double known = _cmd.args.empty() ? 0.0 : std::atof(_cmd.args[0].c_str());
            if (known < KNOWN_MIN_G || known > KNOWN_MAX_G)
            {
                say(_cmd.word + " <grams>: the known weight, e.g. " + _cmd.word + " 209", true);
            }
            else if (_cmd.cmd == Cmd::Calibrate && deviceFactorFixed_)
            {
                say("This scale sends grams, so the console has nothing to calibrate", true);
            }
            else if (session_.phase() == Phase::Brewing)
            {
                say("Not during a brew: /stop first", true);
            }
            else if (!session_.hasReading() || session_.net() < 5.0)
            {
                say("Tare with the scale empty, put the known weight on, then " + _cmd.word + " " +
                        printGrams(known),
                    true);
            }
            else
            {
                checkScale(known, _cmd.cmd == Cmd::Calibrate);
            }
            break;
        }
        case Cmd::Music:
        {
            const std::vector<std::string> asked = kitchen::musicArgs(_cmd.args);
            if (asked == std::vector<std::string>{"list"})
            {
                openMusic();
            }
            else if (asked.size() == 1 && (asked[0] == "louder" || asked[0] == "quieter"))
            {
                volumePress(asked[0] == "louder" ? 1 : -1);
            }
            else
            {
                music(asked);
            }
            break;
        }
        case Cmd::Unknown:
            say("Unknown command " + _cmd.word + " (? shows them)", true);
            break;
        }
    }

    Options opts_;
    double clockShiftS_ = 0.0; // --date: how far the wall clock is from it
    Source &source_;
    Settings settings_;
    Session session_;
    Deglitch deglitch_;
    ProfileRunner runner_;
    std::string link_ = "starting";
    BatteryLevel battery_;
    Nearby nearby_;                  // AirPods heard lately
    std::deque<double> weightTimes_; // when the last second's readings came
    HeldKey batteryKey_;             // b: the battery screen while it is held
    View::Calibrate cal_;            // the calibration screen's step and what was typed
    bool calTyped_ = false;          // its known weight was typed, not offered from last time
    uint32_t deviceCountsPerKg_ = 0;
    bool connected_ = false;         // a scale is connected right now
    std::string connectedName_;      // and what it calls itself
    bool deviceFactorFixed_ = false; // the scale sends grams: its factor isn't measured
    Overlay overlay_ = Overlay::None;
    bool commandActive_ = false;
    static constexpr double DOUBLE_PRESS_S = 0.8;
    double actedAt_ = -1e9;              // when a key last started or stopped a timer
    bool answering_ = false;             // running a typed command
    bool messageAnswersCommand_ = false; // message_ was said answering one
    bool verbose_ = false;               // v: the full screen
    FoundScales found_;    // what the scan has turned up, for the "which scale?" screen
    int deviceCursor_ = 0; // that screen's marker
    double deviceScroll_ = 0.0;
    bool scanning_ = false;      // what the source was last told
    bool listening_ = false;     // the same, for listening for AirPods
    std::string chosenScale_;    // the scale the source was last told to use
    int profileCursor_ = 0;      // the profiles menu's marker
    double profileScroll_ = 0.0; // where its list has rolled to
    bool choosingMode_ = true;   // the first screen: Barista or Wife
    int modeIndex_ = 0;          // 0 Barista, 1 Wife
    double modeScroll_ = 0.0;
    bool wife_ = false;     // the guide is on for this brew
    int card_ = -1;         // the guide card showing; -1: none
    bool choosing_ = false; // the size screen is up
    bool brewSeen_ = false; // the brew screen was up at the last frame, the clock running
    static constexpr double POUR_LASTS_S = 5.0;
    double brewingSince_ = -1.0; // when the clock was first seen running; < 0: it isn't
    CatchGame catch_;            // the catching game, at Christmas
    std::string catchBestPath_;
    // The timer mode (kitchen/timers.hpp).
    bool choosingActivity_ = false; // WHAT'S ON?: coffee, the timer, baking, music or the scale
    int activityIndex_ = 0;         // 0 coffee, 1 the timer, 2 baking, 3 music, 4 the scale
    double activityScroll_ = 0.0;
    bool timerList_ = false; // the timer mode: running, recent, the steps
    int timerIndex_ = 0;
    double timerScroll_ = 0.0;
    // Baking (kitchen/sourdough.hpp): the steps' timers are timers_'s.
    bool bakingList_ = false;   // WHAT ARE WE BAKING?
    int bakingIndex_ = 0;       // BAKING_SOURDOUGH, BAKING_PIZZA or BAKING_DOUGHS
    double bakingScroll_ = 0.0; // as sizeScroll_
    // DOUGHS, inside it (kitchen/doughs.hpp): the iPhone app's doughs.
    int phoneLevel_ = 0;        // 0: the recipes; 1: the doughs; 2: one of them
    int phoneIndex_ = 0;        // which of phoneDoughs_.all
    double phoneScroll_ = 0.0;  // as sizeScroll_
    kitchen::Doughs phoneDoughs_;
    bool phoneKnown_ = false;   // doughs.py has answered
    bool sourdough_ = false;    // the recipe and its steps
    int doughIndex_ = 0;        // 0 FLOUR, 1 WATER, then 2 + kitchen::BakeStep
    double doughScroll_ = 0.0;
    kitchen::Bake bake_;
    std::string bakePath_;
    // PIZZA (kitchen/pizza.hpp): the dough ball calculator.
    bool pizza_ = false;
    int pizzaIndex_ = 0; // which of kitchen::pizzaLines(): 0 BALLS ... 3 RISING, then its shares
    double pizzaScroll_ = 0.0;
    kitchen::Pizza pizzaDough_;
    std::string pizzaPath_;
    int newMinutes_ = 25;   // NEW TIMER's time, as the arrows left it
    bool newMuted_ = false; // m on NEW TIMER: the next one is a muted one
    kitchen::Timers timers_;
    std::vector<kitchen::RecentTimer> recents_;
    std::deque<kitchen::TimerDone> done_; // ended, not yet seen
    bool timersChecked_ = false;          // the first check finds those ended while off
    std::string timersPath_;
    kitchen::TimerLog timerLog_; // the ones that are over, for the phone
    std::string timerLogPath_;
    std::string inboxPath_; // what a phone asks (kitchen/inbox.hpp)
    double inboxAt_ = -1.0; // when it was last looked in
    double liveAt_ = -1.0;  // when the brew was last told to the phone's page; < 0: it isn't
    std::string recentsPath_;
    std::string watchPath_;
    std::optional<kitchen::Stopwatch> watch_; // counting up, if one runs
    std::string activityPath_;
    std::vector<Push> pushes_;  // curl, sending a timer's push
    std::vector<Push> waiting_; // a done push that failed, until its next try
    std::vector<pid_t> chimes_; // sonos_chime.py, chiming the speakers
    // MUSIC (docs/superpowers/specs/2026-12-20-music-design.md).
    std::vector<MusicRun> musicRuns_; // sonos_music.py, asking the speakers
    // The weather (docs/superpowers/specs/2026-12-20-weather-design.md).
    Asking askWeather_{"weather", kitchen::WeatherSchedule(), {}}; // weather.py, asking Open-Meteo
    std::string weather_; // the top bar's, while askWeather_ says it's fresh
    // The proofing box (docs/superpowers/specs/2026-12-26-proofing-box-design.md).
    // proofing.py, asking the box's server.
    Asking askProofing_{"proofing", kitchen::ProofingSchedule(), {}};
    Asking askDoughs_{"doughs", kitchen::DoughsSchedule(), {}}; // doughs.py, reading the phone's files
    kitchen::Proofing proofing_;   // the top bar's, while askProofing_ says it's fresh
    kitchen::ColdWatch coldWatch_; // when the phone is told of it
    kitchen::ColdWatch warmWatch_; // the same, of a box that is too warm
    kitchen::NearWatch nearWatch_; // and of one on its way there
    kitchen::SilentWatch silentWatch_;
    int listsAsked_ = 0;           // lists asked for: the newest one's answer counts
    kitchen::VolumeSteps volume_;  // Left and Right, one run at a time
    bool musicList_ = false;       // WHAT ARE WE PLAYING?
    bool scale_ = false;           // SCALE: the weight, nothing else
    std::vector<kitchen::Favorite> favorites_;
    bool musicLooking_ = false; // a list asked for, not answered yet
    std::string musicProblem_;  // why there's no list
    int musicIndex_ = 0;        // the chosen favorite; favorites_.size() is STOP
    double musicScroll_ = 0.0;
    int termCols_ = 100; // the terminal, as the last frame had it
    int termRows_ = 30;
    int sizeIndex_ = 0;            // which size: see sizeAt
    double sizeScroll_ = 0.0;      // where the size list has rolled to
    double sizeStillSince_ = -1.0; // when it came to rest; < 0: moving, or not up
    int shakenIndex_ = -1;         // where it stood when an arrow last moved it
    double shakenStoodS_ = 0.0;    // and for how long
    double shakenAt_ = 0.0;
    // A recipe's numbers as last shown, and as they stood before each
    // change while its list stood still, the latest first. agoS holds the
    // time of the change here, not its age.
    kitchen::Bake shownBake_;
    kitchen::Pizza shownPizza_;
    bool recipeWasUp_ = false;
    std::deque<View::NumbersWere> numbersWere_;
    static constexpr std::size_t NUMBERS_KEPT = 8;
    static constexpr double SNOW_PILED_S = 130.0; // a drift is there within 125 s
    double pickedAt_ = 0.0;                       // an arrow last moved the sizes or who's brewing
    int picks_ = 0;
    double lastPollT_ = -1.0; // for the swirl's speed
    double lastWater_ = 0.0;
    double flow_ = 0.0; // grams a second, smoothed
    double swirl_ = 0.0;
    std::string command_;
    std::string message_;
    bool messageIsError_ = false;
    bool quit_ = false;
    std::string historyPath_;
    std::string checksPath_;
    std::vector<BrewRecord> history_;
    BrewStats stats_;
    PourTimer pour_;
    std::ofstream trace_;
    double saverAt_ = 0.0;        // when the screensaver started, on the source clock
    bool linkActive_ = true;      // false while the Gina's connection is let go
    double fireworksAt_ = -1.0;   // when the fireworks started, on the source clock
    bool fireworksSmall_ = false; // the short show: on target, not on time
    double now_ = 0.0;            // the source clock at the last frame
    double messageAt_ = 0.0;      // when message_ was said
    double saveFailedAt_ = -1.0;  // when a file last couldn't be saved
    Activity activity_{0.0};
    SleepState sleep_;
    std::unique_ptr<Backlight> backlight_;
    std::unique_ptr<Touchscreen> touch_;
};

// Mouse reporting has to be switched off again on every way out, or clicks in
// the shell afterwards arrive as escape garbage. termio restores the rest of
// the terminal from its own signal handlers and atexit; these run first.
volatile std::sig_atomic_t g_mouseOn = 0;
struct sigaction g_prevInt, g_prevTerm;

void mouseOff()
{
    if (g_mouseOn)
    {
        g_mouseOn = 0;
        (void)::write(STDOUT_FILENO, MOUSE_OFF, sizeof(MOUSE_OFF) - 1);
    }
}

void mouseOffThenChain(int _sig)
{
    mouseOff();
    const struct sigaction &prev = _sig == SIGINT ? g_prevInt : g_prevTerm;
    if (prev.sa_handler != SIG_DFL && prev.sa_handler != SIG_IGN && prev.sa_handler != nullptr)
    {
        prev.sa_handler(_sig); // termio's: restores the terminal, re-raises
        return;
    }
    std::signal(_sig, SIG_DFL);
    std::raise(_sig);
}

void mouseOn()
{
    struct sigaction sa
    {
    };
    sa.sa_handler = mouseOffThenChain;
    sigemptyset(&sa.sa_mask);
    ::sigaction(SIGINT, &sa, &g_prevInt);
    ::sigaction(SIGTERM, &sa, &g_prevTerm);
    std::atexit(mouseOff); // registered after termio's, so it runs before it
    g_mouseOn = 1;
    (void)::write(STDOUT_FILENO, MOUSE_ON, sizeof(MOUSE_ON) - 1);
}

} // namespace

int main(int _argc, char **_argv)
{
    Options opts;
    if (!parseArgs(_argc, _argv, opts))
    {
        return 2;
    }

#ifdef __linux__
    // In memory, not on the card: it is written several times a second.
    if (opts.livePath.empty() && opts.mode == Options::Mode::Live)
    {
        opts.livePath = "/dev/shm/gina-brew";
    }
#endif

    std::unique_ptr<Source> source;
    switch (opts.mode)
    {
    case Options::Mode::Live:
        source = makeBleSource(opts.address);
        break;
    case Options::Mode::Demo:
        source = makeDemoSource(opts.speed);
        break;
    case Options::Mode::Replay:
    {
        std::string csv;
        if (!readFile(opts.replayPath, csv))
        {
            std::fprintf(stderr, "gina-console: can't read %s\n", opts.replayPath.c_str());
            return 1;
        }
        const std::string name = std::filesystem::path(opts.replayPath).filename().string();
        source = makeReplaySource(parseCapture(csv), name, opts.speed);
        break;
    }
    }

    Console console(opts, *source);
    EventLog log(opts.logPath);
    if (!opts.logPath.empty() && log.failed())
    {
        std::fprintf(stderr, "gina-console: can't write %s\n", opts.logPath.c_str());
        return 1;
    }
    termio::Term term;
    const bool tty = term.isTty();
    const textkit::Mode mode = tty ? textkit::Mode::ANSI256 : textkit::Mode::NONE;
    if (opts.touch && tty)
    {
        mouseOn();
    }

    using clock = std::chrono::steady_clock;
    const auto t0 = clock::now();
    auto seconds = [&] { return std::chrono::duration<double>(clock::now() - t0).count(); };
    std::size_t pressed = 0;

    auto frame = [&](double _now)
    {
        int cols = 100, rows = 30;
        if (tty)
        {
            term.size(cols, rows);
        }
        if (opts.cols > 0)
        {
            cols = opts.cols;
            rows = opts.rows;
        }
        console.sizeIs(cols, rows);
        return render(console.view(cols, rows, mode, _now));
    };

    while (!console.quit())
    {
        const double now = source->clock(seconds());
        const auto events = source->poll(now);
        log.write(events);
        console.handle(events, now);
        console.poll(now);
        while (pressed < opts.presses.size() && opts.presses[pressed].first <= now)
        {
            console.keys(opts.presses[pressed++].second, now);
        }
        if (tty)
        {
            console.keys(term.readKeys(), now);
            term.draw(frame(now));
        }
        if (opts.exitAfter >= 0 && seconds() >= opts.exitAfter)
        {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    if (!tty)
    {
        // Off a terminal, one frame at the end: greppable, and testable.
        term.draw(frame(source->clock(seconds())));
    }
    console.stopTellingLive();
    mouseOff();
    term.restore();
    return 0;
}
