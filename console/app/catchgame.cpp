#include "catchgame.hpp"

#include <algorithm>
#include <cmath>

namespace gina
{

namespace
{

constexpr double ENTER_S = 1.0;         // from the first arrow to Santa's first pass
constexpr double GAP_S = 1.5;           // between passes
constexpr double LEAD = 60.0;           // columns off the screen at either end of a pass: his team
constexpr double THROW_EVERY_S = 0.7;   // while he is over the screen
constexpr double TOSS = 18.0;           // the furthest a present goes forward or back, in columns
constexpr double LANDED_S = 0.5;        // from the last present down to the score
constexpr double RESTART_AFTER_S = 1.5; // the score is up at least this long before another round
constexpr int BACK_FROM = 2;            // the reindeer's back, in its own columns
constexpr int BACK_TO = 12;

// A number from _n that looks random and is the same every time.
unsigned scramble(unsigned _n)
{
    unsigned h = _n * 2654435761u + 0x9E3779B9u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return h;
}

double passStart(int _pass)
{
    return ENTER_S + _pass * (CATCH_PASS_S + GAP_S);
}

} // namespace

RoundSleigh roundSleigh(double _tau, int _cols)
{
    for (int p = 0; p < CATCH_PASSES; ++p)
    {
        const double f = (_tau - passStart(p)) / CATCH_PASS_S;
        if (f >= 0.0 && f < 1.0)
        {
            const bool left = p % 2 == 1;
            const double span = _cols + 2.0 * LEAD;
            return {true, left ? _cols + LEAD - f * span : -LEAD + f * span, left};
        }
    }
    return {};
}

std::vector<Gift> roundGifts(int _cols, unsigned _seed)
{
    std::vector<Gift> out;
    unsigned n = 0;
    for (int p = 0; p < CATCH_PASSES; ++p)
    {
        for (int k = 0;; ++k)
        {
            const double t = passStart(p) + (k + 0.5) * THROW_EVERY_S;
            if (t >= passStart(p) + CATCH_PASS_S)
            {
                break;
            }
            const double from = roundSleigh(t, _cols).x - GIFT_W / 2.0;
            if (from < 1.0 || from > _cols - GIFT_W - 1.0)
            {
                continue; // he isn't over the screen yet, or any more
            }
            const unsigned h = scramble(_seed * 7919u + n++);
            const double toss = (static_cast<double>(h % 2001u) / 1000.0 - 1.0) * TOSS;
            out.push_back(
                {t, from, std::clamp(from + toss, 0.0, static_cast<double>(_cols - GIFT_W))});
        }
    }
    return out;
}

double roundLength(int _cols, unsigned _seed)
{
    const auto gifts = roundGifts(_cols, _seed);
    const double lastPass = passStart(CATCH_PASSES - 1) + CATCH_PASS_S;
    const double lastDown = gifts.empty() ? 0.0 : gifts.back().at + CATCH_FALL_S;
    return std::max(lastPass, lastDown) + LANDED_S;
}

bool onTheBack(int _deerCol, double _giftCol)
{
    const long g = std::lround(_giftCol);
    return g + GIFT_W > _deerCol + BACK_FROM && g < _deerCol + BACK_TO;
}

void CatchGame::arrow(bool _left, int _cols, double _now)
{
    const bool scoreRead =
        finished_ && _now - (start_ + roundLength(cols_, seed_)) >= RESTART_AFTER_S;
    if (!on_ || scoreRead)
    {
        on_ = true;
        start_ = _now;
        cols_ = _cols;
        seed_ = scramble(static_cast<unsigned>(std::llround(_now * 1000.0)) + seed_);
        gifts_ = roundGifts(cols_, seed_);
        outcomes_.assign(gifts_.size(), Caught::Pending);
        deer_ = cols_ / 2 - CATCHER_W / 2;
        left_ = _left;
        caught_ = 0;
        lastCatch_ = -1e9;
        finished_ = false;
        newBest_ = false;
        return;
    }
    if (finished_)
    {
        return; // the score is up
    }
    deer_ = std::clamp(deer_ + (_left ? -DEER_STEP : DEER_STEP), 0, std::max(0, cols_ - CATCHER_W));
    left_ = _left;
}

void CatchGame::update(double _now)
{
    if (!on_)
    {
        return;
    }
    const double tau = _now - start_;
    for (std::size_t i = 0; i < gifts_.size(); ++i)
    {
        const double down = gifts_[i].at + CATCH_FALL_S;
        if (outcomes_[i] == Caught::Pending && down <= tau)
        {
            const bool caught = onTheBack(deer_, gifts_[i].to);
            outcomes_[i] = caught ? Caught::Yes : Caught::Missed;
            if (caught)
            {
                ++caught_;
                lastCatch_ = start_ + down;
            }
        }
    }
    const double end = roundLength(cols_, seed_);
    if (!finished_ && tau >= end)
    {
        finished_ = true;
        if (caught_ > best_)
        {
            best_ = caught_;
            newBest_ = true;
            unsaved_ = true;
        }
    }
    if (finished_ && tau >= end + CATCH_RESULT_S)
    {
        on_ = false;
    }
}

void CatchGame::stop()
{
    on_ = false;
}

CatchView CatchGame::view(double _now) const
{
    CatchView v;
    v.on = on_;
    v.t = _now - start_;
    v.cols = cols_;
    v.seed = seed_;
    v.deerCol = deer_;
    v.deerLeft = left_;
    v.gifts = outcomes_;
    v.caught = caught_;
    v.best = best_;
    v.newBest = newBest_;
    v.sinceCatch = _now - lastCatch_;
    return v;
}

bool CatchGame::takeNewBest()
{
    const bool was = unsaved_;
    unsaved_ = false;
    return was;
}

} // namespace gina
