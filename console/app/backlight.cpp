#include "backlight.hpp"

#include <filesystem>
#include <fstream>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

namespace gina
{

Backlight::Backlight(const std::string &_setting, const std::string &_root)
{
    if (_setting == "none")
    {
        return;
    }
    fs::path dir;
    if (_setting == "auto")
    {
        std::error_code ec;
        std::vector<fs::path> found;
        for (const auto &e : fs::directory_iterator(_root, ec))
        {
            found.push_back(e.path());
        }
        if (found.empty())
        {
            return; // no backlight here (the Mac): blanking it is
        }
        if (found.size() > 1)
        {
            problem_ = "several backlights under " + _root + ": /set backlight <path> picks one";
            return;
        }
        dir = found.front();
    }
    else
    {
        dir = _setting;
    }
    powerPath_ = (dir / "bl_power").string();
    // Opening for writing is the permission check; a sysfs file ignores the
    // truncation.
    std::ofstream probe(powerPath_, std::ios::out | std::ios::app);
    if (!probe)
    {
        problem_ = "can't write " + powerPath_ +
                   ", so the screen blanks but stays lit (needs the udev rule)";
        return;
    }
    usable_ = true;
    // A restart kills the last console without its destructor, so it may
    // have left the screen dark; this one starts awake.
    set(true);
}

Backlight::~Backlight()
{
    if (usable_ && state_ == 0)
    {
        set(true);
    }
}

bool Backlight::usable() const
{
    return usable_;
}

const std::string &Backlight::problem() const
{
    return problem_;
}

void Backlight::set(bool _on)
{
    const int want = _on ? 1 : 0;
    if (!usable_ || state_ == want)
    {
        return;
    }
    std::ofstream out(powerPath_, std::ios::out | std::ios::trunc);
    out << (_on ? "0" : "1"); // bl_power: 0 is on
    state_ = want;
}

} // namespace gina
