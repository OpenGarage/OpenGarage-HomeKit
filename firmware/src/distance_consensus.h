#pragma once
#include <algorithm>
#include <stdint.h>

namespace og_filter {
// Zero marks an unusable echo. Return the number of usable inputs if the
// window yields a distance, or zero when the chosen filter cannot resolve it.
// [low, high] bounds the echo values that contributed to the result: every
// usable echo for Median, the tightest five for Consensus.
inline unsigned filter_window(const uint32_t (&echoes)[7], bool consensus,
                              uint32_t margin, uint32_t &result,
                              uint32_t *low = nullptr, uint32_t *high = nullptr) {
    uint32_t sorted[7];
    unsigned count = 0;
    for (uint32_t echo : echoes) {
        if (echo) sorted[count++] = echo;
    }
    if (!count || (consensus && count < 5)) return 0;
    std::sort(sorted, sorted + count);
    if (!consensus) {
        result = (sorted[(count - 1) / 2] + sorted[count / 2]) / 2;
        if (low) *low = sorted[0];
        if (high) *high = sorted[count - 1];
        return count;
    }

    unsigned best = 0;
    for (unsigned i = 1; i + 4 < count; ++i) {
        if (sorted[i + 4] - sorted[i] < sorted[best + 4] - sorted[best])
            best = i;
    }
    if (sorted[best + 4] - sorted[best] > margin) return 0;
    uint32_t sum = 0;
    for (unsigned i = best; i < best + 5; ++i) sum += sorted[i];
    result = sum / 5;
    if (low) *low = sorted[best];
    if (high) *high = sorted[best + 4];
    return count;
}
}  // namespace og_filter
