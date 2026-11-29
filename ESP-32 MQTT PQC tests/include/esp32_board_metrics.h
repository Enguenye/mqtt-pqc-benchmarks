#pragma once

#include "board_metrics_provider.h"

#ifndef BOARD_VOLTAGE_MV
#define BOARD_VOLTAGE_MV 3300
#endif

#ifndef BOARD_ACTIVE_CURRENT_MA
#define BOARD_ACTIVE_CURRENT_MA 120
#endif

class Esp32BoardMetrics : public BoardMetricsProvider {
public:
    const char* boardName() const override;
    uint32_t cpuHz() const override;
    uint32_t voltageMv() const override;
    uint32_t activeCurrentMa() const override;
    BoardSnapshot capture() const override;
    void yieldToSystem() const override;
};
