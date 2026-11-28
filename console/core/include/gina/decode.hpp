#pragma once

/*
 * The Gina's bytes, as numbers.
 *
 * Every value the Gina sends is unsigned little-endian: one byte for battery,
 * four for weight (0x91341522) and calibration (0x91341523). See
 * docs/protocol.md for what each one means and how sure we are.
 */

#include <cstddef>
#include <cstdint>
#include <optional>

namespace gina
{

// The calibration factor read from 0x91341523 on the one Gina measured so far.
// Used until the connected Gina's own value arrives.
constexpr uint32_t DEFAULT_COUNTS_PER_KG = 21728;

// The little-endian value of a 1-, 2- or 4-byte characteristic, or nothing for
// any other length -- a value of the wrong size is not a number we understand.
std::optional<uint32_t> decodeLe(const uint8_t *_data, std::size_t _n);

// Grams for a difference in raw counts, at a calibration factor in counts per
// kilogram. A factor of zero means no calibration, and gives zero.
double countsToGrams(double _deltaCounts, uint32_t _countsPerKg);

} // namespace gina
