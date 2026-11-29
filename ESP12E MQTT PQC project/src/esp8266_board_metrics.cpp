#include "esp8266_board_metrics.h"

extern "C" void optimistic_yield(uint32_t interval_us);

const char* Esp8266BoardMetrics::boardName() const {
    return "ESP8266-NodeMCU";
}

uint32_t Esp8266BoardMetrics::cpuHz() const {
    return static_cast<uint32_t>(ESP.getCpuFreqMHz()) * 1000000UL;
}

uint32_t Esp8266BoardMetrics::voltageMv() const {
    return BOARD_VOLTAGE_MV;
}

uint32_t Esp8266BoardMetrics::activeCurrentMa() const {
    return BOARD_ACTIVE_CURRENT_MA;
}

BoardSnapshot Esp8266BoardMetrics::capture() const {
    BoardSnapshot snapshot;
    snapshot.timeUs = micros();
    snapshot.cpuCycles = ESP.getCycleCount();
    snapshot.freeHeap = ESP.getFreeHeap();
    snapshot.maxFreeBlock = ESP.getMaxFreeBlockSize();
    snapshot.heapFragmentation = ESP.getHeapFragmentation();
    return snapshot;
}

void Esp8266BoardMetrics::yieldToSystem() const {
    optimistic_yield(1000);
}
