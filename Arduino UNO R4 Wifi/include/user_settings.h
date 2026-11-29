#pragma once
#include "../../wolfssl/user_settings.h"
#define SINGLE_THREADED
#define NO_ASN_TIME
#define WOLFSSL_SP_SMALL
#define WOLFSSL_SP_NO_ASM

#ifndef UNOR4_TLS_DEBUG
#define UNOR4_TLS_DEBUG 0
#endif
#if UNOR4_TLS_DEBUG
#ifdef __cplusplus
extern "C" {
#endif
int unor4TlsTraceError(int error, const char* name, const char* file, int line);
#ifdef __cplusplus
}
#endif
// Use upstream error-code tracing without verbose logging or secret dumps.
#define WOLFSSL_DEBUG_TRACE_ERROR_CODES
#define WC_ERR_TRACE(label) \
    (((label) == -173 || (label) == -125 || (label) == -303 || (label) == -342) \
        ? unor4TlsTraceError((label), #label, __FILE__, __LINE__) : (label))
#endif
