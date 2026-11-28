#pragma once

/*
 * Dropping the weight stream's glitches.
 *
 * At rest the Gina now and then sends samples far from the truth (37767 or
 * 2994 counts among 26945s) and is back to normal straight after. Most last
 * one sample; one in the 2026-11-28 capture lasted two (35658, 35658, right
 * after a 0.5 s pause in notifications). They recur on a roughly 27 s cycle;
 * see docs/protocol.md.
 *
 * A median of the last five samples removes any glitch of up to two samples
 * and passes a real change through two samples (about 200 ms) late. It never
 * averages, so a reading never drifts towards a glitch. Three samples was not
 * enough: it let the two-sample glitch through as a 400 g jump on screen.
 */

#include <cstdint>
#include <optional>

namespace gina
{

class Deglitch
{
public:
    static constexpr int WINDOW = 5;

    // The filtered reading after this sample, or nothing until the window is
    // full -- the first samples after connecting are as likely as any to be
    // glitches, so there is nothing trustworthy to say before then.
    std::optional<uint32_t> push(uint32_t _raw);

    // Forget the window, e.g. after a disconnect, so stale samples from before
    // the gap don't vote on the first ones after it.
    void reset();

private:
    uint32_t window_[WINDOW] = {};
    int count_ = 0;
    int next_ = 0;
};

} // namespace gina
