#pragma once

#include <Arduino.h>

#include "board_metrics_provider.h"
#include <experiment_measurements.h>
#include "classical_config.h"
#include "pqc_config.h"

enum ExperimentKind {
    EXP_PQC_ONLY,
    EXP_BEARSSL_X25519_ONLY,
    EXP_EC_SIGNATURE_ONLY,
    EXP_PQC_SIGNATURE_ONLY
};

struct ExperimentResult {
    Measurements::MemorySample memory;
    ExperimentKind kind;
    const char* algorithm;
    uint32_t sampleId;
    bool ok;
    bool secretsMatch;
    int keypairStatus;
    int encapsStatus;
    int decapsStatus;
    uint32_t totalUs;
    uint32_t totalCycles;
    uint32_t keypairUs;
    uint32_t encapsUs;
    uint32_t decapsUs;
    uint32_t partyAKeypairUs;
    uint32_t partyBKeypairUs;
    uint32_t partyASharedUs;
    uint32_t partyBSharedUs;
    uint32_t kdfUs;
    uint32_t signUs;
    uint32_t verifyUs;
    uint32_t energyUjEst;
    uint32_t heapBefore;
    uint32_t heapAfterAlloc;
    uint32_t heapAfter;
    uint32_t maxFreeBlockBefore;
    uint32_t maxFreeBlockAfter;
    uint8_t heapFragBefore;
    uint8_t heapFragAfter;
    size_t publicKeyBytes;
    size_t secretKeyBytes;
    size_t ciphertextBytes;
    size_t sharedSecretBytes;
    size_t signatureBytes;
    size_t messageBytes;
};

class ExperimentRunner {
public:
    explicit ExperimentRunner(BoardMetricsProvider& board);

    bool begin();
    void runBatch(uint32_t sampleId);
    ExperimentResult runPqcOnly(uint32_t sampleId);
    ExperimentResult runBearsslX25519Only(uint32_t sampleId);
    ExperimentResult runEcSignatureOnly(uint32_t sampleId);
    ExperimentResult runPqcSignatureOnly(uint32_t sampleId);
    bool publishResult(const ExperimentResult& result);
    String resultToJson(const ExperimentResult& result) const;

private:
    BoardMetricsProvider& board_;

#if HAS_LIBOQS
    ExperimentResult runKemOnly(uint32_t sampleId, const char* algorithm);
#endif
#if HAS_LIBOQS_ML_DSA_44
    OQS_SIG* oqsSig_;
#endif

    const char* kindName(ExperimentKind kind) const;
    const char* algorithmName(ExperimentKind kind) const;
    void initResult(ExperimentResult& result, ExperimentKind kind, uint32_t sampleId) const;
    ExperimentResult runBearsslX25519(uint32_t sampleId, ExperimentKind kind);
    ExperimentResult runEcSignature(uint32_t sampleId, ExperimentKind kind);
    ExperimentResult runPqcSignature(uint32_t sampleId, ExperimentKind kind);
    void finishResult(ExperimentResult& result,
                      const BoardSnapshot& before,
                      const BoardSnapshot& after,
                      uint32_t currentMa) const;
};
