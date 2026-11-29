#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

namespace Measurements {
constexpr size_t PayloadBytes = 64;
constexpr uint64_t estimatedCycles(uint32_t us, uint32_t hz) {
    return static_cast<uint64_t>(us) * hz / 1000000ULL;
}
// Subtraction recovers one boundary crossing, but cannot recover full periods.
constexpr bool cyclesValid(uint32_t us, uint32_t hz) {
    return estimatedCycles(us, hz) < (1ULL << 32);
}
constexpr uint32_t protocolTime(uint32_t total, uint32_t transport) {
    return total >= transport ? total - transport : 0;
}
inline void formatU64(uint64_t value, char* output) {
    // Avoid embedded printf variants that omit long-long formatting support.
    char digits[20];
    size_t count = 0;
    do { digits[count++] = static_cast<char>('0' + value % 10); value /= 10; } while (value);
    for (size_t i = 0; i < count; ++i) output[i] = digits[count - i - 1];
    output[count] = '\0';
}
inline void padClientId(char* id) {
    const size_t length = strlen(id);
    if (length < 40) memset(id + length, '-', 40 - length);
    id[40] = '\0';
}
inline void makePayload(char* output, uint32_t sequence, uint32_t sentMs) {
    memset(output, 'x', PayloadBytes);
    char header[40];
    const int length = snprintf(header, sizeof(header), "seq=%010lu,sent_ms=%010lu,",
                                static_cast<unsigned long>(sequence),
                                static_cast<unsigned long>(sentMs));
    memcpy(output, header, static_cast<size_t>(length));
    output[PayloadBytes] = '\0';
}
}
