#include "../src/heap_observations.h"
#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (false)

#ifdef STACK_TEST_DLL
extern "C" __declspec(dllexport)
#endif
int runHeapTests() {
    using Measurements::includeHeapObservation;
    const uint32_t baseline = 166036;
    const uint32_t snapshots[] = {166036, 163968, 162268, 160720, 163648};
    uint32_t minimum = 161836;
    uint32_t events = 48;
    for (uint32_t value : snapshots) includeHeapObservation(value, minimum, events);
    CHECK(minimum == 160720);
    CHECK(baseline - minimum == 5316);
    CHECK(events == 53);

    // A deeper allocator-hook observation must survive higher phase snapshots.
    minimum = 135416;
    for (uint32_t value : snapshots) includeHeapObservation(value, minimum, events);
    CHECK(minimum == 135416);
    CHECK(events == 58);

    // Zero means no free heap, including on a failed connection; do not skip it.
    includeHeapObservation(0, minimum, events);
    CHECK(minimum == 0);
    includeHeapObservation(UINT32_MAX, minimum, events);
    CHECK(minimum == 0 && events == 60);

    // Reordered/duplicate samples cannot raise the minimum or create extra usage.
    minimum = baseline;
    events = 0;
    includeHeapObservation(baseline + 100, minimum, events);
    includeHeapObservation(baseline, minimum, events);
    CHECK(minimum == baseline && events == 2);
    for (uint32_t i = 5; i > 0; --i) includeHeapObservation(snapshots[i - 1], minimum, events);
    CHECK(minimum == 160720 && events == 7);
    return 0;
}

#ifndef STACK_TEST_DLL
int main() { return runHeapTests(); }
#endif
