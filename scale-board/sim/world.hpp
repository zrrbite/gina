#pragma once

/*
 * Gramma on the counter, the KitchenPi and the phone both connected to her:
 * one clock, one platform, two radio links. What each does with a message is
 * its own code: the KitchenPi's decodeScale, Deglitch, Session and PourTimer
 * in the order main.cpp has them, and the phone's CBrew, which its Swift
 * calls. Not here: main.cpp itself (run_console.sh runs that) and the
 * phone's Swift.
 */

#include "cbrew.h"
#include "gina/deglitch.hpp"
#include "gina/pourgoal.hpp"
#include "gina/recipe.hpp"
#include "gina/scales.hpp"
#include "gina/session.hpp"
#include "gina/settings.hpp"
#include "gramma.hpp"
#include "radio.hpp"

#include <memory>
#include <optional>
#include <vector>

namespace sim
{

inline const char *const WEIGHT_UUID = "47d40002-99aa-4f88-926c-dbf4d93e78b8";

// gina-console, from the event queue up to what the screen is told.
class KitchenPi
{
public:
    static constexpr double FRAME_S = 0.05;

    KitchenPi()
    {
        size(0);
        session_.setCountsPerKg(model_->countsPerKg);
    }

    void size(int _i)
    {
        size_ = _i;
        const gina::BrewSize s = brewSize();
        gina::SessionConfig c = session_.config();
        c.doseMinG = s.doseMinG;
        c.doseMaxG = s.doseMaxG;
        session_.setConfig(c);
    }
    gina::BrewSize brewSize() const
    {
        return gina::brewSize(size_, settings_.waterG, settings_.doseMinG, settings_.doseMaxG);
    }
    double target() const
    {
        return gina::brewWater(brewSize(), session_.dose());
    }

    // One frame: everything that came since the last is stamped with now.
    void frame(double _now, const std::vector<Reading> &_came)
    {
        for (const Reading &r : _came)
        {
            const auto v = gina::decodeScale(*model_, r.bytes.data(), r.bytes.size());
            if (!v)
            {
                continue;
            }
            if (const auto raw = deglitch_.push(v->value))
            {
                const gina::Phase before = session_.phase();
                session_.update(*raw, _now);
                if (session_.phase() != before &&
                    (session_.phase() == gina::Phase::Brewing || before == gina::Phase::Brewing))
                {
                    pour_.reset();
                }
            }
        }
        if (session_.phase() == gina::Phase::Brewing)
        {
            pour_.update(session_.water(), target(), settings_.toleranceG, session_.elapsed(_now));
        }
    }
    void lost()
    {
        deglitch_.reset();
    }
    // Space: the next thing.
    void space(double _now)
    {
        if (session_.phase() == gina::Phase::Brewing)
        {
            session_.stop(_now);
        }
        else if (session_.phase() == gina::Phase::Done)
        {
            tare();
        }
        else
        {
            session_.brew();
        }
    }
    void tare()
    {
        pour_.reset();
        session_.tare();
    }

    const gina::Session &session() const
    {
        return session_;
    }
    const gina::PourTimer &pour() const
    {
        return pour_;
    }
    const gina::Settings &settings() const
    {
        return settings_;
    }

private:
    const gina::ScaleModel *model_ = gina::scaleModelWith({WEIGHT_UUID});
    gina::Settings settings_;
    gina::Deglitch deglitch_;
    gina::Session session_;
    gina::PourTimer pour_;
    int size_ = 0;
};

// How soon each finds her again. The KitchenPi's was measured: the real
// console against pretend_gramma, plus its two-second wait. The phone's is a
// guess: it looks at once.
inline Link piLink(double _timeoutS)
{
    return {0.045, _timeoutS, 2.0, 0.6};
}
inline Link phoneLink(double _timeoutS)
{
    return {0.030, _timeoutS, 0.0, 1.5};
}

class World
{
public:
    World(const Cell &_cell, double _timeoutS, uint32_t _seed, const Board &_board = {})
        : gramma(_cell, _seed, _board), piRadio(piLink(_timeoutS), _seed + 1),
          phoneRadio(phoneLink(_timeoutS), _seed + 2), phone(cb_new(0.0), &cb_free)
    {
        cb_scale(phone.get(), WEIGHT_UUID);
    }

    double now() const
    {
        return gramma.now();
    }

    // One step of the platform; who is connected hears of it when they can.
    void step()
    {
        if (const auto r = gramma.step())
        {
            last = *r;
            piRadio.send(*r);
            phoneRadio.send(*r);
        }
        const double t = now();
        for (const Reading &r : phoneRadio.until(t))
        {
            cb_weight(phone.get(), r.bytes.data(), r.bytes.size(), t);
        }
        if (phoneRadio.takeLost())
        {
            cb_lost(phone.get());
        }
        const auto came = piRadio.until(t);
        waiting_.insert(waiting_.end(), came.begin(), came.end());
        if (piRadio.takeLost())
        {
            pi.lost();
            waiting_.clear();
        }
        if (t >= nextFrame_)
        {
            nextFrame_ += KitchenPi::FRAME_S;
            pi.frame(t, waiting_);
            waiting_.clear();
        }
    }

    Gramma gramma;
    Radio piRadio, phoneRadio;
    KitchenPi pi;
    std::unique_ptr<cb_brew, void (*)(cb_brew *)> phone;
    std::optional<Reading> last;

private:
    std::vector<Reading> waiting_;
    double nextFrame_ = 0.0;
};

} // namespace sim
