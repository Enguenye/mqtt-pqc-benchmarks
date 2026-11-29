#include "../src/stack_watermark.h"
#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (false)

static void fill(uint8_t* bytes, uint32_t count) {
    for (uint32_t i = 0; i < count; ++i) bytes[i] = 0xA5;
}

#ifdef STACK_TEST_DLL
extern "C" __declspec(dllexport)
#endif
int runStackTests() {
    using namespace Measurements;
    static uint8_t stack[98304];
    const uintptr_t start = reinterpret_cast<uintptr_t>(stack);
    const uintptr_t sp = start + sizeof(stack);
    const uint32_t boundaries[] = {0, 28616, 32120, 65535, 65536, 94152, 98047};
    for (uint32_t boundary : boundaries) {
        fill(stack, sizeof(stack));
        stack[boundary] = 0;
        CHECK(scanStackWatermark(stack, sizeof(stack), sp) == boundary);
        for (uint32_t i = 0; i < sizeof(stack); ++i)
            CHECK(stack[i] == (i == boundary ? 0 : 0xA5));
    }
    fill(stack, sizeof(stack));
    CHECK(scanStackWatermark(stack, sizeof(stack), sp) == InvalidStackWatermark);
    // A changed byte in the guard or beyond SP must not be used as a boundary.
    stack[98048] = 0;
    CHECK(scanStackWatermark(stack, sizeof(stack), sp) == InvalidStackWatermark);
    stack[1000] = 0;
    CHECK(scanStackWatermark(stack, sizeof(stack), start + 1000) == InvalidStackWatermark);
    CHECK(scanStackWatermark(nullptr, sizeof(stack), sp) == InvalidStackWatermark);
    CHECK(scanStackWatermark(stack, 0, sp) == InvalidStackWatermark);
    CHECK(scanStackWatermark(stack, sizeof(stack), start - 1) == InvalidStackWatermark);
    CHECK(scanStackWatermark(stack, sizeof(stack), sp + 1) == InvalidStackWatermark);
    CHECK(scanStackWatermark(stack, sizeof(stack), start + StackScanGuard) == InvalidStackWatermark);
    CHECK(scanStackWatermark(reinterpret_cast<const uint8_t*>(UINTPTR_MAX - 10),
                             20, UINTPTR_MAX - 1) == InvalidStackWatermark);
    return 0;
}

#ifndef STACK_TEST_DLL
int main() { return runStackTests(); }
#endif
