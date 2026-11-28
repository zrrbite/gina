#include "gina/deglitch.hpp"

#include <algorithm>

namespace gina
{

std::optional<uint32_t> Deglitch::push(uint32_t _raw)
{
    window_[next_] = _raw;
    next_ = (next_ + 1) % WINDOW;
    if (count_ < WINDOW)
    {
        ++count_;
    }
    if (count_ < WINDOW)
    {
        return std::nullopt;
    }
    uint32_t sorted[WINDOW];
    std::copy(window_, window_ + WINDOW, sorted);
    std::nth_element(sorted, sorted + WINDOW / 2, sorted + WINDOW);
    return sorted[WINDOW / 2];
}

void Deglitch::reset()
{
    count_ = 0;
    next_ = 0;
}

} // namespace gina
