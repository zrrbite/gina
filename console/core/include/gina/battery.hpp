#pragma once

/*
 * Which battery figure to believe.
 *
 * The Gina's battery level comes two ways: read once on connecting, and
 * notified when it changes. The read right after connecting has been seen to
 * say 100 when the battery was nowhere near it (docs/protocol.md: the first
 * capture read 100 and was notified 97 a minute later), so a notified level
 * is the measurement, and a read only stands in until there is one.
 */

namespace gina
{

class BatteryLevel
{
public:
    // The level read on connecting.
    void read(int _percent);

    // A level the Gina sent of her own accord.
    void notified(int _percent);

    // The level to show, or -1 before anything is known.
    int percent() const;

private:
    int percent_ = -1;
    bool measured_ = false;
};

} // namespace gina
