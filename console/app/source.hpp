#pragma once

/*
 * Where readings come from: the Gina over Bluetooth, a replayed capture, or a
 * built-in demo brew. The console polls a Source once per frame and handles
 * whatever happened since; it never learns which kind it is talking to.
 */

#include "gina/capture.hpp"

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace gina
{

struct Event
{
    enum class Kind
    {
        Status,    // text: what the link is doing ("scanning for a Gina")
        Connected, // text: the device's name
        Disconnected,
        Weight,      // value: raw counts from 0x91341522
        Calibration, // value: counts per kg from 0x91341523
        Battery,     // value: percent; text: "read" for the read on connecting,
                     // empty for a level the Gina notified
        Found,       // while scanning: a compatible scale advertised. text: its
                     // name, id: what choose() takes to connect to it
        Heard,       // while listening: AirPods said their battery. bytes:
                     // Apple's manufacturer data after the company ID
        Leftover     // let go, and the kernel had kept the link all the same:
                     // the source ended it (links.hpp)
    };
    Event() = default;
    Event(Kind _kind, uint32_t _value, std::string _text, double _t = 0.0, std::string _id = {})
        : kind(_kind), value(_value), text(std::move(_text)), t(_t), id(std::move(_id))
    {
    }

    Kind kind = Kind::Status;
    uint32_t value = 0;
    std::string text;
    double t = 0.0;             // when it happened, on the source's clock
    std::string id;             // Found: the scale's address, or the Mac's identifier for it
    std::vector<uint8_t> bytes; // Heard: what was heard, for gina::decodePods()
};

class Source
{
public:
    virtual ~Source() = default;

    // The source's clock at _real seconds since the console started. Live it
    // is the same; a demo or replay at 10x runs ten times as fast, and the
    // brew clock runs on it, so a sped-up brew is sped up throughout.
    virtual double clock(double _real) const
    {
        return _real;
    }

    // While inactive, a live link lets go of the Gina and doesn't reconnect
    // until active again: the console's screen is asleep, and a connected
    // Gina streams weight ten times a second, which costs her battery. A demo
    // or a replay has no Gina to spare, so it ignores this.
    virtual void setActive(bool _active)
    {
        (void)_active;
    }

    // Look for compatible scales, reporting each as a Found event: the
    // "which scale?" screen is up. A link that is up stays up meanwhile; no
    // new one is made until the scan ends. A demo makes some scales up.
    virtual void setScanning(bool _scanning)
    {
        (void)_scanning;
    }

    // Listen for AirPods saying their battery, reporting each as a Heard
    // event, in the background: around the scale's link, never in the way of
    // connecting to it. Only listening: nothing is sent to anything heard.
    virtual void setListening(bool _listening)
    {
        (void)_listening;
    }

    // The scale to connect to from now on, by a Found event's id. Empty: none.
    virtual void choose(const std::string &_id)
    {
        (void)_id;
    }

    // Why this source can't look for scales, if it can't; shown on the
    // "which scale?" screen in place of the list.
    virtual std::string scanProblem() const
    {
        return {};
    }

    // Everything that happened up to _now on the source's clock, each event
    // stamped with its own time: a sped-up source delivers several samples per
    // frame, and the dose's steadiness is judged on their times, not the frame's.
    virtual std::vector<Event> poll(double _now) = 0;
};

// For sources whose events arrive on another thread (Core Bluetooth's queue).
class EventQueue
{
public:
    void push(Event _e)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        events_.push_back(std::move(_e));
    }

    std::vector<Event> drain()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Event> out;
        out.swap(events_);
        return out;
    }

private:
    std::mutex mutex_;
    std::vector<Event> events_;
};

// A pour-over brew from tare to drawdown, glitches included, at _speed times
// real time.
std::unique_ptr<Source> makeDemoSource(double _speed);

// A capture from tools/log_session.py, at _speed times real time.
std::unique_ptr<Source> makeReplaySource(std::vector<CaptureEvent> _events, std::string _name,
                                         double _speed);

// The live scale: _id is the one to connect to, as choose() takes it, or
// empty for none yet. On macOS over Core Bluetooth, by the Mac's identifier
// for it; on Linux over an L2CAP socket, by its Bluetooth address. Both
// reconnect on their own, and both list the scales in range while scanning.
std::unique_ptr<Source> makeBleSource(const std::string &_id);

} // namespace gina
