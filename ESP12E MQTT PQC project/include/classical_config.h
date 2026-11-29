#pragma once

#if defined(__has_include)
#if __has_include(<monocypher.h>)
#define HAS_MONOCYPHER 1
#ifdef __cplusplus
extern "C" {
#endif
#include <monocypher.h>
#ifdef __cplusplus
}
#endif
#endif
#endif

#ifndef HAS_MONOCYPHER
#define HAS_MONOCYPHER 0
#endif
