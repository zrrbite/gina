#include "gina/decode.hpp"

namespace gina
{

std::optional<uint32_t> decodeLe(const uint8_t *_data, std::size_t _n)
{
    if (_data == nullptr || (_n != 1 && _n != 2 && _n != 4))
    {
        return std::nullopt;
    }
    uint32_t v = 0;
    for (std::size_t i = 0; i < _n; ++i)
    {
        v |= static_cast<uint32_t>(_data[i]) << (8 * i);
    }
    return v;
}

double countsToGrams(double _deltaCounts, uint32_t _countsPerKg)
{
    if (_countsPerKg == 0)
    {
        return 0.0;
    }
    return _deltaCounts * 1000.0 / static_cast<double>(_countsPerKg);
}

} // namespace gina
