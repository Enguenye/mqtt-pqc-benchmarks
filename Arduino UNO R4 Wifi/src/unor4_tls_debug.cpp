#include "unor4_tls_debug.h"

#if defined(UNOR4_TLS_DEBUG) && UNOR4_TLS_DEBUG && EXPERIMENT_MODE == 2
#include "unor4_board_metrics.h"
#include <wolfssl/wolfcrypt/memory.h>
#include <stdlib.h>
#include <string.h>

extern "C" char __StackLimit;

namespace {
bool active = false;
const char* stageName = "idle";
uint32_t minHeap;
int32_t minStack;
uint32_t failedAllocations;
uint32_t traces;

int32_t stackHeadroom() {
    return static_cast<int32_t>(__get_MSP() -
        reinterpret_cast<uintptr_t>(&__StackLimit));
}

void sampleMemory() {
    const uint32_t heap = UnoR4BoardMetrics::freeHeap();
    const int32_t stack = stackHeadroom();
    if (heap < minHeap) minHeap = heap;
    if (stack < minStack) minStack = stack;
}

void memoryFields() {
    Serial.print(" heap_b=");
    Serial.print(UnoR4BoardMetrics::freeHeap());
    Serial.print(" stack_headroom_b=");
    Serial.println(stackHeadroom());
}

void allocationResult(void* ptr, size_t size, const char* operation) {
    if (!active) return;
    sampleMemory();
    if (ptr == nullptr && size != 0) {
        ++failedAllocations;
        if (failedAllocations <= 8) {
            Serial.print("# tls_debug alloc_fail operation=");
            Serial.print(operation);
            Serial.print(" requested_b=");
            Serial.print(static_cast<unsigned long>(size));
            Serial.print(" stage=");
            Serial.print(stageName);
            memoryFields();
        }
    }
}

void* debugMalloc(size_t size) {
    void* ptr = malloc(size);
    allocationResult(ptr, size, "malloc");
    return ptr;
}

void debugFree(void* ptr) { free(ptr); }

void* debugRealloc(void* ptr, size_t size) {
    void* result = realloc(ptr, size);
    allocationResult(result, size, "realloc");
    return result;
}
}

extern "C" int unor4TlsTraceError(int error, const char* name,
                                   const char* file, int line) {
    if (active) {
        sampleMemory();
        if (++traces <= 32) {
            const char* slash = strrchr(file, '/');
            const char* backslash = strrchr(file, '\\');
            if (backslash && (!slash || backslash > slash)) slash = backslash;
            Serial.print("# tls_debug error_origin code=");
            Serial.print(error);
            Serial.print(" name=");
            Serial.print(name);
            Serial.print(" file=");
            Serial.print(slash ? slash + 1 : file);
            Serial.print(" line=");
            Serial.print(line);
            Serial.print(" stage=");
            Serial.print(stageName);
            memoryFields();
        }
    }
    return error;
}

bool tlsDebugBegin(const char* group) {
    // Install before the first wolfSSL allocation. Use the same libc allocator,
    // with no per-allocation metadata that would consume scarce target RAM.
    static bool installed = false;
    if (!installed) {
        if (wolfSSL_SetAllocators(debugMalloc, debugFree, debugRealloc) != 0) {
            Serial.println("# tls_debug allocator_hook_failed");
            return false;
        }
        installed = true;
    }
    active = true;
    minHeap = UINT32_MAX;
    minStack = INT32_MAX;
    failedAllocations = traces = 0;
    Serial.print("# tls_debug begin group=");
    Serial.println(group);
    Serial.println("# tls_debug DIAGNOSTIC RUN: timings/memory differ from release builds");
    tlsDebugStage("tls_setup");
    return true;
}

void tlsDebugStage(const char* stage, int result) {
    if (!active) return;
    stageName = stage;
    sampleMemory();
    Serial.print("# tls_debug stage=");
    Serial.print(stage);
    Serial.print(" result=");
    Serial.print(result);
    memoryFields();
}

void tlsDebugEnd(int error) {
    if (!active) return;
    sampleMemory();
    Serial.print("# tls_debug end error=");
    Serial.print(error);
    Serial.print(" alloc_failures=");
    Serial.print(failedAllocations);
    Serial.print(" sampled_min_heap_b=");
    Serial.print(minHeap);
    Serial.print(" sampled_min_stack_headroom_b=");
    Serial.print(minStack);
    Serial.print(" error_traces=");
    Serial.println(traces);
    active = false;
}
#endif
