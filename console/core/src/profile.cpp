#include "gina/profile.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace gina
{

namespace
{

constexpr double EPS = 1e-9;

Step valve(int _closedPct)
{
    Step s;
    s.action = Action::Valve;
    s.closedPct = _closedPct;
    return s;
}

Step pour(double _toG, double _byS = -1, const char *_label = "")
{
    Step s;
    s.action = Action::Pour;
    s.toG = _toG;
    s.byS = _byS;
    s.label = _label;
    return s;
}

Step wait(double _untilS)
{
    Step s;
    s.action = Action::Wait;
    s.untilS = _untilS;
    return s;
}

Step simple(Action _a)
{
    Step s;
    s.action = _a;
    return s;
}

Profile make(const char *_name, const char *_method, const char *_grind, std::vector<Step> _steps)
{
    Profile p;
    p.name = _name;
    p.method = _method;
    p.grind = _grind;
    p.steps = std::move(_steps);
    return p;
}

std::string lower(std::string _s)
{
    std::transform(_s.begin(), _s.end(), _s.begin(),
                   [](unsigned char _c) { return static_cast<char>(std::tolower(_c)); });
    return _s;
}

std::string grams(double _g)
{
    char buf[32];
    if (std::fabs(_g - std::round(_g)) < EPS)
    {
        std::snprintf(buf, sizeof buf, "%.0f", _g);
    }
    else
    {
        std::snprintf(buf, sizeof buf, "%.1f", _g);
    }
    return buf;
}

} // namespace

// The starter set, step for step as docs/brew-profiles.md lists it. Times are
// brew-clock seconds: 0:40 is 40, 3:30 is 210.
const std::vector<Profile> &builtinProfiles()
{
    static const std::vector<Profile> all = {
        make("Pour-over", "pour-over", "medium-fine",
             {valve(0), pour(30, -1, "bloom"), wait(40), pour(150, 75), pour(250, 120),
              simple(Action::Drawdown)}),
        make("Full immersion", "immersion", "medium",
             {valve(100), pour(250), simple(Action::Stir), wait(210), valve(0),
              simple(Action::Drawdown)}),
        make("Hybrid: immersion first", "hybrid", "medium-fine",
             {valve(100), pour(125), simple(Action::Stir), wait(90), valve(0),
              pour(250, 150, "slowly"), simple(Action::Drawdown)}),
        make("Hybrid: pour-over first", "hybrid", "medium",
             {valve(0), pour(30, -1, "bloom"), wait(30), pour(100, 50), valve(100), pour(250),
              wait(150), valve(0), simple(Action::Drawdown)}),
    };
    return all;
}

const Profile *findProfile(const std::string &_key)
{
    std::string key = _key;
    key.erase(0, key.find_first_not_of(" \t"));
    key.erase(key.find_last_not_of(" \t") + 1);
    if (key.empty())
    {
        return nullptr;
    }
    const auto &all = builtinProfiles();
    if (std::all_of(key.begin(), key.end(), [](unsigned char _c) { return std::isdigit(_c); }))
    {
        const long n = std::strtol(key.c_str(), nullptr, 10);
        if (n >= 1 && n <= static_cast<long>(all.size()))
        {
            return &all[static_cast<std::size_t>(n - 1)];
        }
        return nullptr;
    }
    const std::string want = lower(key);
    for (const Profile &p : all)
    {
        if (lower(p.name).compare(0, want.size(), want) == 0)
        {
            return &p;
        }
    }
    return nullptr;
}

bool pourIsTimed(const Profile *_profile)
{
    return _profile == nullptr || _profile->method == "pour-over";
}

bool endsOnTap(const Step &_step)
{
    return _step.action != Action::Pour && _step.action != Action::Wait;
}

std::string clockLabel(double _seconds)
{
    const long total = _seconds > 0 ? static_cast<long>(std::floor(_seconds)) : 0;
    char buf[32];
    std::snprintf(buf, sizeof buf, "%ld:%02ld", total / 60, total % 60);
    return buf;
}

std::string describe(const Step &_step)
{
    switch (_step.action)
    {
    case Action::Valve:
        if (_step.closedPct <= 0)
        {
            return "Open the valve";
        }
        if (_step.closedPct >= 100)
        {
            return "Close the valve";
        }
        return "Set the valve to " + std::to_string(_step.closedPct) + " % closed";
    case Action::Pour:
    {
        std::string s = "Pour to " + grams(_step.toG) + " g";
        if (_step.byS >= 0)
        {
            s += " by " + clockLabel(_step.byS);
        }
        if (!_step.label.empty())
        {
            s += (_step.byS >= 0 ? ", " : ": ") + _step.label;
        }
        return s;
    }
    case Action::Wait:
        return "Wait until " + clockLabel(_step.untilS);
    case Action::Stir:
        return "Stir";
    case Action::Drawdown:
        return "Drawdown: let it drain";
    case Action::Note:
        return _step.label;
    }
    return std::string();
}

ProfileRunner::ProfileRunner(const Profile *_profile) : profile_(_profile) {}

const Profile *ProfileRunner::profile() const
{
    return profile_;
}

void ProfileRunner::reset()
{
    index_ = 0;
}

void ProfileRunner::update(double _water, double _elapsed, bool _clockRunning, double _toleranceG)
{
    if (profile_ == nullptr)
    {
        return;
    }
    const auto &steps = profile_->steps;
    while (index_ < steps.size())
    {
        const Step &s = steps[index_];
        const bool poured = s.action == Action::Pour && _water >= s.toG - _toleranceG - EPS;
        const bool waited = s.action == Action::Wait && _clockRunning && _elapsed >= s.untilS - EPS;
        if (!poured && !waited)
        {
            break;
        }
        ++index_;
    }
}

bool ProfileRunner::confirm()
{
    if (!waitingForTap())
    {
        return false;
    }
    ++index_;
    return true;
}

bool ProfileRunner::waitingForTap() const
{
    return profile_ != nullptr && index_ < profile_->steps.size() &&
           endsOnTap(profile_->steps[index_]);
}

bool ProfileRunner::done() const
{
    return profile_ != nullptr && index_ >= profile_->steps.size();
}

std::size_t ProfileRunner::index() const
{
    return index_;
}

double ProfileRunner::target(double _freeTarget) const
{
    if (profile_ == nullptr)
    {
        return _freeTarget;
    }
    const auto &steps = profile_->steps;
    const std::size_t at = std::min(index_, steps.size());
    if (at < steps.size() && steps[at].action == Action::Pour)
    {
        return steps[at].toG;
    }
    for (std::size_t i = at; i-- > 0;)
    {
        if (steps[i].action == Action::Pour)
        {
            return steps[i].toG;
        }
    }
    for (std::size_t i = at; i < steps.size(); ++i)
    {
        if (steps[i].action == Action::Pour)
        {
            return steps[i].toG;
        }
    }
    return profile_->waterG;
}

} // namespace gina
