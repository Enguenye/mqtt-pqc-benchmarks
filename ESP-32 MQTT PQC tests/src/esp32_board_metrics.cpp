#include "esp32_board_metrics.h"

const char* Esp32BoardMetrics::boardName() const {
    return "ESP32-D0WD-V3";
}

uint32_t Esp32BoardMetrics::cpuHz() const {
    return static_cast<uint32_t>(ESP.getCpuFreqMHz()) * 1000000UL;
}

uint32_t Esp32BoardMetrics::voltageMv() const {
    return BOARD_VOLTAGE_MV;
}

uint32_t Esp32BoardMetrics::activeCurrentMa() const {
    return BOARD_ACTIVE_CURRENT_MA;
}

BoardSnapshot Esp32BoardMetrics::capture() const {
    BoardSnapshot snapshot;
    snapshot.timeUs = micros();
    snapshot.cpuCycles = ESP.getCycleCount();
    snapshot.freeHeap = ESP.getFreeHeap();
    snapshot.maxFreeBlock = ESP.getMaxAllocHeap();
    snapshot.heapFragmentation = 0;
    return snapshot;
}

void Esp32BoardMetrics::yieldToSystem() const {
    delay(1);
}
