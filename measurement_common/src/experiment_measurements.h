#pragma once
#include <Arduino.h>
#include <initializer_list>
#include "measurement_math.h"
#ifndef MEASUREMENT_DIAGNOSTICS
#define MEASUREMENT_DIAGNOSTICS 0
#endif

namespace Measurements {
class ScopedMicros {
public:
    explicit ScopedMicros(uint32_t& result) : result_(result), start_(micros()) { result_ = 0; }
    ~ScopedMicros() { finish(); }
    void finish() { if (active_) { result_ = micros() - start_; active_ = false; } }
private:
    uint32_t& result_;
    uint32_t start_;
    bool active_ = true;
};
struct MemorySample {
    uint32_t baseline;
    uint32_t minimum;
    uint32_t events;
    uint32_t failures;
    uint32_t stackCapacity;
    uint32_t stackFree;
};
void beginMemory();
MemorySample endMemory();
void includeHeapSnapshots(MemorySample& sample, std::initializer_list<uint32_t> snapshots);
String memoryJson(const MemorySample& sample);
const char* stackMeasurementMethod();
String cycleJson(uint32_t raw, uint32_t durationUs, uint32_t hz);
uint32_t cpuHz();
void printBuildConfig();
}
