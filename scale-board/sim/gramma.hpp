#pragma once

/*
 * Gramma without the hardware: what is on the platform in, the messages she
 * would send out. The same code runs in the tests, behind the real
 * gina-console (pretend_gramma.cpp) and in the browser (web.cpp).
 *
 *   load -> the platform and cell, a stiff spring that rings a little
 *        -> creep and warmth, which move the reading slowly
 *        -> the ADS1232: gain 128, 80 a second, its fourth-order filter, noise
 *        -> the firmware: eight readings averaged, ten 13-byte messages a second
 *
 * Marked (datasheet): from the maker. Marked (guess): nobody has measured it,
 * and the bench test in scale-board/layout-and-bring-up.md will.
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <optional>
#include <random>

namespace sim
{

struct Cell
{
    double fullG = 5000.0;
    double mvPerV = 2.0;
    double creepPct = 0.0167;    // of the load, at its worst...
    double creepTauS = 600.0;    // ...95 % of it within three of these
    double zeroPctPer10C = 0.02; // of full scale, per 10 degrees
    double bendMm = 0.5;         // at full load (guess)
};

// Sauter CP 5-3P1 (datasheet: 0.0167 % in 30 min, 0.02 % per 10 degrees).
inline Cell goodCell()
{
    return {};
}

// A TAL220-class hobby cell: 1 mV/V, 0.05 % in 3 min (datasheet); its drift
// with warmth is a guess.
inline Cell hobbyCell()
{
    return {5000.0, 1.0, 0.05, 60.0, 0.1, 0.5};
}

struct Reading
{
    double t = 0.0; // when the firmware sent it
    std::array<uint8_t, 13> bytes{};
};

class Gramma
{
public:
    static constexpr int SPS = 80;
    static constexpr int SUB = 64; // steps of the platform to one conversion
    static constexpr double DT = 1.0 / (SPS * SUB);
    static constexpr double SUPPLY_V = 3.3;
    static constexpr double GAIN = 128.0;
    static constexpr double NOISE_NV = 48.0;     // rms, gain 128, 80 a second (datasheet)
    static constexpr double ADC_NV_PER_C = 10.0; // zero drift, typical (datasheet)
    static constexpr double PLATFORM_KG = 0.7;   // plate, glass, metal (guess)
    static constexpr double DAMPING = 0.04;      // of critical (guess)
    static constexpr int AVERAGE = 8;

    explicit Gramma(const Cell &_cell = goodCell(), uint32_t _seed = 1) : cell_(_cell), rng_(_seed)
    {
    }

    // What is on the platform, the shaking from water landing in it (rms, as
    // grams), and how much warmer the cell is than when it was calibrated.
    void load(double _g)
    {
        loadG_ = _g;
    }
    void splash(double _rmsG)
    {
        splashG_ = _rmsG;
    }
    void warmer(double _c)
    {
        warmC_ = _c;
    }

    // A tare by a paired phone: the net weight's, never the gross one's.
    void tare()
    {
        tareMg_ = grossMg_;
    }

    double now() const
    {
        return static_cast<double>(steps_) * DT;
    }
    double noiseG() const // rms, one conversion
    {
        return NOISE_NV * 1e-9 / voltsPerG();
    }

    // One step of DT. A message, ten times a second.
    std::optional<Reading> step()
    {
        ++steps_;
        platform();
        const auto counts = convert();
        return counts ? firmware(*counts) : std::nullopt;
    }

private:
    double voltsPerG() const
    {
        return SUPPLY_V * cell_.mvPerV * 1e-3 / cell_.fullG;
    }

    // The platform on the cell: a mass on a spring, so it rings.
    void platform()
    {
        if (steps_ % 16 == 0) // the shaking changes 320 times a second
        {
            shakeG_ = splashG_ > 0.0 ? splashG_ * normal_(rng_) : 0.0;
        }
        const double newtonsPerM = cell_.fullG * 1e-3 * 9.81 / (cell_.bendMm * 1e-3);
        const double kg = PLATFORM_KG + std::max(loadG_, 0.0) * 1e-3;
        const double w = std::sqrt(newtonsPerM / kg);
        v_ += DT * (w * w * (loadG_ + shakeG_ - x_) - 2.0 * DAMPING * w * v_);
        x_ += DT * v_;
        creepG_ += DT / cell_.creepTauS * (x_ * cell_.creepPct / 100.0 - creepG_);
    }

    // Four boxcars after each other, each a conversion long: sinc^4.
    std::optional<int32_t> convert()
    {
        const double warmG = warmC_ * (cell_.zeroPctPer10C / 100.0 * cell_.fullG / 10.0 +
                                       ADC_NV_PER_C * 1e-9 / voltsPerG());
        // In whole micrograms, unsigned: the sums may wrap, the differences don't.
        uint64_t y = static_cast<uint64_t>(std::llround((x_ + creepG_ + warmG) * 1e6));
        for (uint64_t &sum : sums_)
        {
            sum += y;
            y = sum;
        }
        if (steps_ % SUB != 0)
        {
            return std::nullopt;
        }
        for (uint64_t &last : lasts_)
        {
            const uint64_t d = y - last;
            last = y;
            y = d;
        }
        const double g = static_cast<double>(static_cast<int64_t>(y)) /
                         (static_cast<double>(SUB) * SUB * SUB * SUB) / 1e6;
        const double volts = g * voltsPerG() + NOISE_NV * 1e-9 * normal_(rng_);
        const double full = SUPPLY_V / 2.0 / GAIN;
        const double counts = std::round(volts / full * 8388608.0);
        return static_cast<int32_t>(std::clamp(counts, -8388608.0, 8388607.0));
    }

    std::optional<Reading> firmware(int32_t _counts)
    {
        ++conversions_;
        if (conversions_ <= 4)
        {
            return std::nullopt; // the filter is filling (datasheet: throw four away)
        }
        sum_ += _counts;
        if (++n_ < AVERAGE)
        {
            return std::nullopt;
        }
        const double countsPerG = voltsPerG() / (SUPPLY_V / 2.0 / GAIN) * 8388608.0;
        grossMg_ =
            static_cast<int32_t>(std::lround(static_cast<double>(sum_) / n_ / countsPerG * 1e3));
        sum_ = 0;
        n_ = 0;
        recent_.push_back(grossMg_);
        if (recent_.size() > 10)
        {
            recent_.pop_front();
        }
        const auto [lo, hi] = std::minmax_element(recent_.begin(), recent_.end());
        uint8_t flags = recent_.size() == 10 && *hi - *lo <= 150 ? 0x01 : 0x00;
        flags |= grossMg_ > static_cast<int32_t>(cell_.fullG * 1e3) ? 0x02 : 0x00;

        Reading r;
        r.t = now();
        put(r, 0, static_cast<uint32_t>(grossMg_ - tareMg_));
        put(r, 4, static_cast<uint32_t>(std::llround(now() * 1e3)));
        r.bytes[8] = flags;
        put(r, 9, static_cast<uint32_t>(grossMg_));
        return r;
    }

    static void put(Reading &_r, std::size_t _at, uint32_t _v)
    {
        for (std::size_t i = 0; i < 4; ++i)
        {
            _r.bytes[_at + i] = static_cast<uint8_t>(_v >> (8 * i));
        }
    }

    Cell cell_;
    std::mt19937 rng_;
    std::normal_distribution<double> normal_{0.0, 1.0};
    int64_t steps_ = 0;
    double loadG_ = 0.0, splashG_ = 0.0, shakeG_ = 0.0, warmC_ = 0.0;
    double x_ = 0.0, v_ = 0.0, creepG_ = 0.0;
    std::array<uint64_t, 4> sums_{}, lasts_{};
    int64_t conversions_ = 0;
    int64_t sum_ = 0;
    int n_ = 0;
    int32_t grossMg_ = 0, tareMg_ = 0;
    std::deque<int32_t> recent_;
};

} // namespace sim
