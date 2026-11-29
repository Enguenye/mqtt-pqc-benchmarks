#pragma once

#include <Arduino.h>

struct BoardSnapshot {
    uint32_t timeUs;
    uint32_t cpuCycles;
    uint32_t freeHeap;
    uint32_t maxFreeBlock;
    uint8_t heapFragmentation;
};

class BoardMetricsProvider {
public:
    virtual ~BoardMetricsProvider() {}

    virtual const char* boardName() const = 0;
    virtual uint32_t cpuHz() const = 0;
    virtual uint32_t voltageMv() const = 0;
    virtual uint32_t activeCurrentMa() const = 0;
    virtual BoardSnapshot capture() const = 0;
    virtual void yieldToSystem() const = 0;

    uint32_t estimateEnergyUj(uint32_t durationUs, uint32_t currentMa) const {
        return static_cast<uint32_t>(
            (static_cast<uint64_t>(durationUs) * voltageMv() * currentMa) / 1000000ULL);
    }
};
