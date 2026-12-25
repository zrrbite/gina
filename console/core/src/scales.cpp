#include "gina/scales.hpp"

#include "gina/decode.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iterator>

namespace gina
{

namespace
{

std::string lower(std::string _s)
{
    for (char &c : _s)
    {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return _s;
}

// A UUID as 32 lower-case hex digits; a short one on the Bluetooth base.
std::string fullUuid(const std::string &_s)
{
    std::string hex;
    for (const char c : _s)
    {
        if (std::isxdigit(static_cast<unsigned char>(c)))
        {
            hex += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        else if (c != '-')
        {
            return {};
        }
    }
    if (hex.size() == 4)
    {
        return "0000" + hex + "00001000800000805f9b34fb";
    }
    return hex.size() == 32 ? hex : std::string{};
}

uint32_t fromDecigrams(double _dg)
{
    return static_cast<uint32_t>(static_cast<long>(ZERO_COUNTS) + std::lround(_dg));
}

std::optional<ScaleReading> decodeDecent(const uint8_t *_d, std::size_t _n)
{
    // 7 bytes, or 10 from firmware 1.2 on; the same first four either way.
    // The checksum isn't checked: the maker calls it deprecated, and its own
    // examples don't all add up.
    if (_n < 7 || _d[0] != 0x03)
    {
        return std::nullopt;
    }
    if (_d[1] == 0xCE || _d[1] == 0xCA) // stable, changing
    {
        const auto tenths = static_cast<int16_t>(static_cast<uint16_t>(_d[2] << 8 | _d[3]));
        return ScaleReading{ScaleReading::Kind::Weight, fromDecigrams(tenths)};
    }
    if (_d[1] == 0x0A && _d[4] <= 100) // the display command's answer; FF: on USB
    {
        return ScaleReading{ScaleReading::Kind::Battery, _d[4]};
    }
    return std::nullopt;
}

std::optional<ScaleReading> decodeWeightMeasurement(const uint8_t *_d, std::size_t _n)
{
    if (_n < 3)
    {
        return std::nullopt;
    }
    const int steps = _d[1] | _d[2] << 8;
    // Flag bit 0: imperial, in 0.01 lb; otherwise 0.005 kg.
    const double decigrams = (_d[0] & 0x01) != 0 ? steps * 45.359237 : steps * 50.0;
    return ScaleReading{ScaleReading::Kind::Weight, fromDecigrams(decigrams)};
}

std::optional<ScaleReading> decodeGramma(const uint8_t *_d, std::size_t _n)
{
    // [0..3] net mg, [4..7] ms, [8] flags, [9..12] gross mg, little-endian.
    // The gross weight: a tare from a paired phone moves the net one, and
    // would pull the zero from under a brew here.
    if (_n != 13)
    {
        return std::nullopt;
    }
    const auto mg = static_cast<int32_t>(
        static_cast<uint32_t>(_d[9]) | static_cast<uint32_t>(_d[10]) << 8 |
        static_cast<uint32_t>(_d[11]) << 16 | static_cast<uint32_t>(_d[12]) << 24);
    const int64_t counts = static_cast<int64_t>(ZERO_COUNTS) + mg;
    if (counts < 0)
    {
        return std::nullopt; // more than a kilogram below empty: no weight
    }
    return ScaleReading{ScaleReading::Kind::Weight, static_cast<uint32_t>(counts)};
}

} // namespace

const std::vector<ScaleModel> &scaleModels()
{
    // In the order a connected scale is told apart by its characteristics.
    static const std::vector<ScaleModel> models = {
        {"gina",
         "Goat Story Gina",
         "gina",
         "91341521-bac2-42d9-bbb3-942f7a10976c",
         "91341522-bac2-42d9-bbb3-942f7a10976c",
         "91341523-bac2-42d9-bbb3-942f7a10976c",
         0,
         ScaleFormat::GinaCounts,
         "",
         {}},
        // Display on, in grams, no heartbeat asked for; its answer has the battery.
        {"decent",
         "Decent Scale",
         "decent scale",
         "",
         "fff4",
         "",
         10000,
         ScaleFormat::Decent,
         "36f5",
         {0x03, 0x0A, 0x01, 0x01, 0x00, 0x00, 0x09}},
        {"standard",
         "Bluetooth weight scale",
         "",
         "181d",
         "2a9d",
         "",
         10000,
         ScaleFormat::WeightMeasurement,
         "",
         {}},
        // Our own (scale-board/). Not built yet: only a simulation has sent this.
        {"gramma",
         "Gramma",
         "gramma",
         "47d40001-99aa-4f88-926c-dbf4d93e78b8",
         "47d40002-99aa-4f88-926c-dbf4d93e78b8",
         "",
         1000000,
         ScaleFormat::Gramma,
         "",
         {}},
    };
    return models;
}

bool sameUuid(const std::string &_a, const std::string &_b)
{
    const std::string a = fullUuid(_a);
    return !a.empty() && a == fullUuid(_b);
}

const ScaleModel *scaleModelFor(const std::string &_name,
                                const std::vector<std::string> &_serviceUuids)
{
    const std::string name = lower(_name);
    for (const ScaleModel &m : scaleModels())
    {
        for (const std::string &uuid : _serviceUuids)
        {
            if (sameUuid(uuid, m.serviceUuid))
            {
                return &m;
            }
        }
        if (m.namePrefix[0] != '\0' && name.rfind(m.namePrefix, 0) == 0)
        {
            return &m;
        }
    }
    return nullptr;
}

const ScaleModel *scaleModelWith(const std::vector<std::string> &_characteristicUuids)
{
    for (const ScaleModel &m : scaleModels())
    {
        for (const std::string &uuid : _characteristicUuids)
        {
            if (sameUuid(uuid, m.weightUuid))
            {
                return &m;
            }
        }
    }
    return nullptr;
}

std::optional<ScaleReading> decodeScale(const ScaleModel &_model, const uint8_t *_data,
                                        std::size_t _n)
{
    switch (_model.format)
    {
    case ScaleFormat::GinaCounts:
        if (const auto v = _n == 4 ? decodeLe(_data, _n) : std::nullopt)
        {
            return ScaleReading{ScaleReading::Kind::Weight, *v};
        }
        return std::nullopt;
    case ScaleFormat::Decent:
        return decodeDecent(_data, _n);
    case ScaleFormat::WeightMeasurement:
        return decodeWeightMeasurement(_data, _n);
    case ScaleFormat::Gramma:
        return decodeGramma(_data, _n);
    }
    return std::nullopt;
}

void FoundScales::found(const std::string &_id, const std::string &_name, const ScaleModel *_model,
                        double _t)
{
    for (FoundScale &s : scales_)
    {
        if (s.id == _id)
        {
            if (!_name.empty())
            {
                s.name = _name;
            }
            if (_model != nullptr)
            {
                s.model = _model;
            }
            s.seenAt = _t;
            return;
        }
    }
    scales_.push_back({_id, _name, _model, _t});
}

std::vector<FoundScale> FoundScales::list(double _now) const
{
    std::vector<FoundScale> out;
    std::copy_if(scales_.begin(), scales_.end(), std::back_inserter(out),
                 [&](const FoundScale &_s) { return _now - _s.seenAt <= KEEP_S + 1e-9; });
    return out;
}

void FoundScales::clear()
{
    scales_.clear();
}

} // namespace gina
