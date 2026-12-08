#include "gina/nearby.hpp"

#include <algorithm>

namespace gina
{

namespace
{

constexpr std::size_t PROXIMITY_BYTES = 27; // type, length, and the 25 that follow

// A nibble as a level: 0 to 10 are tens of percent; the rest unknown.
int level(int _nibble)
{
    return _nibble >= 0 && _nibble <= 10 ? _nibble * 10 : -1;
}

// Headphones and neckbands with one battery: AirPods Max and most Beats.
bool singleBattery(uint16_t _model)
{
    switch (_model)
    {
    case 0x200A: // AirPods Max
    case 0x201F: // AirPods Max (USB-C)
    case 0x202D: // AirPods Max (USB-C)
    case 0x2003: // Powerbeats 3
    case 0x2005: // BeatsX
    case 0x2006: // Beats Solo 3
    case 0x2009: // Beats Studio 3
    case 0x200C: // Beats Solo Pro
    case 0x200D: // Powerbeats 4
    case 0x2010: // Beats Flex
    case 0x2017: // Beats Studio Pro
    case 0x2025: // Beats Solo 4
        return true;
    default:
        return false;
    }
}

} // namespace

std::optional<Pods> decodePods(const uint8_t *_data, std::size_t _n)
{
    if (_data == nullptr || _n < PROXIMITY_BYTES || _data[0] != 0x07 || _data[1] != 0x19 ||
        _data[2] != 0x01)
    {
        return std::nullopt;
    }
    Pods p;
    p.model = static_cast<uint16_t>(_data[3] | (_data[4] << 8));
    if ((p.model & 0xFF00) != 0x2000)
    {
        return std::nullopt; // not headphones
    }
    const int speaking = _data[6] & 0x0F; // the pod sending this
    const int other = _data[6] >> 4;
    const int charging = _data[7] >> 4;
    p.single = singleBattery(p.model);
    if (p.single)
    {
        // The level in the low nibble; some put it in the high one instead,
        // with the low one 0.
        const bool high = speaking == 0 && other >= 1 && other <= 10;
        p.left = level(high ? other : speaking);
        p.leftCharging = p.left >= 0 && (charging & (high ? 0x02 : 0x01)) != 0;
    }
    else
    {
        const bool leftSpeaks = (_data[5] & 0x20) != 0;
        p.left = level(leftSpeaks ? speaking : other);
        p.right = level(leftSpeaks ? other : speaking);
        p.leftCharging = p.left >= 0 && (charging & (leftSpeaks ? 0x01 : 0x02)) != 0;
        p.rightCharging = p.right >= 0 && (charging & (leftSpeaks ? 0x02 : 0x01)) != 0;
        p.box = level(_data[7] & 0x0F);
        p.boxCharging = p.box >= 0 && (charging & 0x04) != 0;
    }
    if (p.left < 0 && p.right < 0 && p.box < 0)
    {
        return std::nullopt; // no battery to show
    }
    return p;
}

std::string podsName(uint16_t _model)
{
    switch (_model)
    {
    case 0x200F:
        return "AirPods 2";
    case 0x2013:
        return "AirPods 3";
    case 0x2019:
        return "AirPods 4";
    case 0x201B:
        return "AirPods 4 ANC";
    case 0x200E:
        return "AirPods Pro";
    case 0x2014:
    case 0x2024:
        return "AirPods Pro 2";
    case 0x2027:
        return "AirPods Pro 3";
    case 0x200A:
    case 0x201F:
    case 0x202D:
        return "AirPods Max";
    case 0x2003:
        return "Powerbeats 3";
    case 0x2005:
        return "BeatsX";
    case 0x2006:
        return "Beats Solo 3";
    case 0x2009:
        return "Beats Studio 3";
    case 0x200C:
        return "Beats Solo Pro";
    case 0x200D:
        return "Powerbeats 4";
    case 0x2010:
        return "Beats Flex";
    case 0x2012:
        return "Beats Fit Pro";
    case 0x2017:
        return "Beats Studio Pro";
    case 0x2025:
        return "Beats Solo 4";
    default:
        return "AirPods"; // 0x2002, the first AirPods, and any not known here
    }
}

void Nearby::heard(const Pods &_p, double _t)
{
    rows_.erase(std::remove_if(rows_.begin(), rows_.end(), [&](const HeardPods &_r)
                               { return _r.pods.model == _p.model || _t - _r.t >= NEARBY_FOR_S; }),
                rows_.end());
    rows_.insert(rows_.begin(), HeardPods{_p, _t}); // newest first
}

std::vector<HeardPods> Nearby::recent(double _now) const
{
    std::vector<HeardPods> out;
    for (const HeardPods &r : rows_)
    {
        if (_now - r.t < NEARBY_FOR_S)
        {
            out.push_back(r);
        }
    }
    return out;
}

} // namespace gina
