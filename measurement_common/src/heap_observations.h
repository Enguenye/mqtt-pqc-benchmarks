#pragma once
#include <stdint.h>

namespace Measurements {
inline void includeHeapObservation(uint32_t available, uint32_t& minimum,
                                   uint32_t& events) {
    if (available < minimum) minimum = available;
    ++events;
}
}
