#include "unor4_board_metrics.h"
#include <errno.h>
#include <malloc.h>
#include <string.h>

extern "C" {
extern char __HeapBase, __HeapLimit;
fsp_err_t HW_SCE_McuSpecificInit(void);
fsp_err_t HW_SCE_RNG_Read(uint32_t* output);
}

static uintptr_t heapBreak = reinterpret_cast<uintptr_t>(&__HeapBase);

// Bound newlib's arena below the reserved stack, not merely below the current SP.
extern "C" void* _sbrk(ptrdiff_t increment) {
    const uintptr_t limit = reinterpret_cast<uintptr_t>(&__HeapLimit);
    if (increment < 0 || static_cast<uintptr_t>(increment) > limit - heapBreak) {
        errno = ENOMEM;
        return reinterpret_cast<void*>(-1);
    }
    void* previous = reinterpret_cast<void*>(heapBreak);
    heapBreak += increment;
    return previous;
}

void UnoR4BoardMetrics::begin() {
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

uint32_t UnoR4BoardMetrics::freeHeap() {
    const struct mallinfo info = mallinfo();
    return static_cast<uint32_t>(info.fordblks +
        reinterpret_cast<uintptr_t>(&__HeapLimit) - heapBreak);
}

BoardSnapshot UnoR4BoardMetrics::capture() const {
    return {micros(), DWT->CYCCNT, freeHeap(), UINT32_MAX, UINT8_MAX};
}

bool UnoR4BoardMetrics::randomBytes(uint8_t* output, size_t length) {
    static bool initialized = false;
    if (!initialized) {
        if (HW_SCE_McuSpecificInit() != FSP_SUCCESS) return false;
        initialized = true;
    }
    while (length != 0) {
        uint32_t block[4];
        if (HW_SCE_RNG_Read(block) != FSP_SUCCESS) return false;
        const size_t bytes = length < sizeof(block) ? length : sizeof(block);
        memcpy(output, block, bytes);
        output += bytes;
        length -= bytes;
        volatile uint32_t* wipe = block;
        for (size_t i = 0; i < 4; ++i) wipe[i] = 0;
    }
    return true;
}

bool UnoR4BoardMetrics::kemFits(const char* algorithm, size_t bufferBytes) {
#if !UNOR4_KEM_RAM_GUARD
    // Explicit experiment override, not a claim that the implementation fits.
    // The bounded allocator and runner's allocation-failure checks still apply.
    (void)algorithm;
    (void)bufferBytes;
    return true;
#else
    // ARM .su reports: HQC vect_mul alone 39928 B; Frodo decaps alone 72000 B.
    if (strcmp(algorithm, "HQC-1") == 0 || strstr(algorithm, "FrodoKEM") != nullptr)
        return false;
    // NTRU's nested keygen frames exceed the default 12 KiB stack budget.
    if (strstr(algorithm, "NTRU") != nullptr) return false;
    return freeHeap() > bufferBytes + 4096;
#endif
}

// Compatibility hook in the locally patched liboqs source. No ESP watchdog on RA4M1.
extern "C" void oqs_esp8266_yield(void) {}
