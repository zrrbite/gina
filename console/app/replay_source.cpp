/*
 * A capture played back: the events of a tools/log_session.py CSV, at the
 * times they were recorded, sped up if asked.
 */

#include "source.hpp"

#include <utility>

namespace gina
{

namespace
{

class ReplaySource : public Source
{
public:
    ReplaySource(std::vector<CaptureEvent> _events, std::string _name, double _speed)
        : events_(std::move(_events)), name_(std::move(_name)), speed_(_speed > 0 ? _speed : 1.0)
    {
    }

    double clock(double _real) const override
    {
        return _real * speed_;
    }

    // The capture's times, shifted so its first event is at zero.
    std::vector<Event> poll(double _now) override
    {
        std::vector<Event> out;
        if (!started_)
        {
            started_ = true;
            out.push_back({Event::Kind::Connected, 0, "replay " + name_, _now});
            t0_ = events_.empty() ? 0.0 : events_.front().t;
        }
        while (next_ < events_.size() && events_[next_].t - t0_ <= _now)
        {
            const CaptureEvent &e = events_[next_++];
            const double t = e.t - t0_;
            switch (e.kind)
            {
            case CaptureEvent::Kind::Weight:
                out.push_back({Event::Kind::Weight, e.value, "", t});
                break;
            case CaptureEvent::Kind::Calibration:
                out.push_back({Event::Kind::Calibration, e.value, "", t});
                break;
            case CaptureEvent::Kind::Battery:
                out.push_back({Event::Kind::Battery, e.value, "", t});
                break;
            }
        }
        if (next_ >= events_.size() && !ended_)
        {
            ended_ = true;
            out.push_back({Event::Kind::Status, 0, "replay " + name_ + " (ended)", _now});
        }
        return out;
    }

private:
    std::vector<CaptureEvent> events_;
    std::string name_;
    double speed_;
    bool started_ = false;
    bool ended_ = false;
    double t0_ = 0.0;
    std::size_t next_ = 0;
};

} // namespace

std::unique_ptr<Source> makeReplaySource(std::vector<CaptureEvent> _events, std::string _name,
                                         double _speed)
{
    return std::make_unique<ReplaySource>(std::move(_events), std::move(_name), _speed);
}

} // namespace gina
