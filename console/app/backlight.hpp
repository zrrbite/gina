#pragma once

/*
 * The display's backlight, through Linux's /sys/class/backlight/<dev>/bl_power
 * (0 on, 1 off). On the office Pi that is rpi_backlight. Writing it needs
 * permission (a udev rule giving the video group write access); without it,
 * or without a backlight at all (the Mac), the console blanks the screen
 * instead and says why once.
 */

#include <string>

namespace gina
{

class Backlight
{
public:
    // _setting: "auto" (the single entry under _root), "none", or a
    // backlight directory. _root is a parameter for the tests.
    // Switches the backlight on, if it can.
    explicit Backlight(const std::string &_setting,
                       const std::string &_root = "/sys/class/backlight");
    ~Backlight(); // leaves the backlight on, whatever state it was in

    Backlight(const Backlight &) = delete;
    Backlight &operator=(const Backlight &) = delete;

    bool usable() const;
    // Why it isn't usable, for the status line; empty when it is, or when
    // there's simply no backlight here.
    const std::string &problem() const;

    // Writes bl_power when it changes. Nothing when not usable.
    void set(bool _on);

private:
    std::string powerPath_;
    std::string problem_;
    bool usable_ = false;
    int state_ = -1; // last written: 1 on, 0 off, -1 not yet
};

} // namespace gina
