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
 * to say otherwise and hasn't. That took her 42 to 59 s in all 54
 * connections logged by 2026-12-25; the wait is three times that, because a
 * false 100 is worse than an old level for a while longer.
 *
 * A level is only as good as the link it came over. She goes on draining when
 * she is let go of, and nobody hears it: on 2026-12-11 the 27 % on the screen
 * was 11 hours old and she was at 0. So a level from an earlier connection is
 * still told, but as an old one.
 */

namespace gina
{

class BatteryLevel
{
public:
    // How long after a read a notification may still be on its way.
    static constexpr double SETTLE_S = 180.0;

    // The level read on connecting, at _t seconds.
    void read(int _percent, double _t);

    // A level the Gina sent of her own accord.
    void notified(int _percent);

    // The link is gone, or let go of, at _t.
    void lost(double _t);

    // The level to show at _now, or -1 before anything is known: a notified
    // level, or else a read that nothing has contradicted for SETTLE_S.
    int percent(double _now) const;

    // Whether that level is from an earlier connection, and for how long
    // nothing has been heard of it.
    bool isOld(double _now) const;
    double age(double _now) const;

private:
    // The read has stood long enough to be the level.
    bool readStands(double _now) const;

    int percent_ = -1;
    int read_ = -1; // on this connection, until she says otherwise
    double readAt_ = 0.0;
    bool old_ = false;
    double heardAt_ = 0.0; // when an old level was last known to be so
};

// How much is left, for the colour it is shown in.
enum class BatteryState
{
    Low,    // charge it
    Medium, // under 50 %
    Good
};

// Where red starts. The Gina's last quarter goes faster than the rest: 43 to
// 27 % took her 21 hours and 27 to 0 at most 11 (9 to 11 December 2026).
constexpr int LOW_UNDER = 20;
constexpr int SCALE_LOW_UNDER = 30;

BatteryState batteryState(int _percent, int _lowUnder = LOW_UNDER);

// How many of a bar's _cells are lit at _percent: in proportion, but never
// none while there is charge left, and never all of them short of 100 %.
int batteryCells(int _percent, int _cells);

} // namespace gina
