#pragma once

#if defined(__has_include)
#if __has_include(<oqs/oqs.h>)
#define HAS_LIBOQS 1
#include <oqs/oqs.h>
#endif
#endif

#ifndef HAS_LIBOQS
#define HAS_LIBOQS 0
#endif

#ifndef ENABLE_SIGNATURE_TESTS
#define ENABLE_SIGNATURE_TESTS 0
#endif

#ifndef ENABLE_ML_DSA_SIGNATURE_TEST
#define ENABLE_ML_DSA_SIGNATURE_TEST 0
#endif

#if ENABLE_SIGNATURE_TESTS && ENABLE_ML_DSA_SIGNATURE_TEST && HAS_LIBOQS && defined(OQS_ENABLE_SIG_ml_dsa_44)
#define HAS_LIBOQS_ML_DSA_44 1
#else
#define HAS_LIBOQS_ML_DSA_44 0
#endif
