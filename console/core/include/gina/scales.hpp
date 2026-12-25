#pragma once

/*
 * The scales the console can read, and the ones in range right now.
 *
 * A model is a row here: how its advertisement is recognised (a service, or
 * the start of its name), which characteristic carries its weight, and how
 * those bytes are read. The links know nothing else about a scale, so a new
 * model is a row and, if its bytes are new, a decoder. docs/scales.md says
 * which rows have been tried on a real scale.
 *
 * Whatever the scale, the console gets raw counts and a factor in counts per
 * kilogram, and zeroes in software. The Gina sends her load cell's counts and
 * has her factor in a characteristic. The others send a weight; theirs
 * becomes tenths of a gram (Gramma's: milligrams) on top of ZERO_COUNTS, so
 * that a weight below the scale's own zero still fits an unsigned count.
 *
 * FoundScales is the list behind the "which scale?" screen: what a scan has
 * turned up, in the order it turned up, so the list doesn't shuffle under
 * the marker; a scale not heard from for a while drops off it.
 */

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace gina
{

// What a weightless scale of the weight-sending kind reads, in counts.
constexpr uint32_t ZERO_COUNTS = 1u << 20;

enum class ScaleFormat
{
    GinaCounts,        // unsigned little-endian load-cell counts
    WeightMeasurement, // Bluetooth's Weight Measurement, 0x2A9D
    Decent,            // the Decent Scale's packets, weight and battery
    Gramma             // our own scale's: net, time, flags, gross (scale-board/access.md)
};

struct ScaleModel
{
    const char *id;              // "gina"
    const char *name;            // "Goat Story Gina"
    const char *namePrefix;      // advertised names start with this, in any case; "" for none
    const char *serviceUuid;     // a service it advertises; "" when that says too little
    const char *weightUuid;      // the characteristic that notifies (or indicates) weight
    const char *calibrationUuid; // read once for the factor; "" when the factor is fixed
    uint32_t countsPerKg;        // the fixed factor; 0 when it is read from the scale
    ScaleFormat format;
    // Some scales stay silent until written to: these bytes, to this
    // characteristic, once the weight is subscribed to. Empty: nothing.
    const char *commandUuid;
    std::vector<uint8_t> start;
};

const std::vector<ScaleModel> &scaleModels();

// The same UUID, whether written short ("2a9d") or in full, in any case.
bool sameUuid(const std::string &_a, const std::string &_b);

// The model an advertisement is from, or nullptr when it is no scale the
// console knows: by one of its services, or else by its name.
const ScaleModel *scaleModelFor(const std::string &_name,
                                const std::vector<std::string> &_serviceUuids);

// The model of a connected scale, by the characteristics it has; nullptr
// when none of them is a weight the console can read.
const ScaleModel *scaleModelWith(const std::vector<std::string> &_characteristicUuids);

struct ScaleReading
{
    enum class Kind
    {
        Weight, // value: raw counts
        Battery // value: percent
    };
    Kind kind = Kind::Weight;
    uint32_t value = 0;
};

// What a value of _model's weight characteristic says, or nothing when it
// isn't one the console understands.
std::optional<ScaleReading> decodeScale(const ScaleModel &_model, const uint8_t *_data,
                                        std::size_t _n);

struct FoundScale
{
    std::string id;   // what the link connects by: an address, or the Mac's identifier
    std::string name; // as advertised ("GINA1379")
    const ScaleModel *model = nullptr;
    double seenAt = 0.0;
};

class FoundScales
{
public:
    // How long after its last advertisement a scale stays on the list.
    static constexpr double KEEP_S = 60.0;

    // A compatible scale advertised at _t. A name once known is kept when a
    // later advertisement comes without one.
    void found(const std::string &_id, const std::string &_name, const ScaleModel *_model,
               double _t);

    // The scales heard from within KEEP_S of _now, first found first.
    std::vector<FoundScale> list(double _now) const;

    void clear();

private:
    std::vector<FoundScale> scales_;
};

} // namespace gina
