/*
 * AirPods heard nearby: their battery from Apple's proximity broadcast.
 */

#include "check.hpp"
#include "gina/nearby.hpp"

#include <cstdint>
#include <vector>

using gina::decodePods;
using gina::Pods;

namespace
{

// Captured from the owner's AirPods Pro 3 on 2026-12-08, lid open, both pods
// in the case and charging; their iPhone said pods 100 %, case about 50 %.
const std::vector<uint8_t> IN_THE_CASE = {0x07, 0x19, 0x01, 0x27, 0x20, 0x75, 0xaa, 0xb4, 0x39,
                                          0x00, 0x08, 0x58, 0xe4, 0xe4, 0x31, 0x6c, 0x3d, 0x8e,
                                          0xba, 0x40, 0x17, 0x62, 0x11, 0x25, 0x5e, 0x04, 0x6d};

// The first message after the lid opened: the other pod speaking (bit 5 of
// the status clear), and only one of them charging yet.
const std::vector<uint8_t> LID_JUST_OPENED = {0x07, 0x19, 0x01, 0x27, 0x20, 0x04, 0xaa, 0x94, 0x11,
                                              0x00, 0x00, 0x10, 0xe4, 0xe4, 0x31, 0x53, 0x7c, 0x69,
                                              0x00, 0x00, 0x00, 0x00, 0x10, 0x5e, 0x40, 0x5c, 0x56};

// With the lid shut they send only this, which carries no battery.
const std::vector<uint8_t> LID_SHUT = {0x07, 0x11, 0x06, 0x29, 0x20, 0x08, 0x31, 0xe4, 0xe4, 0x5b,
                                       0x02, 0x00, 0x00, 0x01, 0x00, 0x77, 0x03, 0x01, 0x00};

std::optional<Pods> decode(const std::vector<uint8_t> &_d)
{
    return decodePods(_d.data(), _d.size());
}

// IN_THE_CASE with one byte changed.
std::vector<uint8_t> with(std::size_t _at, uint8_t _value, std::vector<uint8_t> _d = IN_THE_CASE)
{
    _d[_at] = _value;
    return _d;
}

} // namespace

static void testTheOwnersAirPodsInTheirCase()
{
    const auto p = decode(IN_THE_CASE);
    CHECK(p.has_value());
    if (p)
    {
        CHECK(p->model == 0x2027);
        CHECK(!p->single);
        CHECK(p->left == 100 && p->right == 100 && p->box == 40);
        CHECK(p->leftCharging && p->rightCharging && !p->boxCharging);
    }
}

static void testTheFirstMessageAfterTheLidOpened()
{
    const auto p = decode(LID_JUST_OPENED);
    CHECK(p.has_value());
    if (p)
    {
        CHECK(p->left == 100 && p->right == 100 && p->box == 40);
        CHECK(!p->leftCharging && p->rightCharging && !p->boxCharging);
    }
}

static void testTheLidShutSaysNothing()
{
    CHECK(!decode(LID_SHUT).has_value());
}

// Each pod broadcasts; bit 5 of the status says the left one is speaking,
// and then the low nibble is the left pod's.
static void testTheSwapBitSaysWhichNibbleIsLeft()
{
    const auto leftSpeaks = decode(with(6, 0x37, with(5, 0x75)));
    CHECK(leftSpeaks && leftSpeaks->left == 70 && leftSpeaks->right == 30);
    const auto rightSpeaks = decode(with(6, 0x37, with(5, 0x55)));
    CHECK(rightSpeaks && rightSpeaks->left == 30 && rightSpeaks->right == 70);
}

// 0xF is unknown (a pod not there); 11 to 14 aren't levels either. The
// charging flags of a part not known don't count.
static void testAnUnknownLevelIsMinusOne()
{
    const auto p = decode(with(7, 0x34, with(6, 0xfb)));
    CHECK(p.has_value());
    if (p)
    {
        CHECK(p->left == -1 && p->right == -1 && p->box == 40);
        CHECK(!p->leftCharging && !p->rightCharging && !p->boxCharging);
    }
    // Nothing known at all: no battery to show.
    CHECK(!decode(with(7, 0x0f, with(6, 0xff))).has_value());
}

// AirPods Max and most Beats have one battery: its level in the low nibble.
static void testASingleBatteryModel()
{
    auto d = with(3, 0x0a);
    d = with(6, 0x08, d);
    d = with(7, 0x10, d);
    const auto p = decode(d);
    CHECK(p.has_value());
    if (p)
    {
        CHECK(p->model == 0x200A);
        CHECK(p->single);
        CHECK(p->left == 80 && p->leftCharging);
        CHECK(p->right == -1 && p->box == -1 && !p->boxCharging);
    }
}

static void testNotProximityPairing()
{
    CHECK(!decode(with(0, 0x10)).has_value()); // another kind of message
    CHECK(!decode(with(2, 0x00)).has_value()); // pairing mode, another layout
    CHECK(!decode(with(4, 0x21)).has_value()); // not an audio model
    std::vector<uint8_t> shortened(IN_THE_CASE.begin(), IN_THE_CASE.end() - 1);
    CHECK(!decode(shortened).has_value());
    CHECK(!decodePods(nullptr, 0).has_value());
}

static void testModelNames()
{
    CHECK(gina::podsName(0x2027) == "AirPods Pro 3");
    CHECK(gina::podsName(0x2014) == "AirPods Pro 2");
    CHECK(gina::podsName(0x2024) == "AirPods Pro 2");
    CHECK(gina::podsName(0x200A) == "AirPods Max");
    CHECK(gina::podsName(0x2019) == "AirPods 4");
    CHECK(gina::podsName(0x2099) == "AirPods");
}

int main()
{
    testTheOwnersAirPodsInTheirCase();
    testTheFirstMessageAfterTheLidOpened();
    testTheLidShutSaysNothing();
    testTheSwapBitSaysWhichNibbleIsLeft();
    testAnUnknownLevelIsMinusOne();
    testASingleBatteryModel();
    testNotProximityPairing();
    testModelNames();
    return ginatest::summary("nearby");
}
