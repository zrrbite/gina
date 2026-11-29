/*
 * The guide's wording: every step says one thing to do, with its numbers.
 */

#include "check.hpp"
#include "gina/guide.hpp"

using gina::Phase;
using gina::Zone;

static bool has(const std::string &_s, const char *_part)
{
    return _s.find(_part) != std::string::npos;
}

static void testTheCardsCoverTheRoutineBeforeTheBrew()
{
    const auto cards = gina::prepCards(15.0, 16.0);
    CHECK(cards.size() == 5);
    if (cards.size() == 5)
    {
        CHECK(has(cards[0], "Boil"));
        CHECK(has(cards[1], "15-16 g") && has(cards[1], "beans"));
        CHECK(has(cards[2], "Grind"));
        CHECK(has(cards[3], "filter"));
        CHECK(has(cards[4], "Rinse") && has(cards[4], "empty"));
    }
}

static void testTheBeansFollowTheSize()
{
    const auto cards = gina::prepCards(22.5, 24.0);
    CHECK(cards.size() > 1 && has(cards[1], "22.5-24 g"));
}

static std::string line(Phase _p, double _water, double _elapsed, Zone _z, bool _auto = false)
{
    return gina::guideLine(_p, _water, 250.0, _elapsed, _z, 15.0, 16.0, _auto);
}

static void testBeforeTheWaterItAsksForTheCoffeeThenTheStart()
{
    CHECK(has(line(Phase::WaitingForDose, 0, 0, Zone::Under), "ground coffee"));
    CHECK(has(line(Phase::WaitingForDose, 0, 0, Zone::Under), "15-16 g"));
    CHECK(has(line(Phase::Ready, 0, 0, Zone::Under), "Space"));
    CHECK(!has(line(Phase::Ready, 0, 0, Zone::Under, true), "Space")); // it starts by itself
    CHECK(line(Phase::WaitingForZero, 0, 0, Zone::Under).empty());
}

static void testThePourIsABloomThenTheRest()
{
    CHECK(has(line(Phase::Brewing, 10, 5, Zone::Under), "50 g"));    // wet the coffee
    CHECK(has(line(Phase::Brewing, 52, 20, Zone::Under), "0:45"));   // then wait
    CHECK(has(line(Phase::Brewing, 52, 50, Zone::Under), "250 g"));  // then the rest
    CHECK(has(line(Phase::Brewing, 120, 30, Zone::Under), "250 g")); // poured on: no wait
}

static void testAtTheTargetItSaysStop()
{
    CHECK(has(line(Phase::Brewing, 250, 100, Zone::On), "Stop"));
    CHECK(has(line(Phase::Brewing, 250, 100, Zone::On), "Enter"));
    CHECK(has(line(Phase::Brewing, 262, 100, Zone::Over), "Stop"));
    CHECK(has(line(Phase::Done, 250, 190, Zone::On), "Enjoy"));
}

int main()
{
    testTheCardsCoverTheRoutineBeforeTheBrew();
    testTheBeansFollowTheSize();
    testBeforeTheWaterItAsksForTheCoffeeThenTheStart();
    testThePourIsABloomThenTheRest();
    testAtTheTargetItSaysStop();
    return ginatest::summary("guide");
}
