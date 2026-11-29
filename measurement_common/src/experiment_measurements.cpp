#include "experiment_measurements.h"
#include "measurement_build_config.h"
#include "stack_watermark.h"
#include "heap_observations.h"
#include <stdlib.h>
#if defined(ESP32)
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
extern TaskHandle_t loopTaskHandle;
#elif defined(ESP8266)
#include <cont.h>
#elif !defined(ESP8266)
#include <malloc.h>
extern "C" char __HeapLimit, __StackLimit, __StackTop;
extern "C" void* _sbrk(ptrdiff_t);
#endif

namespace Measurements {
uint32_t cpuHz() {
#if defined(ESP32) || defined(ESP8266)
    return ESP.getCpuFreqMHz() * 1000000UL;
#else
    return F_CPU;
#endif
}

#if MEASUREMENT_DIAGNOSTICS
static MemorySample state;
static bool active, insideHook;
#if defined(ESP32)
static TaskHandle_t owner;
static uint32_t minimumStackFree = InvalidStackWatermark;
#elif !defined(ESP8266)
static uintptr_t paintedEnd;
#endif
static uint32_t freeHeap() {
#if defined(ESP32) || defined(ESP8266)
    return ESP.getFreeHeap();
#else
    return mallinfo().fordblks + reinterpret_cast<uintptr_t>(&__HeapLimit) -
           reinterpret_cast<uintptr_t>(_sbrk(0));
#endif
}
static bool inScope() {
#if defined(ESP32)
    return active && !xPortInIsrContext() && xTaskGetCurrentTaskHandle() == owner;
#else
    return active;
#endif
}
// No allocation, printing or pointer table inside allocator hooks.
static void observe(bool failed = false) {
    if (!inScope() || insideHook) return;
    insideHook = true;
    const uint32_t available = freeHeap();
    includeHeapObservation(available, state.minimum, state.events);
    if (failed) ++state.failures;
    insideHook = false;
}
#endif

void beginMemory() {
#if MEASUREMENT_DIAGNOSTICS
    active = false;
    state = {};
    state.baseline = state.minimum = freeHeap();
#if defined(ESP32)
    owner = xTaskGetCurrentTaskHandle();
    state.stackCapacity = getArduinoLoopTaskStackSize();
#elif defined(ESP8266)
    ESP.resetFreeContStack();
    state.stackCapacity = CONT_STACKSIZE;
#else
    state.stackCapacity = reinterpret_cast<uintptr_t>(&__StackTop) -
                          reinterpret_cast<uintptr_t>(&__StackLimit);
    // Leave a guard below the live frame. Never paint active stack or heap.
    const uint32_t primask = __get_PRIMASK();
    __disable_irq();
    paintedEnd = (__get_MSP() - 256U) & ~uintptr_t(3);
    for (volatile uint32_t* p = reinterpret_cast<uint32_t*>(&__StackLimit);
         reinterpret_cast<uintptr_t>(p) < paintedEnd; ++p) *p = 0xA5A5A5A5;
    if (!primask) __enable_irq();
#endif
    active = true;
#endif
}

MemorySample endMemory() {
    MemorySample result = {};
#if MEASUREMENT_DIAGNOSTICS
    observe();
    active = false;
#if defined(ESP32)
    state.stackFree = InvalidStackWatermark;
#if defined(__XTENSA__) && (portSTACK_GROWTH < 0) && INCLUDE_pxTaskGetStackStart
    if (owner == loopTaskHandle && xTaskGetCurrentTaskHandle() == owner &&
        !xPortInIsrContext()) {
        const uint8_t* base = pxTaskGetStackStart(owner);
        uintptr_t sp;
        __asm__ __volatile__("mov %0, a1" : "=a"(sp) :: "memory");
        const uint32_t available = scanStackWatermark(base, state.stackCapacity, sp);
        if (available != InvalidStackWatermark) {
            if (available < minimumStackFree) minimumStackFree = available;
            state.stackFree = minimumStackFree;
        }
    }
#endif
#elif defined(ESP8266)
    state.stackFree = ESP.getFreeContStack();
#else
    uintptr_t p = reinterpret_cast<uintptr_t>(&__StackLimit);
    while (p < paintedEnd && *reinterpret_cast<volatile uint32_t*>(p) == 0xA5A5A5A5) p += 4;
    state.stackFree = p - reinterpret_cast<uintptr_t>(&__StackLimit);
#endif
    result = state;
#endif
    return result;
}

void includeHeapSnapshots(MemorySample& sample, std::initializer_list<uint32_t> snapshots) {
#if MEASUREMENT_DIAGNOSTICS
    // Merge already captured values: no allocation or fresh heap reads after timing.
    for (uint32_t available : snapshots)
        includeHeapObservation(available, sample.minimum, sample.events);
#else
    (void)sample;
    (void)snapshots;
#endif
}

String memoryJson(const MemorySample& s) {
    String out;
    out.reserve(480);
    const bool stackValid = MEASUREMENT_DIAGNOSTICS && s.stackCapacity != 0 &&
                            s.stackFree <= s.stackCapacity;
    out += ",\"measurement_schema\":2,\"measurement_diagnostics\":";
    out += MEASUREMENT_DIAGNOSTICS ? "true" : "false";
    out += ",\"heap_min_observed_b\":";
    out += MEASUREMENT_DIAGNOSTICS ? String(s.minimum) : String("null");
    out += ",\"heap_peak_delta_observed_b\":";
    out += MEASUREMENT_DIAGNOSTICS ? String(s.baseline - s.minimum) : String("null");
    out += ",\"heap_observation_events\":";
    out += MEASUREMENT_DIAGNOSTICS ? String(s.events) : String("null");
    out += ",\"allocation_failures\":";
    out += MEASUREMENT_DIAGNOSTICS ? String(s.failures) : String("null");
    out += ",\"stack_capacity_b\":";
    out += MEASUREMENT_DIAGNOSTICS ? String(s.stackCapacity) : String("null");
    out += ",\"stack_free_watermark_b\":";
    out += stackValid ? String(s.stackFree) : String("null");
    out += ",\"stack_used_watermark_b\":";
    out += stackValid ?
           String(s.stackCapacity - s.stackFree) : String("null");
    out += ",\"stack_scope\":\"";
#if !MEASUREMENT_DIAGNOSTICS
    out += "disabled";
#elif defined(ESP32)
    out += "loop_task_lifetime";
#elif defined(ESP8266)
    out += "sample_continuation_stack";
#else
    out += "sample_main_stack_guard256";
#endif
    out += "\"";
    out += ",\"stack_measurement_valid\":";
    out += stackValid ? "true" : "false";
    out += ",\"stack_measurement_method\":\"";
    out += stackMeasurementMethod();
    out += "\"";
    return out;
}

const char* stackMeasurementMethod() {
#if !MEASUREMENT_DIAGNOSTICS
    return "disabled";
#elif defined(ESP32)
    return "freertos_fill_scan_u32_v1";
#elif defined(ESP8266)
    return "arduino_cont_watermark";
#else
    return "reserved_main_stack_guard256";
#endif
}

String cycleJson(uint32_t raw, uint32_t us, uint32_t hz) {
    char estimate[24];
    formatU64(estimatedCycles(us, hz), estimate);
    String out = ",\"cycles_raw32\":" + String(raw);
    out += ",\"cycles_valid\":";
    out += cyclesValid(us, hz) ? "true" : "false";
    out += ",\"cycles_est\":";
    out += estimate;
    out += ",\"cycles_est_method\":\"elapsed_us_times_cpu_hz\"";
    return out;
}

void printBuildConfig() {
    Serial.print(F(MEASUREMENT_BUILD_JSON_PREFIX));
    Serial.print(",\"cpu_hz\":");
    Serial.print(cpuHz());
    Serial.print(",\"compiler\":\"");
    Serial.print(__VERSION__);
    Serial.print("\",\"stack_measurement_method\":\"");
    Serial.print(stackMeasurementMethod());
    Serial.println("\"}");
}
}

#if MEASUREMENT_DIAGNOSTICS
extern "C" {
void* __real_malloc(size_t);
void* __real_calloc(size_t, size_t);
void* __real_realloc(void*, size_t);
void __real_free(void*);
void* __wrap_malloc(size_t n) {
    void* p = __real_malloc(n);
    Measurements::observe(!p && n != 0);
    return p;
}
void* __wrap_calloc(size_t n, size_t size) {
    void* p = __real_calloc(n, size);
    Measurements::observe(!p && n != 0 && size != 0);
    return p;
}
void* __wrap_realloc(void* p, size_t n) {
    Measurements::observe();
    void* next = __real_realloc(p, n);
    Measurements::observe(!next && n != 0);
    return next;
}
void __wrap_free(void* p) {
    Measurements::observe();
    __real_free(p);
}
}
#endif
