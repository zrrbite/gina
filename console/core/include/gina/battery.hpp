#pragma once

/*
 * Which battery figure to believe.
 *
 * The Gina's battery level comes two ways: read once on connecting, and
 * notified when it changes. The read right after connecting has been seen to
 * say 100 when the battery was nowhere near it (docs/protocol.md: the first
 * capture read 100 and was notified 97 a minute later), so a notified level
 * is the measurement. Live on 2026-11-30 the read said 100 and the Gina
 * notified 74 a minute later, so a read is only shown once she has had time
 * to say otherwise and hasn't.
 */

namespace gina
{

class BatteryLevel
{
public:
    // How long after a read a notification may still be on its way.
    static constexpr double SETTLE_S = 120.0;

    // The level read on connecting, at _t seconds.
    void read(int _percent, double _t);

    // A level the Gina sent of her own accord.
    void notified(int _percent);

    // The level to show at _now, or -1 before anything is known: a notified
    // level, or else a read that nothing has contradicted for SETTLE_S.
    int percent(double _now) const;

private:
    int percent_ = -1;
    bool measured_ = false;
    double readAt_ = 0.0;
};

// How much is left, for the colour it is shown in.
enum class BatteryState
{
    Low,    // under 20 %: charge it
    Medium, // under 50 %
    Good
};

BatteryState batteryState(int _percent);

// How many of a bar's _cells are lit at _percent: in proportion, but never
// none while there is charge left, and never all of them short of 100 %.
int batteryCells(int _percent, int _cells);

} // namespace gina
