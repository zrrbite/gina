#pragma once

/*
 * Taps from a touchscreen read straight from Linux's evdev, for a console on
 * the kernel's text console (the office Pi has no desktop, so no terminal turns
 * touch into clicks). One tap per touch-down; where on the screen doesn't
 * matter yet, since a tap anywhere does the next thing.
 *
 * Reading /dev/input needs the `input` group, not root. Off Linux there is no
 * touchscreen and openTouchscreen gives nullptr.
 */

#include <memory>
#include <string>

namespace gina
{

class Touchscreen
{
public:
    virtual ~Touchscreen() = default;
    // Touch-downs since the last call. Never blocks.
    virtual int taps() = 0;
    virtual const std::string &name() const = 0;
};

// _device: "auto" (the first /dev/input/event* that reports BTN_TOUCH) or a
// path. nullptr when there's none; _problem then says why, or is empty when
// there's just no touchscreen here.
std::unique_ptr<Touchscreen> openTouchscreen(const std::string &_device, std::string &_problem);

} // namespace gina
