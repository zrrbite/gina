#pragma once

/*
 * A Bluetooth connection, as far as weights notice it. The two sides meet
 * every interval. What gets lost is sent again at the next meeting, so a poor
 * signal makes weights late, not wrong; weights are only dropped when the
 * scale's few buffers are full. When nothing has got through for the
 * supervision timeout, the connection is gone and has to be made again.
 */

#include "gramma.hpp"

#include <deque>
#include <random>
#include <utility>
#include <vector>

namespace sim
{

struct Link
{
    double intervalS = 0.045;
    double timeoutS = 0.42;
    // After losing it: how long until this side looks again, and what finding
    // the scale, asking what she has and subscribing takes, on a good signal.
    double waitS = 2.0;
    double setupS = 1.0;
};

class Radio
{
public:
    static constexpr std::size_t BUFFERS = 3; // Zephyr's default for notifications

    Radio(const Link &_link, uint32_t _seed) : link_(_link), rng_(_seed) {}

    void loss(double _share)
    {
        loss_ = _share;
    }
    void blocked(bool _is)
    {
        blocked_ = _is;
    }
    void timeout(double _s)
    {
        link_.timeoutS = _s;
    }

    void send(const Reading &_r)
    {
        if (!up_)
        {
            return;
        }
        if (queue_.size() >= BUFFERS)
        {
            ++dropped_;
            return;
        }
        queue_.push_back(_r);
    }

    // What arrives by _t.
    std::vector<Reading> until(double _t)
    {
        std::vector<Reading> out;
        for (; next_ <= _t; next_ += link_.intervalS)
        {
            if (!up_)
            {
                // Making it anew needs the signal for as long as it takes.
                if (next_ < lostAt_ + link_.waitS || blocked_)
                {
                    progressS_ = 0.0;
                    continue;
                }
                progressS_ += link_.intervalS * (1.0 - loss_);
                if (progressS_ >= link_.setupS)
                {
                    up_ = true;
                    justUp_ = true;
                    lastGood_ = next_;
                    progressS_ = 0.0;
                }
                continue;
            }
            if (!blocked_ && uniform_(rng_) >= loss_)
            {
                lastGood_ = next_;
                out.insert(out.end(), queue_.begin(), queue_.end());
                queue_.clear();
            }
            else if (next_ - lastGood_ >= link_.timeoutS)
            {
                up_ = false;
                justLost_ = true;
                lostAt_ = next_;
                queue_.clear();
                ++losses_;
            }
        }
        return out;
    }

    bool up() const
    {
        return up_;
    }
    bool takeUp()
    {
        return std::exchange(justUp_, false);
    }
    bool takeLost()
    {
        return std::exchange(justLost_, false);
    }
    int dropped() const
    {
        return dropped_;
    }
    int losses() const
    {
        return losses_;
    }

private:
    Link link_;
    std::mt19937 rng_;
    std::uniform_real_distribution<double> uniform_{0.0, 1.0};
    double loss_ = 0.0;
    bool blocked_ = false;
    bool up_ = true, justUp_ = false, justLost_ = false;
    double next_ = 0.0, lastGood_ = 0.0, lostAt_ = 0.0, progressS_ = 0.0;
    std::deque<Reading> queue_;
    int dropped_ = 0, losses_ = 0;
};

} // namespace sim
