#pragma once

/*
 * Dropping the weight stream's one-sample glitches.
 *
 * At rest the Gina now and then sends a single sample far from the truth
 * (37767 or 2994 counts among 26945s) and is back to normal on the next one.
 * They recur on a roughly 27 s cycle; see docs/protocol.md.
 *
 * A median of the last three samples removes any glitch that lasts one sample
 * and passes a real change through one sample (about 100 ms) late. It never
 * averages, so a reading never drifts towards a glitch.
 */

#include <cstdint>
#include <optional>

namespace gina
{

class Deglitch
{
public:
    // The filtered reading after this sample, or nothing until three samples
    // have arrived -- the first sample after connecting is as likely as any to
    // be a glitch, so there is nothing trustworthy to say before then.
    std::optional<uint32_t> push(uint32_t _raw);

    // Forget the window, e.g. after a disconnect, so stale samples from before
    // the gap don't vote on the first ones after it.
    void reset();

private:
    uint32_t window_[3] = {0, 0, 0};
    int count_ = 0;
};

} // namespace gina
