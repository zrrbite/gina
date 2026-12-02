#pragma once

// Catch the presents. At Christmas, ← or → brings a reindeer out onto the snow
// at the bottom of the screen, and Santa comes over CATCH_PASSES times in a
// row, throwing presents as he goes. A present that comes down on the
// reindeer's back is caught; the arrows move it. Pure: the console feeds it
// the arrows and the time, the screen draws what view() says.

#include <vector>

namespace gina
{

constexpr int CATCH_PASSES = 3;
constexpr double CATCH_PASS_S = 9.0;   // one crossing
constexpr double CATCH_FALL_S = 2.2;   // a present's fall, down to the reindeer's back
constexpr double CATCH_RESULT_S = 6.0; // how long the score shows after the round
constexpr int GIFT_W = 3;              // "[+]"
constexpr int CATCHER_W = 14;
constexpr int DEER_STEP = 3; // columns one arrow moves it

// Santa in a round, _tau seconds into it: the column under the middle of his
// sleigh (presents are thrown from there) and the way he flies. Not flying
// between passes.
struct RoundSleigh
{
    bool flying = false;
    double x = 0.0;
    bool goingLeft = false;
};
RoundSleigh roundSleigh(double _tau, int _cols);

// A present Santa throws: when (seconds into the round), the column it leaves
// the sleigh at, and the column it has reached CATCH_FALL_S later, at the
// height of the reindeer's back. Its left column, GIFT_W wide.
struct Gift
{
    double at;
    double from;
    double to;
};
std::vector<Gift> roundGifts(int _cols, unsigned _seed);

// When a round is over: Santa gone and the last present down.
double roundLength(int _cols, unsigned _seed);

// Whether a reindeer at _deerCol (its left column) has the present at
// _giftCol on its back.
bool onTheBack(int _deerCol, double _giftCol);

enum class Caught : signed char
{
    Pending = -1,
    Missed = 0,
    Yes = 1,
};

// What a screen draws of the game.
struct CatchView
{
    bool on = false; // a round, or its score after it
    double t = 0.0;  // seconds into the round
    int cols = 0;    // the width the round was thrown for
    unsigned seed = 0;
    int deerCol = 0;
    bool deerLeft = false;     // facing left
    std::vector<Caught> gifts; // one per roundGifts(cols, seed)
    int caught = 0;
    int best = 0;
    bool newBest = false;
    double sinceCatch = 1e9; // seconds since the last present was caught
};

class CatchGame
{
public:
    // An arrow: starts a round with the reindeer in the middle, or moves it.
    void arrow(bool _left, int _cols, double _now);

    // Once a frame: decides each present as it comes down, and ends the round.
    void update(double _now);

    // Ends a round at once (Esc, or a brew starting): nothing is scored.
    void stop();

    bool on() const
    {
        return on_;
    }

    CatchView view(double _now) const;

    int best() const
    {
        return best_;
    }

    void setBest(int _best)
    {
        best_ = _best;
    }

    // True once after a round that beat the best, for it to be saved.
    bool takeNewBest();

private:
    bool on_ = false;
    double start_ = 0.0;
    int cols_ = 0;
    unsigned seed_ = 0;
    std::vector<Gift> gifts_;
    std::vector<Caught> outcomes_;
    int deer_ = 0;
    bool left_ = false;
    int caught_ = 0;
    double lastCatch_ = -1e9;
    bool finished_ = false;
    int best_ = 0;
    bool newBest_ = false;
    bool unsaved_ = false;
};

} // namespace gina
