#include "../src/measurement_math.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
static_assert(Measurements::estimatedCycles(66685238, 240000000) == 16004457120ULL, "Frodo 64-bit estimate");
static_assert(!Measurements::cyclesValid(66685238, 240000000), "Frodo raw counter is ambiguous");
static_assert(Measurements::cyclesValid(17895697, 240000000), "Below one full cycle period");
static_assert(!Measurements::cyclesValid(17895698, 240000000), "Above one full cycle period");
static_assert(Measurements::estimatedCycles(UINT32_MAX, 240000000) == 1030792150800ULL, "No 32-bit multiply overflow");
static_assert(Measurements::protocolTime(2000, 1500) == 500, "Subtract complete transport");
static_assert(Measurements::protocolTime(1000, 1500) == 0, "No subtraction underflow");
int main() {
    using namespace Measurements;
    assert(estimatedCycles(66685238, 240000000) == 16004457120ULL);
    assert(!cyclesValid(66685238, 240000000));
    assert(!cyclesValid(22130820, 240000000));
    assert(cyclesValid(391504, 240000000));
    assert(cyclesValid(17895697, 240000000));
    assert(!cyclesValid(17895698, 240000000));
    assert(cyclesValid(71732, 48000000));
    assert(estimatedCycles(UINT32_MAX, 240000000) == 1030792150800ULL);
    assert(protocolTime(2000, 1500) == 500);
    assert(protocolTime(1000, 1500) == 0);
    char number[21];
    formatU64(16004457120ULL, number);
    assert(strcmp(number, "16004457120") == 0);
    formatU64(UINT64_MAX, number);
    assert(strcmp(number, "18446744073709551615") == 0);
    formatU64(0, number);
    assert(strcmp(number, "0") == 0);
    char client[56] = "bench-123";
    padClientId(client);
    assert(strlen(client) == 40 && strncmp(client, "bench-123", 9) == 0);
    const uint32_t values[] = {0, 1, 9, 10, 99999, UINT32_MAX};
    for (uint32_t sequence : values) for (uint32_t timestamp : values) {
        char buffer[PayloadBytes + 2];
        memset(buffer, '!', sizeof(buffer));
        makePayload(buffer, sequence, timestamp);
        assert(strlen(buffer) == 64);
        assert(buffer[65] == '!');
        unsigned long seq = 0, time = 0;
        assert(sscanf(buffer, "seq=%lu,sent_ms=%lu,", &seq, &time) == 2);
        assert(seq == sequence && time == timestamp);
    }
    puts("Cycle overflow, timing subtraction and 36 fixed-payload cases passed.");
}
