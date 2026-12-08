/*
 * A brew without a Gina: what the scale would send during a pour-over, at
 * the real calibration, with the real noise and the real glitch rhythm.
 *
 * The timeline follows the Pour-over profile so it can be walked through:
 * coffee at 4 s, the bloom from 12 s, 150 g by about 1:15 on the brew clock,
 * all 250 g in at about 1:44 (on time for the pour goal), then nothing changes -- on the Gina the
 * drawdown doesn't show, because the carafe is on the scale too.
 */

#include "gina/decode.hpp"
#include "source.hpp"

#include <cmath>
#include <utility>

namespace gina
{

namespace
{

constexpr uint32_t EMPTY_COUNTS = 26944; // the empty Gina, from the first capture
constexpr double COFFEE_G = 15.4;

// (demo seconds, grams on the scale above empty), joined by straight lines.
const std::pair<double, double> TIMELINE[] = {
    {0, 0},
    {4, 0},
    {6, COFFEE_G},
    {12, COFFEE_G},
    {17, COFFEE_G + 30}, // the bloom
    {52, COFFEE_G + 30}, // ...until 0:40 on the brew clock
    {80, COFFEE_G + 150},
    {85, COFFEE_G + 150},
    {117, COFFEE_G + 251}, // a gram over: green, not red; all in at about 1:44
};

double gramsAt(double _t)
{
    const auto n = std::size(TIMELINE);
    if (_t <= TIMELINE[0].first)
    {
        return TIMELINE[0].second;
    }
    for (std::size_t i = 1; i < n; ++i)
    {
        const auto &[t1, g1] = TIMELINE[i];
        if (_t <= t1)
        {
            const auto &[t0, g0] = TIMELINE[i - 1];
            return g0 + (g1 - g0) * (_t - t0) / (t1 - t0);
        }
    }
    return TIMELINE[n - 1].second;
}

class DemoSource : public Source
{
public:
    explicit DemoSource(double _speed) : speed_(_speed > 0 ? _speed : 1.0) {}

    double clock(double _real) const override
    {
        return _real * speed_;
    }

    std::vector<Event> poll(double _now) override
    {
        std::vector<Event> out;
        if (!started_)
        {
            started_ = true;
            out.push_back({Event::Kind::Connected, 0, "demo Gina", _now});
            out.push_back({Event::Kind::Calibration, DEFAULT_COUNTS_PER_KG, "", _now});
            out.push_back({Event::Kind::Battery, 88, "", _now});
            startedAt_ = _now;
            nextPods_ = _now + 2.0;
        }
        // AirPods nearby: the owner's, in their case and charging, heard
        // every half minute; and someone's AirPods 4, heard once.
        if (_now >= nextPods_)
        {
            nextPods_ = _now + 30.0;
            out.push_back(heard(OWNERS_AIRPODS, _now));
        }
        if (!othersHeard_ && _now >= startedAt_ + 3.0)
        {
            othersHeard_ = true;
            out.push_back(heard(SOMEONES_AIRPODS_4, _now));
        }
        // Scanning: two made-up scales, the second a little later, each
        // advertising about once a second.
        if (scanning_ && scanFrom_ < 0.0)
        {
            scanFrom_ = _now;
            nextAdvert_ = _now + 0.5;
        }
        if (scanning_ && _now >= nextAdvert_)
        {
            nextAdvert_ = _now + 1.0;
            out.push_back({Event::Kind::Found, 0, "GINA1379", _now, "demo-1"});
            if (_now - scanFrom_ >= 2.0)
            {
                out.push_back({Event::Kind::Found, 0, "GINA0042", _now, "demo-2"});
            }
        }
        // One sample per 0.1 demo seconds, as the Gina sends them.
        while (nextSample_ <= _now)
        {
            out.push_back({Event::Kind::Weight, sample(nextSample_), "", nextSample_});
            nextSample_ += 0.1;
            ++n_;
        }
        return out;
    }

    void setScanning(bool _scanning) override
    {
        if (_scanning && !scanning_)
        {
            scanFrom_ = -1.0; // dated at the next poll
        }
        scanning_ = _scanning;
    }

private:
    // Captured from the owner's AirPods Pro 3, 2026-12-08: pods 100 % and
    // charging, the case 40 %. And a made-up AirPods 4: 60 % and 70 %, out of
    // their case.
    static constexpr uint8_t OWNERS_AIRPODS[] = {
        0x07, 0x19, 0x01, 0x27, 0x20, 0x75, 0xaa, 0xb4, 0x39, 0x00, 0x08, 0x58, 0xe4, 0xe4,
        0x31, 0x6c, 0x3d, 0x8e, 0xba, 0x40, 0x17, 0x62, 0x11, 0x25, 0x5e, 0x04, 0x6d};
    static constexpr uint8_t SOMEONES_AIRPODS_4[] = {
        0x07, 0x19, 0x01, 0x19, 0x20, 0x75, 0x76, 0x0f, 0x39, 0x00, 0x08, 0x58, 0xe4, 0xe4,
        0x31, 0x6c, 0x3d, 0x8e, 0xba, 0x40, 0x17, 0x62, 0x11, 0x25, 0x5e, 0x04, 0x6d};

    template <std::size_t N>
    static Event heard(const uint8_t (&_bytes)[N], double _t)
    {
        Event e{Event::Kind::Heard, 0, "", _t};
        e.bytes.assign(_bytes, _bytes + N);
        return e;
    }

    uint32_t sample(double _t) const
    {
        // A one-sample glitch about every 27 s, alternating high and low.
        if (n_ > 0 && n_ % 270 == 0)
        {
            return (n_ / 270) % 2 == 1 ? 37767u : 2994u;
        }
        const double noise = std::sin(_t * 7.3) * 1.5 + std::sin(_t * 2.1) * 1.0;
        const double counts = EMPTY_COUNTS + gramsAt(_t) * DEFAULT_COUNTS_PER_KG / 1000.0 + noise;
        return static_cast<uint32_t>(std::lround(counts));
    }

    double speed_;
    bool started_ = false;
    double nextSample_ = 0.0;
    long n_ = 0;
    bool scanning_ = false;
    double startedAt_ = 0.0;
    double nextPods_ = 0.0;
    bool othersHeard_ = false;
    double scanFrom_ = -1.0;
    double nextAdvert_ = 0.0;
};

} // namespace

std::unique_ptr<Source> makeDemoSource(double _speed)
{
    return std::make_unique<DemoSource>(_speed);
}

} // namespace gina
