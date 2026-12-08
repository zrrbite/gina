#pragma once

/*
 * AirPods heard nearby, and how charged they are.
 *
 * The console can't pair, so it only has what a device says to everyone.
 * AirPods (and Beats) say their battery in Apple's "proximity pairing"
 * broadcast: manufacturer data, company 0x004C, while the case is open and
 * for half a minute after. Apple doesn't document it; the layout is the
 * reverse-engineered one the open-source AirPods apps use, checked against
 * the owner's AirPods Pro 3 on 2026-12-08
 * (docs/superpowers/specs/2026-12-08-battery-monitor-design.md):
 *
 *   0     0x07, proximity pairing
 *   1     0x19: 25 bytes follow. (0x11, sent with the lid shut, has no battery.)
 *   2     0x01 (paired; 0x00 is pairing mode, laid out otherwise)
 *   3-4   the model, little-endian: 0x2027 is AirPods Pro 3
 *   5     status: bit 5 set, the left pod is speaking
 *   6     the pods' levels, a nibble each, x10 %: the speaking pod's low
 *   7     high nibble: charging, bit 0 the speaking pod, bit 1 the other,
 *         bit 2 the case; low nibble: the case's level, x10 %
 *
 * A nibble of 0xF is unknown (a pod not there), and 11 to 14 aren't levels.
 * Single-battery models (AirPods Max, most Beats) put their one level in the
 * low nibble of byte 6 and leave the others 0.
 */

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace gina
{

struct Pods
{
    uint16_t model = 0;
    bool single = false; // one battery (AirPods Max, most Beats): its level in left
    int left = -1;       // percent, in steps of 10; -1 unknown
    int right = -1;
    int box = -1; // the case
    bool leftCharging = false;
    bool rightCharging = false;
    bool boxCharging = false;
};

// _data: Apple's manufacturer data after the company ID. Nothing unless it
// is a proximity-pairing message with at least one level known.
std::optional<Pods> decodePods(const uint8_t *_data, std::size_t _n);

// "AirPods Pro 3"; a model not known here is "AirPods".
std::string podsName(uint16_t _model);

// Rows go this long after a pair was last heard.
constexpr double NEARBY_FOR_S = 600.0;

struct HeardPods
{
    Pods pods;
    double t = 0.0; // when last heard
};

// What has been heard lately: one row per model, the latest it said. Both
// pods of a pair speak, each from its own address, and the addresses change,
// so the model is what makes a row; two pairs of one model share it.
class Nearby
{
public:
    void heard(const Pods &_p, double _t);

    // Newest first, heard less than NEARBY_FOR_S before _now.
    std::vector<HeardPods> recent(double _now) const;

private:
    std::vector<HeardPods> rows_;
};

} // namespace gina
