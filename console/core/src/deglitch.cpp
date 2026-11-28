#include "gina/deglitch.hpp"

#include <algorithm>

namespace gina
{

std::optional<uint32_t> Deglitch::push(uint32_t _raw)
{
    window_[0] = window_[1];
    window_[1] = window_[2];
    window_[2] = _raw;
    if (count_ < 3)
    {
        ++count_;
    }
    if (count_ < 3)
    {
        return std::nullopt;
    }
    const uint32_t a = window_[0];
    const uint32_t b = window_[1];
    const uint32_t c = window_[2];
    return std::max(std::min(a, b), std::min(std::max(a, b), c));
}

void Deglitch::reset()
{
    count_ = 0;
}

} // namespace gina
