#pragma once
#include "board_metrics_provider.h"

#ifndef UNOR4_KEM_RAM_GUARD
#define UNOR4_KEM_RAM_GUARD 1
#endif

#ifndef BOARD_VOLTAGE_MV
#define BOARD_VOLTAGE_MV 5000
#endif
#ifndef BOARD_ACTIVE_CURRENT_MA
#define BOARD_ACTIVE_CURRENT_MA 0
#endif

class UnoR4BoardMetrics : public BoardMetricsProvider {
public:
    void begin();
    const char* boardName() const override { return "Arduino-UNO-R4-WiFi"; }
    uint32_t cpuHz() const override { return F_CPU; }
    uint32_t voltageMv() const override { return BOARD_VOLTAGE_MV; }
    uint32_t activeCurrentMa() const override { return BOARD_ACTIVE_CURRENT_MA; }
    BoardSnapshot capture() const override;
    void yieldToSystem() const override { delay(1); }
    static uint32_t freeHeap();
    static bool randomBytes(uint8_t* output, size_t length);
    static bool kemFits(const char* algorithm, size_t bufferBytes);
};
