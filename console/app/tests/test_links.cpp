/*
 * A link the kernel kept after the console let go: finding it, the command
 * that ends it, and when to look.
 */

#include "../../core/tests/check.hpp"
#include "links.hpp"

#include <vector>

using gina::att::Address;
using gina::links::Link;
using gina::links::linkTo;
using gina::links::lookDue;

namespace
{

// C0:12:34:56:78:9A and its neighbour, as the kernel gives them: last byte first.
const Address SCALE = {0x9A, 0x78, 0x56, 0x34, 0x12, 0xC0};
const Address OTHER = {0x9B, 0x78, 0x56, 0x34, 0x12, 0xC0};

void testFindsTheLinkToTheScale()
{
    const std::vector<Link> links = {{0x0041, OTHER, true}, {0x0040, SCALE, true}};
    const auto handle = linkTo(links, SCALE);
    CHECK(handle.has_value());
    CHECK(handle.value_or(0) == 0x0040);
}

void testNoLinkToTheScaleNoHandle()
{
    CHECK(!linkTo({}, SCALE).has_value());
    CHECK(!linkTo({{0x0041, OTHER, true}}, SCALE).has_value());
}

// A classic link to the same address is something else's: a scale has none.
void testOnlyALowEnergyLinkCounts()
{
    CHECK(!linkTo({{0x000B, SCALE, false}}, SCALE).has_value());
    CHECK(linkTo({{0x000B, SCALE, false}, {0x0040, SCALE, true}}, SCALE).value_or(0) == 0x0040);
}

void testTheCommandThatEndsALink()
{
    // HCI Disconnect, opcode 0x0406, 3 bytes: the handle, low byte first,
    // and the reason, 0x13: the user ended it.
    CHECK(gina::links::disconnect(0x0040) ==
          (std::vector<uint8_t>{0x01, 0x06, 0x04, 0x03, 0x40, 0x00, 0x13}));
    CHECK(gina::links::disconnect(0x0E01) ==
          (std::vector<uint8_t>{0x01, 0x06, 0x04, 0x03, 0x01, 0x0E, 0x13}));
}

// The kernel drops the link two seconds after the socket closes: a look
// before that would find the link every time.
void testDoesNotLookBeforeTheKernelHasHadItsTime()
{
    CHECK(!lookDue(0, -1));
    CHECK(!lookDue(2999, -1));
    CHECK(lookDue(3000, -1));
    CHECK(lookDue(4200, -1)); // late for the first look is still the first look
}

// An attempt given up half-way can complete later, and a command can be
// lost: it looks again every five seconds.
void testLooksAgainEveryFiveSeconds()
{
    CHECK(!lookDue(3200, 3000));
    CHECK(!lookDue(7999, 3000));
    CHECK(lookDue(8000, 3000));
    CHECK(!lookDue(12000, 8000));
    CHECK(lookDue(13000, 8000));
}

// Past the time the kernel gives an attempt, nothing of the console's can
// still bring a link up: it stops, and leaves what comes later alone (a
// second console, started by hand, may be using the scale).
void testStopsLookingAfterHalfAMinute()
{
    CHECK(lookDue(33000, 28000));
    CHECK(!lookDue(35001, 28000));
    CHECK(!lookDue(60000, -1));
    CHECK(!lookDue(3600000, 33000));
}

} // namespace

int main()
{
    testFindsTheLinkToTheScale();
    testNoLinkToTheScaleNoHandle();
    testOnlyALowEnergyLinkCounts();
    testTheCommandThatEndsALink();
    testDoesNotLookBeforeTheKernelHasHadItsTime();
    testLooksAgainEveryFiveSeconds();
    testStopsLookingAfterHalfAMinute();
    return ginatest::summary("links");
}
