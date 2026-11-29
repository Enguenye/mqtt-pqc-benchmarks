#pragma once
#include <stdint.h>

namespace Measurements {
constexpr uint32_t InvalidStackWatermark = UINT32_MAX;
constexpr uint32_t StackScanGuard = 256;

// Read the existing downward-growing stack's fill pattern, never its live frames.
inline uint32_t scanStackWatermark(const volatile uint8_t* base, uint32_t capacity,
                                   uintptr_t currentSp) {
    const uintptr_t start = reinterpret_cast<uintptr_t>(base);
    if (!base || capacity == 0 || start > UINTPTR_MAX - capacity ||
        currentSp <= start || currentSp > start + capacity ||
        currentSp - start <= StackScanGuard) return InvalidStackWatermark;

    const uint32_t limit = static_cast<uint32_t>(currentSp - start - StackScanGuard);
    uint32_t freeBytes = 0;
    while (freeBytes < limit && base[freeBytes] == 0xA5) ++freeBytes;
    // A completely untouched scan region does not establish a watermark boundary.
    return freeBytes < limit ? freeBytes : InvalidStackWatermark;
}
}
