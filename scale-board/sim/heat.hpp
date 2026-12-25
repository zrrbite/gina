#pragma once

/*
 * How warm the load cell gets under a hot jug, and what the temperature
 * correction leaves of it. One line of heat, straight down through draft 4's
 * case: jug, glass, silicone, printed platform, upper plate, spacer, cell,
 * bottom sheet.
 *
 * The sizes are the case's. The materials are textbook values. The contacts
 * between the parts and the air inside are (guess), so contact scales them.
 */

#include <algorithm>
#include <array>
#include <cmath>

namespace sim
{

class Heat
{
public:
    static constexpr double DT = 0.02;
    static constexpr double JUG_M2 = 0.00785; // a base 10 cm across

    explicit Heat(double _contact = 1.0) : contact_(_contact) {}

    // One step of DT, with the outside of the jug's base this much above the
    // room. All temperatures here are above the room.
    void step(double _jugC)
    {
        // Glass 4 mm in 4 slices, silicone 1 mm, PETG 6 mm in 6: a slice is 1 mm.
        const auto slice = [](std::size_t _i) -> std::pair<double, double> // W/mK, J/m3K
        {
            return _i < 4    ? std::pair{1.0, 2.1e6}
                   : _i == 4 ? std::pair{0.2, 1.4e6}
                             : std::pair{0.2, 1.5e6};
        };
        constexpr double MM = 1e-3;
        double in = (_jugC - stack_[0]) * JUG_M2 / (1.0 / (90.0 * contact_) + MM / 2.0);
        for (std::size_t i = 0; i < stack_.size(); ++i)
        {
            const double half = MM / 2.0 / slice(i).first;
            const bool lastOne = i + 1 == stack_.size();
            const double next = lastOne ? plate_ : stack_[i + 1];
            const double rest = lastOne ? 1.0 / (300.0 * contact_) : MM / 2.0 / slice(i + 1).first;
            const double out = (stack_[i] - next) * JUG_M2 / (half + rest);
            stack_[i] += DT * (in - out) / (slice(i).second * MM * JUG_M2);
            in = out;
        }
        const double toCell = (plate_ - live_) * 1.05 * contact_;
        const double along = (live_ - fixed_) * 0.35;
        const double toSheet = (fixed_ - sheet_) * 1.0 * contact_;
        plate_ += DT * (in - toCell - plate_ * 0.18) / 176.0;
        live_ += DT * (toCell - along - live_ * 0.02) / 104.0;
        fixed_ += DT * (along - toSheet - fixed_ * 0.02) / 104.0;
        sheet_ += DT * (toSheet - sheet_ * 0.4) / 325.0;
        middle_ += DT / SENSOR_TAU_S * (cell() - middle_);
        end_ += DT / SENSOR_TAU_S * (fixed_ - end_);
        flowW_ = toCell;
    }

    double plate() const
    {
        return plate_;
    }
    double cell() const // where the strain gauges are, on average
    {
        return (live_ + fixed_) / 2.0;
    }
    // The thermistor, against the middle of the cell or by the cable's end.
    double middle() const
    {
        return middle_;
    }
    double end() const
    {
        return end_;
    }
    double flowW() const // into the cell's loaded end
    {
        return flowW_;
    }

private:
    static constexpr double SENSOR_TAU_S = 20.0; // taped or glued on (guess)

    double contact_;
    std::array<double, 11> stack_{};
    double plate_ = 0.0, live_ = 0.0, fixed_ = 0.0, sheet_ = 0.0;
    double middle_ = 0.0, end_ = 0.0, flowW_ = 0.0;
};

// The outside of the jug's base above a 21 degree room, this long after hot
// coffee first reached it (guess: a glass server, 85 degrees, a degree a minute).
inline double jugC(double _t)
{
    return _t <= 0.0 ? 0.0 : 64.0 * (1.0 - std::exp(-_t / 15.0)) * std::exp(-_t / 3600.0);
}

} // namespace sim
