#include "kitchen/timers.hpp"

#include "kitchen/voice.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <optional>
#include <sstream>

namespace kitchen
{

static void sortSoonestFirst(std::vector<Timer> &_t)
{
    std::stable_sort(_t.begin(), _t.end(),
                     [](const Timer &_a, const Timer &_b) { return _a.endsAt < _b.endsAt; });
}

TimerStart Timers::start(const std::string &_step, int _lengthS, double _now, std::size_t *_at,
                         const std::string &_message, std::optional<Voice> _voice, bool _muted)
{
    if (timers_.size() >= MAX)
    {
        return TimerStart::Full;
    }
    const double ends = _now + _lengthS;
    // After the ones that end with it: the stable sort keeps it last of those.
    const auto at = std::upper_bound(timers_.begin(), timers_.end(), ends,
                                     [](double _e, const Timer &_t) { return _e < _t.endsAt; });
    if (_at != nullptr)
    {
        *_at = static_cast<std::size_t>(at - timers_.begin());
    }
    timers_.insert(at, {_step, _lengthS, ends, _message, _voice, _muted});
    return TimerStart::Started;
}

bool Timers::mute(std::size_t _i, bool _muted)
{
    if (_i >= timers_.size())
    {
        return false;
    }
    timers_[_i].muted = _muted;
    return true;
}

bool Timers::stop(std::size_t _i)
{
    if (_i >= timers_.size())
    {
        return false;
    }
    timers_.erase(timers_.begin() + static_cast<std::ptrdiff_t>(_i));
    return true;
}

std::vector<Timer> Timers::due(double _now)
{
    std::vector<Timer> out;
    while (!timers_.empty() && timers_.front().endsAt <= _now)
    {
        out.push_back(timers_.front());
        timers_.erase(timers_.begin());
    }
    return out;
}

void Timers::set(std::vector<Timer> _timers)
{
    sortSoonestFirst(_timers);
    if (_timers.size() > MAX)
    {
        _timers.resize(MAX);
    }
    timers_ = std::move(_timers);
}

// The stopwatch's row is there either way: the running one at the top, or
// STOPWATCH under NEW TIMER, so the list keeps its length as one starts.
std::size_t timerListSize(std::size_t _running, std::size_t _recents, bool /*_watching*/)
{
    return 1 + _running + 1 + _recents;
}

TimerSlot timerSlot(std::size_t _index, std::size_t _running, std::size_t _recents, bool _watching)
{
    _index = std::min(_index, timerListSize(_running, _recents, _watching) - 1);
    if (_watching)
    {
        if (_index == 0)
        {
            return {TimerSlot::Watch, 0};
        }
        --_index;
    }
    else if (_index == _running + 1)
    {
        return {TimerSlot::StartWatch, 0};
    }
    else if (_index > _running + 1)
    {
        --_index; // past STOPWATCH: the rest as if it weren't there
    }
    if (_index < _running)
    {
        return {TimerSlot::Running, _index};
    }
    if (_index == _running)
    {
        return {TimerSlot::New, 0};
    }
    return {TimerSlot::Recent, _index - _running - 1};
}

std::string formatLeft(double _s)
{
    const long s = _s <= 0.0 ? 0 : static_cast<long>(std::ceil(_s));
    char buf[32];
    if (s >= 3600)
    {
        std::snprintf(buf, sizeof buf, "%ld:%02ld:%02ld", s / 3600, (s / 60) % 60, s % 60);
    }
    else
    {
        std::snprintf(buf, sizeof buf, "%ld:%02ld", s / 60, s % 60);
    }
    return buf;
}

std::string formatLength(int _minutes)
{
    const int h = _minutes / 60;
    const int m = _minutes % 60;
    if (h == 0)
    {
        return std::to_string(m) + " min";
    }
    if (m == 0)
    {
        return std::to_string(h) + " h";
    }
    return std::to_string(h) + " h " + std::to_string(m) + " min";
}

int adjustMinutes(int _minutes, int _dir)
{
    // The size of the step depends on the side the press goes to: 10 up is
    // 15, 10 down is 9.
    const int at = _dir > 0 ? _minutes : _minutes - 1;
    const int step = at < 10 ? 1 : at < 60 ? 5 : 15;
    const int m = _minutes + (_dir > 0 ? step : _dir < 0 ? -step : 0);
    return std::clamp(m, 1, 24 * 60);
}

// Characters, not bytes: "·" is one on the screen and two in UTF-8.
static int width(const std::string &_s)
{
    int w = 0;
    for (const unsigned char c : _s)
    {
        if ((c & 0xC0) != 0x80)
        {
            ++w;
        }
    }
    return w;
}

std::string timerBar(const std::vector<Timer> &_timers, double _now, int _width)
{
    std::vector<Timer> t = _timers;
    sortSoonestFirst(t);
    std::string out;
    for (const Timer &x : t)
    {
        const std::string one = x.step + " " + formatLeft(x.endsAt - _now);
        const std::string next = out.empty() ? one : out + " · " + one;
        if (width(next) > _width)
        {
            break;
        }
        out = next;
    }
    return out;
}

std::string formatElapsed(double _s)
{
    const long s = _s <= 0.0 ? 0 : static_cast<long>(std::floor(_s));
    char buf[32];
    if (s >= 3600)
    {
        std::snprintf(buf, sizeof buf, "%ld:%02ld:%02ld", s / 3600, (s / 60) % 60, s % 60);
    }
    else
    {
        std::snprintf(buf, sizeof buf, "%ld:%02ld", s / 60, s % 60);
    }
    return buf;
}

std::string timerBar(const Stopwatch *_watch, const std::vector<Timer> &_timers, double _now,
                     int _width)
{
    if (_watch == nullptr)
    {
        return timerBar(_timers, _now, _width);
    }
    const std::string first = _watch->name + " +" + formatElapsed(_now - _watch->startedAt);
    if (width(first) > _width)
    {
        return "";
    }
    const std::string sep = " \xC2\xB7 ";
    const std::string rest = timerBar(_timers, _now, _width - width(first) - width(sep));
    return rest.empty() ? first : first + sep + rest;
}

std::string formatStopwatch(const Stopwatch *_watch)
{
    std::string out = "# stopwatch: started_at name\n";
    if (_watch != nullptr)
    {
        out += std::to_string(std::llround(_watch->startedAt)) + " " + _watch->name + "\n";
    }
    return out;
}

std::optional<Stopwatch> parseStopwatch(const std::string &_text)
{
    std::istringstream in(_text);
    std::string line;
    while (std::getline(in, line))
    {
        if (line.empty() || line[0] == '#')
        {
            continue;
        }
        std::istringstream ls(line);
        long long started = 0;
        if (!(ls >> started) || started <= 0)
        {
            continue;
        }
        Stopwatch w;
        w.startedAt = static_cast<double>(started);
        std::getline(ls >> std::ws, w.name);
        while (!w.name.empty() && (w.name.back() == '\r' || w.name.back() == ' '))
        {
            w.name.pop_back();
        }
        if (!w.name.empty())
        {
            return w;
        }
    }
    return std::nullopt;
}

// The text's letters one at a time: an ASCII byte, or a Latin letter of
// UTF-8's two-byte range (0xC3 and one, Æ Ø Å among them, not × or ÷);
// other bytes and letters (emoji, other scripts) are left out.
static std::vector<std::string> latinLetters(const std::string &_text)
{
    std::vector<std::string> out;
    for (std::size_t i = 0; i < _text.size(); ++i)
    {
        const auto c = static_cast<unsigned char>(_text[i]);
        if (c < 0x80)
        {
            out.emplace_back(1, _text[i]);
            continue;
        }
        std::size_t n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
        if (c == 0xC3 && i + 1 < _text.size())
        {
            const auto d = static_cast<unsigned char>(_text[i + 1]);
            if (d >= 0x80 && d <= 0xBF && d != 0x97 && d != 0xB7)
            {
                out.push_back(_text.substr(i, 2));
            }
        }
        i += n - 1;
    }
    return out;
}

// Letters joined back, single spaces, none at the ends, at most _max.
static std::string clipped(const std::vector<std::string> &_letters, std::size_t _max)
{
    std::vector<std::string> kept;
    for (const std::string &l : _letters)
    {
        if (l == " " && (kept.empty() || kept.back() == " "))
        {
            continue;
        }
        kept.push_back(l);
    }
    if (kept.size() > _max)
    {
        kept.resize(_max);
    }
    while (!kept.empty() && kept.back() == " ")
    {
        kept.pop_back();
    }
    std::string out;
    for (const std::string &l : kept)
    {
        out += l;
    }
    return out;
}

std::string timerTitle(const std::string &_text)
{
    std::vector<std::string> letters;
    for (const std::string &l : latinLetters(_text))
    {
        const auto c = static_cast<unsigned char>(l[0]);
        if (l.size() == 2 || std::isalnum(c) || c == '-')
        {
            letters.push_back(upperCase(l));
        }
        else if (c == ' ')
        {
            letters.push_back(" ");
        }
    }
    return clipped(letters, 16);
}

std::string timerMessage(const std::string &_text)
{
    std::vector<std::string> letters;
    for (const std::string &l : latinLetters(_text))
    {
        const auto c = static_cast<unsigned char>(l[0]);
        // A colon too ("7:45"): the files split a line at its first, which is
        // the title's, and a title has none.
        if (l.size() == 2 || std::isalnum(c) || std::strchr(".,!?'-:", c) != nullptr)
        {
            letters.push_back(l);
        }
        else if (std::isspace(c))
        {
            letters.push_back(" ");
        }
    }
    return clipped(letters, MESSAGE_MAX);
}

// The voice a file or a typed word names: "dk" (or "da") or "en", any case.
static std::optional<Voice> markerVoice(const std::string &_word)
{
    const std::string w = lowerCase(_word);
    if (w == "dk" || w == "da")
    {
        return Voice::Danish;
    }
    if (w == "en")
    {
        return Voice::English;
    }
    return std::nullopt;
}

// The word that mutes a timer, typed or in a file: "mute" or "muted".
static bool markerMuted(const std::string &_word)
{
    const std::string w = lowerCase(_word);
    return w == "mute" || w == "muted";
}

// After a step in the files: " [mute]" if it is muted, then " [dk]" or
// " [en]" if a voice was asked for.
static std::string marker(const std::optional<Voice> &_voice, bool _muted)
{
    return std::string(_muted ? " [mute]" : "") + (!_voice                    ? ""
                                                   : *_voice == Voice::Danish ? " [dk]"
                                                                              : " [en]");
}

// "<step> [mute] [dk]" back apart, once the message is off it: the
// brackets at its end, in either order, each once.
static void splitMarkers(std::string &_step, std::optional<Voice> &_voice, bool &_muted)
{
    for (int k = 0; k < 2; ++k)
    {
        const std::size_t open = _step.rfind(" [");
        if (open == std::string::npos || _step.back() != ']')
        {
            return;
        }
        const std::string word = _step.substr(open + 2, _step.size() - open - 3);
        if (!_muted && markerMuted(word))
        {
            _muted = true;
        }
        else if (!_voice && markerVoice(word))
        {
            _voice = markerVoice(word);
        }
        else
        {
            return;
        }
        _step.erase(open);
    }
}

// "<step>: <message>" back apart; a step alone has no colon.
static void splitMessage(std::string &_step, std::string &_message)
{
    const std::size_t colon = _step.find(':');
    if (colon == std::string::npos)
    {
        return;
    }
    _message = _step.substr(colon + 1);
    _step.erase(colon);
    while (!_step.empty() && _step.back() == ' ')
    {
        _step.pop_back();
    }
    _message.erase(0, _message.find_first_not_of(' ') == std::string::npos
                          ? _message.size()
                          : _message.find_first_not_of(' '));
}

std::string formatTimers(const std::vector<Timer> &_timers)
{
    std::string out = "# timers: length_s ends_at step\n";
    for (const Timer &t : _timers)
    {
        out += std::to_string(t.lengthS) + " " + std::to_string(std::llround(t.endsAt)) + " " +
               t.step + marker(t.voice, t.muted) + (t.message.empty() ? "" : ": " + t.message) +
               "\n";
    }
    return out;
}

std::vector<Timer> parseTimers(const std::string &_text)
{
    std::vector<Timer> out;
    std::istringstream in(_text);
    std::string line;
    while (std::getline(in, line))
    {
        if (line.empty() || line[0] == '#')
        {
            continue;
        }
        std::istringstream ls(line);
        Timer t;
        long long ends = 0;
        if (!(ls >> t.lengthS >> ends) || t.lengthS <= 0)
        {
            continue;
        }
        std::getline(ls >> std::ws, t.step);
        while (!t.step.empty() && (t.step.back() == '\r' || t.step.back() == ' '))
        {
            t.step.pop_back();
        }
        splitMessage(t.step, t.message);
        splitMarkers(t.step, t.voice, t.muted);
        if (t.step.empty())
        {
            continue;
        }
        t.endsAt = static_cast<double>(ends);
        out.push_back(t);
    }
    return out;
}

std::vector<RecentTimer> addRecent(std::vector<RecentTimer> _recents, const RecentTimer &_r)
{
    _recents.erase(std::remove_if(_recents.begin(), _recents.end(), [&](const RecentTimer &_x)
                                  { return _x.title == _r.title && _x.minutes == _r.minutes; }),
                   _recents.end());
    _recents.insert(_recents.begin(), _r);
    if (_recents.size() > MAX_RECENTS)
    {
        _recents.resize(MAX_RECENTS);
    }
    return _recents;
}

std::string formatRecents(const std::vector<RecentTimer> &_recents)
{
    std::string out = "# recent timers: minutes title\n";
    for (const RecentTimer &r : _recents)
    {
        out += std::to_string(r.minutes) + " " + r.title + marker(r.voice, r.muted) +
               (r.message.empty() ? "" : ": " + r.message) + "\n";
    }
    return out;
}

std::vector<RecentTimer> parseRecents(const std::string &_text)
{
    std::vector<RecentTimer> out;
    std::istringstream in(_text);
    std::string line;
    while (std::getline(in, line) && out.size() < MAX_RECENTS)
    {
        if (line.empty() || line[0] == '#')
        {
            continue;
        }
        std::istringstream ls(line);
        RecentTimer r;
        if (!(ls >> r.minutes) || r.minutes <= 0)
        {
            continue;
        }
        std::getline(ls >> std::ws, r.title);
        while (!r.title.empty() && (r.title.back() == '\r' || r.title.back() == ' '))
        {
            r.title.pop_back();
        }
        splitMessage(r.title, r.message);
        splitMarkers(r.title, r.voice, r.muted);
        if (!r.title.empty())
        {
            out.push_back(r);
        }
    }
    return out;
}

// Minutes in "80" or "1:20"; nothing for a word. Too many digits is a time
// too long, for the usage to say so, not a title.
static std::optional<int> timeIn(const std::string &_word)
{
    const auto digits = [](const std::string &_s)
    {
        return !_s.empty() &&
               std::all_of(_s.begin(), _s.end(), [](unsigned char _c) { return std::isdigit(_c); });
    };
    if (digits(_word))
    {
        return _word.size() > 5 ? 100000 : std::stoi(_word);
    }
    const std::size_t colon = _word.find(':');
    if (colon == std::string::npos || colon == 0 || colon > 2)
    {
        return std::nullopt;
    }
    const std::string h = _word.substr(0, colon);
    const std::string m = _word.substr(colon + 1);
    if (!digits(h) || !digits(m) || m.size() != 2 || std::stoi(m) > 59)
    {
        return std::nullopt;
    }
    return std::stoi(h) * 60 + std::stoi(m);
}

TimerRequest timerRequest(const std::vector<std::string> &_args)
{
    TimerRequest r;
    std::size_t k = 0;
    for (; k < _args.size(); ++k)
    {
        const std::optional<int> t = timeIn(_args[k]);
        if (!t)
        {
            break;
        }
        r.minutes = *t;
    }
    // The title ends at the first colon, with a space after it or not
    // ("skole: Nu", "skole:Nu"); what follows it is the message.
    std::vector<std::string> title;
    for (; k < _args.size(); ++k)
    {
        const std::string &w = _args[k];
        const std::size_t colon = w.find(':');
        if (colon == std::string::npos)
        {
            title.push_back(w);
            continue;
        }
        if (colon > 0)
        {
            title.push_back(w.substr(0, colon));
        }
        r.message = w.substr(colon + 1);
        ++k;
        break;
    }
    // The voice's word, first in the name or last ("da foccacia",
    // "foccacia dk"), and the word that mutes it ("mute pizza", "skole dk
    // mute"): one of each is taken, from either end, in either order.
    for (int k = 0; k < 2 && !title.empty(); ++k)
    {
        const bool first =
            (!r.muted && markerMuted(title.front())) || (!r.voice && markerVoice(title.front()));
        const bool last =
            (!r.muted && markerMuted(title.back())) || (!r.voice && markerVoice(title.back()));
        if (!first && !last)
        {
            break;
        }
        const std::string word = first ? title.front() : title.back();
        if (!r.muted && markerMuted(word))
        {
            r.muted = true;
        }
        else
        {
            r.voice = markerVoice(word);
        }
        title.erase(first ? title.begin() : title.end() - 1);
    }
    for (const std::string &w : title)
    {
        r.title += (r.title.empty() ? "" : " ") + w;
    }
    for (; k < _args.size(); ++k)
    {
        r.message += (r.message.empty() ? "" : " ") + _args[k];
    }
    return r;
}

} // namespace kitchen
