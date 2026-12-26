#pragma once

/*
 * When to ask for something the top bar shows and somebody else knows: the
 * weather, the proofing box's temperature.
 */

namespace kitchen
{

// On a clock no change of the time of day moves (the console's seconds
// since it started). At the start, then every _everyS, one ask at a time;
// _retryS after a failure. An answer is shown for _freshS after it came.
class AskSchedule
{
public:
    AskSchedule(double _everyS, double _retryS, double _freshS)
        : everyS_(_everyS), retryS_(_retryS), freshS_(_freshS)
    {
    }

    bool due(double _now) const;
    void asked(double _now);
    void answered(double _now, bool _ok);
    bool fresh(double _now) const;
    // Somebody else to ask: ask at once, and the old one's answer is gone.
    // An ask still out is the old one's; its answer isn't this schedule's.
    void reset();

private:
    double everyS_;
    double retryS_;
    double freshS_;
    bool asking_ = false;
    double next_ = 0.0;
    bool have_ = false;
    double at_ = 0.0;
};

} // namespace kitchen
