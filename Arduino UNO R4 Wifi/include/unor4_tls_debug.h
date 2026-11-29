#pragma once

#if defined(UNOR4_TLS_DEBUG) && UNOR4_TLS_DEBUG && EXPERIMENT_MODE == 2
bool tlsDebugBegin(const char* group);
void tlsDebugStage(const char* stage, int result = 0);
void tlsDebugEnd(int error);
#else
inline bool tlsDebugBegin(const char*) { return true; }
inline void tlsDebugStage(const char*, int = 0) {}
inline void tlsDebugEnd(int) {}
#endif
