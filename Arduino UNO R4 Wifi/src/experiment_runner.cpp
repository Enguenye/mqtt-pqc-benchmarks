#include "experiment_runner.h"
#include "unor4_board_metrics.h"

#include <stdlib.h>
#include <string.h>

#if ENABLE_SIGNATURE_TESTS
#if !defined(ARDUINO_ARCH_ESP32)
#include <StackThunk.h>
#endif
#endif
#include <bearssl/bearssl.h>

#ifndef CORE_MOCK
#define CORE_MOCK 0
#endif

#ifndef DISABLE_SOFT_WDT_DURING_CRYPTO
#define DISABLE_SOFT_WDT_DURING_CRYPTO 1
#endif

#ifndef ENABLE_KEM_MLKEM512
#define ENABLE_KEM_MLKEM512 1
#endif

#ifndef ENABLE_KEM_HQC1
#define ENABLE_KEM_HQC1 0
#endif

#ifndef ENABLE_KEM_NTRU_HPS_2048_509
#define ENABLE_KEM_NTRU_HPS_2048_509 0
#endif

#ifndef ENABLE_KEM_FRODOKEM_640_SHAKE
#define ENABLE_KEM_FRODOKEM_640_SHAKE 0
#endif

#if ENABLE_SIGNATURE_TESTS
extern "C" size_t benchmark_br_ec_compute_pub(const br_ec_impl* impl,
                                              br_ec_public_key* pk,
                                              void* kbuf,
                                              const br_ec_private_key* sk) {
    return br_ec_compute_pub(impl, pk, kbuf, sk);
}

extern "C" size_t benchmark_br_ecdsa_i15_sign_raw(const br_ec_impl* impl,
                                                  const br_hash_class* hf,
                                                  const void* hashValue,
                                                  const br_ec_private_key* sk,
                                                  void* sig) {
    return br_ecdsa_i15_sign_raw(impl, hf, hashValue, sk, sig);
}

extern "C" uint32_t benchmark_br_ecdsa_i15_vrfy_raw(const br_ec_impl* impl,
                                                    const void* hash,
                                                    size_t hashLen,
                                                    const br_ec_public_key* pk,
                                                    const void* sig,
                                                    size_t sigLen) {
    return br_ecdsa_i15_vrfy_raw(impl, hash, hashLen, pk, sig, sigLen);
}

#if !CORE_MOCK
make_stack_thunk(benchmark_br_ec_compute_pub);
make_stack_thunk(benchmark_br_ecdsa_i15_sign_raw);
make_stack_thunk(benchmark_br_ecdsa_i15_vrfy_raw);

extern "C" size_t thunk_benchmark_br_ec_compute_pub(const br_ec_impl* impl,
                                                    br_ec_public_key* pk,
                                                    void* kbuf,
                                                    const br_ec_private_key* sk);
extern "C" size_t thunk_benchmark_br_ecdsa_i15_sign_raw(const br_ec_impl* impl,
                                                        const br_hash_class* hf,
                                                        const void* hashValue,
                                                        const br_ec_private_key* sk,
                                                        void* sig);
extern "C" uint32_t thunk_benchmark_br_ecdsa_i15_vrfy_raw(const br_ec_impl* impl,
                                                          const void* hash,
                                                          size_t hashLen,
                                                          const br_ec_public_key* pk,
                                                          const void* sig,
                                                          size_t sigLen);
#endif
#endif

static const size_t SIGNATURE_MESSAGE_BYTES = 32;
#if HAS_LIBOQS
static const char* const KEM_ALGORITHMS[] = {
#if ENABLE_KEM_MLKEM512
    OQS_KEM_alg_ml_kem_512,
#endif
#if ENABLE_KEM_HQC1
    OQS_KEM_alg_hqc_1,
#endif
#if ENABLE_KEM_NTRU_HPS_2048_509
    OQS_KEM_alg_ntru_hps2048509,
#endif
#if ENABLE_KEM_FRODOKEM_640_SHAKE
    OQS_KEM_alg_frodokem_640_shake,
#endif
};
static const size_t KEM_ALGORITHM_COUNT = sizeof(KEM_ALGORITHMS) / sizeof(KEM_ALGORITHMS[0]);
#endif
#if ENABLE_SIGNATURE_TESTS
static const size_t P256_PRIVATE_KEY_BYTES = 32;
#endif

static void beginBlockingCrypto() {
}

static void endBlockingCrypto() {
}

static void recoverAfterExperimentRow() {
    delay(50);
}

#if ENABLE_SIGNATURE_TESTS
static void ensureBearsslStackThunk() {
#if defined(ARDUINO_ARCH_ESP32)
    return;
#else
    static bool stackThunkReady = false;
    if (!stackThunkReady) {
        stack_thunk_add_ref();
        stackThunkReady = true;
    }
#endif
}
#endif

#if ENABLE_SIGNATURE_TESTS
static void fillExperimentMessage(uint8_t* message, size_t messageBytes, uint32_t sampleId) {
    uint32_t state = 0xC0DEF00D ^ sampleId;
    for (size_t i = 0; i < messageBytes; i++) {
        state = state * 1664525UL + 1013904223UL;
        message[i] = static_cast<uint8_t>(state >> 24);
    }
}

static void generateP256PrivateScalar(uint8_t* privateKey) {
    for (size_t i = 0; i < P256_PRIVATE_KEY_BYTES; i++) {
        privateKey[i] = static_cast<uint8_t>(random(0, 256));
    }

    privateKey[0] &= 0x7F;
    bool anyNonZero = false;
    for (size_t i = 0; i < P256_PRIVATE_KEY_BYTES; i++) {
        anyNonZero = anyNonZero || privateKey[i] != 0;
    }
    if (!anyNonZero) {
        privateKey[P256_PRIVATE_KEY_BYTES - 1] = 1;
    }
}
#endif

#if HAS_MONOCYPHER
static void generateX25519PrivateKey(uint8_t* privateKey) {
    if (!UnoR4BoardMetrics::randomBytes(privateKey, 32)) abort();
}

static void deriveMonocypherX25519Secret(const uint8_t* rawSharedSecret,
                                         const uint8_t* partyAPublic,
                                         const uint8_t* partyBPublic,
                                         uint8_t* derivedSecret) {
    static const char infoLabel[] = "ECDH-X25519-BLAKE2b";
    uint8_t material[sizeof(infoLabel) - 1 + 96];

    memcpy(material, infoLabel, sizeof(infoLabel) - 1);
    memcpy(material + sizeof(infoLabel) - 1, rawSharedSecret, 32);
    memcpy(material + sizeof(infoLabel) - 1 + 32, partyAPublic, 32);
    memcpy(material + sizeof(infoLabel) - 1 + 64, partyBPublic, 32);
    crypto_blake2b(derivedSecret, 32, material, sizeof(material));
    crypto_wipe(material, sizeof(material));
}
#endif

ExperimentRunner::ExperimentRunner(BoardMetricsProvider& board)
    : board_(board)
#if HAS_LIBOQS_ML_DSA_44
      ,
      oqsSig_(nullptr)
#endif
{
}

bool ExperimentRunner::begin() {
    return
#if HAS_LIBOQS
        KEM_ALGORITHM_COUNT > 0 ||
#endif
        false;
}

void ExperimentRunner::runBatch(uint32_t sampleId) {
#if HAS_LIBOQS
    for (size_t i = 0; i < KEM_ALGORITHM_COUNT; i++) {
        ExperimentResult pqcOnly = runKemOnly(sampleId, KEM_ALGORITHMS[i]);
        publishResult(pqcOnly);
        recoverAfterExperimentRow();
        board_.yieldToSystem();
    }
#else
    ExperimentResult pqcOnly = runPqcOnly(sampleId);
    publishResult(pqcOnly);
    recoverAfterExperimentRow();
    board_.yieldToSystem();
#endif

    ExperimentResult bearsslX25519 = runBearsslX25519Only(sampleId);
    publishResult(bearsslX25519);
    recoverAfterExperimentRow();
    board_.yieldToSystem();

#if ENABLE_SIGNATURE_TESTS
    ExperimentResult ecSignature = runEcSignatureOnly(sampleId);
    publishResult(ecSignature);
    recoverAfterExperimentRow();
    board_.yieldToSystem();

#if ENABLE_ML_DSA_SIGNATURE_TEST
    ExperimentResult pqcSignature = runPqcSignatureOnly(sampleId);
    publishResult(pqcSignature);
    recoverAfterExperimentRow();
    board_.yieldToSystem();
#endif
#endif
    recoverAfterExperimentRow();
}

ExperimentResult ExperimentRunner::runPqcOnly(uint32_t sampleId) {
#if HAS_LIBOQS && defined(OQS_ENABLE_KEM_ml_kem_512)
    return runKemOnly(sampleId, OQS_KEM_alg_ml_kem_512);
#else
    ExperimentResult result;
    initResult(result, EXP_PQC_ONLY, sampleId);

    BoardSnapshot snapshot = board_.capture();
    result.keypairStatus = -2;
    result.encapsStatus = -2;
    result.decapsStatus = -2;
    finishResult(result, snapshot, snapshot, board_.activeCurrentMa());
    return result;
#endif
}

#if HAS_LIBOQS
ExperimentResult ExperimentRunner::runKemOnly(uint32_t sampleId, const char* algorithm) {
    ExperimentResult result;
    initResult(result, EXP_PQC_ONLY, sampleId);
    result.algorithm = algorithm;

    OQS_KEM* kem = OQS_KEM_new(algorithm);
    if (kem == nullptr) {
        BoardSnapshot snapshot = board_.capture();
        result.keypairStatus = -2;
        result.encapsStatus = -2;
        result.decapsStatus = -2;
        finishResult(result, snapshot, snapshot, board_.activeCurrentMa());
        return result;
    }

    BoardSnapshot before = board_.capture();

    result.publicKeyBytes = kem->length_public_key;
    result.secretKeyBytes = kem->length_secret_key;
    result.ciphertextBytes = kem->length_ciphertext;
    result.sharedSecretBytes = kem->length_shared_secret;
    const size_t buffers = kem->length_public_key + kem->length_secret_key +
                           kem->length_ciphertext + 2 * kem->length_shared_secret;
    if (!UnoR4BoardMetrics::kemFits(algorithm, buffers)) {
        result.keypairStatus = result.encapsStatus = result.decapsStatus = -3;
        result.heapAfterAlloc = before.freeHeap;
        OQS_KEM_free(kem);
        finishResult(result, before, board_.capture(), board_.activeCurrentMa());
        return result;
    }

    uint8_t* publicKey = static_cast<uint8_t*>(malloc(kem->length_public_key));
    uint8_t* secretKey = static_cast<uint8_t*>(malloc(kem->length_secret_key));
    uint8_t* ciphertext = static_cast<uint8_t*>(malloc(kem->length_ciphertext));
    uint8_t* sharedSecretEnc = static_cast<uint8_t*>(malloc(kem->length_shared_secret));
    uint8_t* sharedSecretDec = static_cast<uint8_t*>(malloc(kem->length_shared_secret));

    result.heapAfterAlloc = board_.capture().freeHeap;
    result.publicKeyBytes = kem->length_public_key;
    result.secretKeyBytes = kem->length_secret_key;
    result.ciphertextBytes = kem->length_ciphertext;
    result.sharedSecretBytes = kem->length_shared_secret;

    if (publicKey == nullptr || secretKey == nullptr || ciphertext == nullptr ||
        sharedSecretEnc == nullptr || sharedSecretDec == nullptr) {
        free(publicKey);
        free(secretKey);
        free(ciphertext);
        free(sharedSecretEnc);
        free(sharedSecretDec);
        BoardSnapshot after = board_.capture();
        OQS_KEM_free(kem);
        finishResult(result, before, after, board_.activeCurrentMa());
        return result;
    }

    BoardSnapshot start = board_.capture();

    uint32_t phaseStart = micros();
    beginBlockingCrypto();
    OQS_STATUS keypairStatus = OQS_KEM_keypair(kem, publicKey, secretKey);
    endBlockingCrypto();
    result.keypairUs = micros() - phaseStart;
    result.keypairStatus = static_cast<int>(keypairStatus);
    board_.yieldToSystem();

    OQS_STATUS encapsStatus = OQS_ERROR;
    if (keypairStatus == OQS_SUCCESS) {
        phaseStart = micros();
        beginBlockingCrypto();
        encapsStatus = OQS_KEM_encaps(kem, ciphertext, sharedSecretEnc, publicKey);
        endBlockingCrypto();
    } else {
        phaseStart = micros();
    }
    result.encapsUs = micros() - phaseStart;
    result.encapsStatus = static_cast<int>(encapsStatus);
    board_.yieldToSystem();

    OQS_STATUS decapsStatus = OQS_ERROR;
    if (encapsStatus == OQS_SUCCESS) {
        phaseStart = micros();
        beginBlockingCrypto();
        decapsStatus = OQS_KEM_decaps(kem, sharedSecretDec, ciphertext, secretKey);
        endBlockingCrypto();
    } else {
        phaseStart = micros();
    }
    result.decapsUs = micros() - phaseStart;
    result.decapsStatus = static_cast<int>(decapsStatus);
    board_.yieldToSystem();

    BoardSnapshot end = board_.capture();

    result.ok = keypairStatus == OQS_SUCCESS &&
                encapsStatus == OQS_SUCCESS &&
                decapsStatus == OQS_SUCCESS;
    result.secretsMatch = result.ok &&
                          memcmp(sharedSecretEnc, sharedSecretDec, kem->length_shared_secret) == 0;
    result.ok = result.ok && result.secretsMatch;
    result.totalUs = end.timeUs - start.timeUs;
    result.totalCycles = end.cpuCycles - start.cpuCycles;

    free(publicKey);
    free(secretKey);
    free(ciphertext);
    free(sharedSecretEnc);
    free(sharedSecretDec);
    OQS_KEM_free(kem);

    BoardSnapshot after = board_.capture();
    finishResult(result, before, after, board_.activeCurrentMa());
    return result;
}
#endif

ExperimentResult ExperimentRunner::runBearsslX25519Only(uint32_t sampleId) {
    return runBearsslX25519(sampleId, EXP_BEARSSL_X25519_ONLY);
}

ExperimentResult ExperimentRunner::runEcSignatureOnly(uint32_t sampleId) {
    return runEcSignature(sampleId, EXP_EC_SIGNATURE_ONLY);
}

ExperimentResult ExperimentRunner::runPqcSignatureOnly(uint32_t sampleId) {
    return runPqcSignature(sampleId, EXP_PQC_SIGNATURE_ONLY);
}

ExperimentResult ExperimentRunner::runBearsslX25519(uint32_t sampleId, ExperimentKind kind) {
    ExperimentResult result;
    initResult(result, kind, sampleId);

#if !HAS_MONOCYPHER
    BoardSnapshot snapshot = board_.capture();
    result.keypairStatus = -2;
    result.encapsStatus = -2;
    result.decapsStatus = -2;
    finishResult(result, snapshot, snapshot, board_.activeCurrentMa());
    return result;
#else
    const size_t keyBytes = 32;
    const size_t exchangedPublicKeyBytes = keyBytes * 2;

    BoardSnapshot before = board_.capture();

    uint8_t* partyAPrivate = static_cast<uint8_t*>(malloc(keyBytes));
    uint8_t* partyAPublic = static_cast<uint8_t*>(malloc(keyBytes));
    uint8_t* partyBPrivate = static_cast<uint8_t*>(malloc(keyBytes));
    uint8_t* partyBPublic = static_cast<uint8_t*>(malloc(keyBytes));
    uint8_t* partyAShared = static_cast<uint8_t*>(malloc(keyBytes));
    uint8_t* partyBShared = static_cast<uint8_t*>(malloc(keyBytes));
    uint8_t* rawShared = static_cast<uint8_t*>(malloc(keyBytes));

    result.heapAfterAlloc = board_.capture().freeHeap;
    result.publicKeyBytes = exchangedPublicKeyBytes;
    result.secretKeyBytes = exchangedPublicKeyBytes;
    result.ciphertextBytes = 0;
    result.sharedSecretBytes = keyBytes;

    if (partyAPrivate == nullptr || partyAPublic == nullptr ||
        partyBPrivate == nullptr || partyBPublic == nullptr ||
        partyAShared == nullptr || partyBShared == nullptr || rawShared == nullptr) {
        free(partyAPrivate);
        free(partyAPublic);
        free(partyBPrivate);
        free(partyBPublic);
        free(partyAShared);
        free(partyBShared);
        free(rawShared);
        BoardSnapshot after = board_.capture();
        finishResult(result, before, after, board_.activeCurrentMa());
        return result;
    }

    BoardSnapshot start = board_.capture();

    uint32_t phaseStart = micros();
    generateX25519PrivateKey(partyAPrivate);
    beginBlockingCrypto();
    size_t partyAPublicBytes = br_ec_c25519_m15.mulgen(
        partyAPublic, partyAPrivate, keyBytes, BR_EC_curve25519);
    endBlockingCrypto();
    result.partyAKeypairUs = micros() - phaseStart;
    board_.yieldToSystem();

    phaseStart = micros();
    generateX25519PrivateKey(partyBPrivate);
    beginBlockingCrypto();
    size_t partyBPublicBytes = br_ec_c25519_m15.mulgen(
        partyBPublic, partyBPrivate, keyBytes, BR_EC_curve25519);
    endBlockingCrypto();
    result.partyBKeypairUs = micros() - phaseStart;
    result.keypairUs = result.partyAKeypairUs + result.partyBKeypairUs;
    result.keypairStatus = (partyAPublicBytes == keyBytes && partyBPublicBytes == keyBytes) ? 0 : 1;
    board_.yieldToSystem();

    phaseStart = micros();
    memcpy(rawShared, partyBPublic, keyBytes);
    beginBlockingCrypto();
    uint32_t partyASharedStatus = br_ec_c25519_m15.mul(
        rawShared, keyBytes, partyAPrivate, keyBytes, BR_EC_curve25519);
    endBlockingCrypto();
    uint32_t partyARawSharedUs = micros() - phaseStart;

    phaseStart = micros();
    beginBlockingCrypto();
    deriveMonocypherX25519Secret(rawShared, partyAPublic, partyBPublic, partyAShared);
    endBlockingCrypto();
    uint32_t partyAKdfUs = micros() - phaseStart;

    result.partyASharedUs = partyARawSharedUs + partyAKdfUs;
    result.kdfUs += partyAKdfUs;
    result.encapsUs = result.partyASharedUs;
    result.encapsStatus = partyASharedStatus == 1 ? 0 : 1;
    board_.yieldToSystem();

    phaseStart = micros();
    memcpy(rawShared, partyAPublic, keyBytes);
    beginBlockingCrypto();
    uint32_t partyBSharedStatus = br_ec_c25519_m15.mul(
        rawShared, keyBytes, partyBPrivate, keyBytes, BR_EC_curve25519);
    endBlockingCrypto();
    uint32_t partyBRawSharedUs = micros() - phaseStart;

    phaseStart = micros();
    beginBlockingCrypto();
    deriveMonocypherX25519Secret(rawShared, partyAPublic, partyBPublic, partyBShared);
    endBlockingCrypto();
    uint32_t partyBKdfUs = micros() - phaseStart;

    result.partyBSharedUs = partyBRawSharedUs + partyBKdfUs;
    result.kdfUs += partyBKdfUs;
    result.decapsUs = result.partyBSharedUs;
    result.decapsStatus = partyBSharedStatus == 1 ? 0 : 1;
    board_.yieldToSystem();

    BoardSnapshot end = board_.capture();

    result.secretsMatch = memcmp(partyAShared, partyBShared, keyBytes) == 0;
    result.ok = result.keypairStatus == 0 &&
                result.encapsStatus == 0 &&
                result.decapsStatus == 0 &&
                result.secretsMatch;
    result.totalUs = end.timeUs - start.timeUs;
    result.totalCycles = end.cpuCycles - start.cpuCycles;

    free(partyAPrivate);
    free(partyAPublic);
    free(partyBPrivate);
    free(partyBPublic);
    free(partyAShared);
    free(partyBShared);
    free(rawShared);

    BoardSnapshot after = board_.capture();
    finishResult(result, before, after, board_.activeCurrentMa());
    return result;
#endif
}

ExperimentResult ExperimentRunner::runEcSignature(uint32_t sampleId, ExperimentKind kind) {
    ExperimentResult result;
    initResult(result, kind, sampleId);

#if !ENABLE_SIGNATURE_TESTS
    BoardSnapshot snapshot = board_.capture();
    result.keypairStatus = -2;
    result.encapsStatus = -2;
    result.decapsStatus = -2;
    finishResult(result, snapshot, snapshot, board_.activeCurrentMa());
    return result;
#else
    const size_t publicKeyBytes = 65;
    const size_t secretKeyBytes = 32;
    const size_t signatureBytes = 64;

    BoardSnapshot before = board_.capture();

    br_ec_private_key* privateKey = static_cast<br_ec_private_key*>(malloc(sizeof(br_ec_private_key)));
    br_ec_public_key* publicKey = static_cast<br_ec_public_key*>(malloc(sizeof(br_ec_public_key)));
    uint8_t* privateKeyBuffer = static_cast<uint8_t*>(malloc(BR_EC_KBUF_PRIV_MAX_SIZE));
    uint8_t* publicKeyBuffer = static_cast<uint8_t*>(malloc(BR_EC_KBUF_PUB_MAX_SIZE));
    uint8_t* signature = static_cast<uint8_t*>(malloc(signatureBytes));
    uint8_t* messageDigest = static_cast<uint8_t*>(malloc(SIGNATURE_MESSAGE_BYTES));

    if (privateKey == nullptr || publicKey == nullptr ||
        privateKeyBuffer == nullptr || publicKeyBuffer == nullptr ||
        signature == nullptr || messageDigest == nullptr) {
        result.heapAfterAlloc = board_.capture().freeHeap;
        free(privateKey);
        free(publicKey);
        free(privateKeyBuffer);
        free(publicKeyBuffer);
        free(signature);
        free(messageDigest);
        BoardSnapshot after = board_.capture();
        finishResult(result, before, after, board_.activeCurrentMa());
        return result;
    }

    ensureBearsslStackThunk();
    result.heapAfterAlloc = board_.capture().freeHeap;
    result.publicKeyBytes = publicKeyBytes;
    result.secretKeyBytes = secretKeyBytes;
    result.signatureBytes = signatureBytes;
    result.messageBytes = SIGNATURE_MESSAGE_BYTES;

    fillExperimentMessage(messageDigest, SIGNATURE_MESSAGE_BYTES, sampleId);

    BoardSnapshot start = board_.capture();

    uint32_t phaseStart = micros();
    generateP256PrivateScalar(privateKeyBuffer);
    privateKey->curve = BR_EC_secp256r1;
    privateKey->x = privateKeyBuffer;
    privateKey->xlen = P256_PRIVATE_KEY_BYTES;
    beginBlockingCrypto();
#if !CORE_MOCK
    size_t publicKeyLen = thunk_benchmark_br_ec_compute_pub(&br_ec_p256_m15,
                                                            publicKey,
                                                            publicKeyBuffer,
                                                            privateKey);
#else
    size_t publicKeyLen = benchmark_br_ec_compute_pub(&br_ec_p256_m15,
                                                      publicKey,
                                                      publicKeyBuffer,
                                                      privateKey);
#endif
    endBlockingCrypto();
    result.keypairUs = micros() - phaseStart;
    result.keypairStatus = publicKeyLen == publicKeyBytes ? 0 : 1;
    result.secretKeyBytes = secretKeyBytes;
    result.publicKeyBytes = publicKeyLen;
    board_.yieldToSystem();

    size_t signatureLen = 0;
    phaseStart = micros();
    if (result.keypairStatus == 0) {
        beginBlockingCrypto();
#if !CORE_MOCK
        signatureLen = thunk_benchmark_br_ecdsa_i15_sign_raw(&br_ec_p256_m15,
                                                             &br_sha256_vtable,
                                                             messageDigest,
                                                             privateKey,
                                                             signature);
#else
        signatureLen = benchmark_br_ecdsa_i15_sign_raw(&br_ec_p256_m15,
                                                       &br_sha256_vtable,
                                                       messageDigest,
                                                       privateKey,
                                                       signature);
#endif
        endBlockingCrypto();
    }
    result.signUs = micros() - phaseStart;
    result.encapsUs = result.signUs;
    result.encapsStatus = signatureLen == signatureBytes ? 0 : 1;
    result.signatureBytes = signatureLen;
    board_.yieldToSystem();

    uint32_t verifyStatus = 0;
    phaseStart = micros();
    if (result.encapsStatus == 0) {
        beginBlockingCrypto();
#if !CORE_MOCK
        verifyStatus = thunk_benchmark_br_ecdsa_i15_vrfy_raw(&br_ec_p256_m15,
                                                             messageDigest,
                                                             SIGNATURE_MESSAGE_BYTES,
                                                             publicKey,
                                                             signature,
                                                             signatureLen);
#else
        verifyStatus = benchmark_br_ecdsa_i15_vrfy_raw(&br_ec_p256_m15,
                                                       messageDigest,
                                                       SIGNATURE_MESSAGE_BYTES,
                                                       publicKey,
                                                       signature,
                                                       signatureLen);
#endif
        endBlockingCrypto();
    }
    result.verifyUs = micros() - phaseStart;
    result.decapsUs = result.verifyUs;
    result.decapsStatus = verifyStatus == 1 ? 0 : 1;
    board_.yieldToSystem();

    BoardSnapshot end = board_.capture();

    result.secretsMatch = result.decapsStatus == 0;
    result.ok = result.keypairStatus == 0 &&
                result.encapsStatus == 0 &&
                result.decapsStatus == 0;
    result.totalUs = end.timeUs - start.timeUs;
    result.totalCycles = end.cpuCycles - start.cpuCycles;

    free(privateKey);
    free(publicKey);
    free(privateKeyBuffer);
    free(publicKeyBuffer);
    free(signature);
    free(messageDigest);

    BoardSnapshot after = board_.capture();
    finishResult(result, before, after, board_.activeCurrentMa());
    return result;
#endif
}

ExperimentResult ExperimentRunner::runPqcSignature(uint32_t sampleId, ExperimentKind kind) {
    ExperimentResult result;
    initResult(result, kind, sampleId);

#if !HAS_LIBOQS_ML_DSA_44
    BoardSnapshot snapshot = board_.capture();
    result.keypairStatus = -2;
    result.encapsStatus = -2;
    result.decapsStatus = -2;
    finishResult(result, snapshot, snapshot, board_.activeCurrentMa());
    return result;
#else
    if (oqsSig_ == nullptr) {
        oqsSig_ = OQS_SIG_new(OQS_SIG_alg_ml_dsa_44);
        if (oqsSig_ == nullptr) {
            BoardSnapshot snapshot = board_.capture();
            result.keypairStatus = -2;
            result.encapsStatus = -2;
            result.decapsStatus = -2;
            finishResult(result, snapshot, snapshot, board_.activeCurrentMa());
            return result;
        }
    }

    BoardSnapshot before = board_.capture();

    uint8_t* publicKey = static_cast<uint8_t*>(malloc(oqsSig_->length_public_key));
    uint8_t* secretKey = static_cast<uint8_t*>(malloc(oqsSig_->length_secret_key));
    uint8_t* signature = static_cast<uint8_t*>(malloc(oqsSig_->length_signature));
    uint8_t* message = static_cast<uint8_t*>(malloc(SIGNATURE_MESSAGE_BYTES));
    size_t signatureLen = 0;

    result.heapAfterAlloc = board_.capture().freeHeap;
    result.publicKeyBytes = oqsSig_->length_public_key;
    result.secretKeyBytes = oqsSig_->length_secret_key;
    result.signatureBytes = oqsSig_->length_signature;
    result.messageBytes = SIGNATURE_MESSAGE_BYTES;

    if (publicKey == nullptr || secretKey == nullptr ||
        signature == nullptr || message == nullptr) {
        free(publicKey);
        free(secretKey);
        free(signature);
        free(message);
        BoardSnapshot after = board_.capture();
        finishResult(result, before, after, board_.activeCurrentMa());
        return result;
    }

    fillExperimentMessage(message, SIGNATURE_MESSAGE_BYTES, sampleId);

    BoardSnapshot start = board_.capture();

    uint32_t phaseStart = micros();
    beginBlockingCrypto();
    OQS_STATUS keypairStatus = OQS_SIG_keypair(oqsSig_, publicKey, secretKey);
    endBlockingCrypto();
    result.keypairUs = micros() - phaseStart;
    result.keypairStatus = static_cast<int>(keypairStatus);
    board_.yieldToSystem();

    OQS_STATUS signStatus = OQS_ERROR;
    phaseStart = micros();
    if (keypairStatus == OQS_SUCCESS) {
        beginBlockingCrypto();
        signStatus = OQS_SIG_sign(oqsSig_,
                                  signature,
                                  &signatureLen,
                                  message,
                                  SIGNATURE_MESSAGE_BYTES,
                                  secretKey);
        endBlockingCrypto();
    }
    result.signUs = micros() - phaseStart;
    result.encapsUs = result.signUs;
    result.encapsStatus = static_cast<int>(signStatus);
    if (signatureLen > 0) {
        result.signatureBytes = signatureLen;
    }
    board_.yieldToSystem();

    OQS_STATUS verifyStatus = OQS_ERROR;
    phaseStart = micros();
    if (signStatus == OQS_SUCCESS) {
        beginBlockingCrypto();
        verifyStatus = OQS_SIG_verify(oqsSig_,
                                      message,
                                      SIGNATURE_MESSAGE_BYTES,
                                      signature,
                                      signatureLen,
                                      publicKey);
        endBlockingCrypto();
    }
    result.verifyUs = micros() - phaseStart;
    result.decapsUs = result.verifyUs;
    result.decapsStatus = static_cast<int>(verifyStatus);
    board_.yieldToSystem();

    BoardSnapshot end = board_.capture();

    result.secretsMatch = verifyStatus == OQS_SUCCESS;
    result.ok = keypairStatus == OQS_SUCCESS &&
                signStatus == OQS_SUCCESS &&
                verifyStatus == OQS_SUCCESS;
    result.totalUs = end.timeUs - start.timeUs;
    result.totalCycles = end.cpuCycles - start.cpuCycles;

    free(publicKey);
    free(secretKey);
    free(signature);
    free(message);

    BoardSnapshot after = board_.capture();
    finishResult(result, before, after, board_.activeCurrentMa());
    return result;
#endif
}

bool ExperimentRunner::publishResult(const ExperimentResult& result) {
    Serial.println(resultToJson(result));
    return true;
}

String ExperimentRunner::resultToJson(const ExperimentResult& result) const {
    String payload;
    payload.reserve(840);
    payload += "{\"board\":\"";
    payload += board_.boardName();
    payload += "\",\"sample\":";
    payload += result.sampleId;
    payload += ",\"kind\":\"";
    payload += kindName(result.kind);
    payload += "\",\"algorithm\":\"";
    payload += result.algorithm;
    payload += "\",\"ok\":";
    payload += (result.ok ? "true" : "false");
    payload += ",\"secret_match\":";
    payload += (result.secretsMatch ? "true" : "false");
    payload += ",\"keypair_status\":";
    payload += result.keypairStatus;
    payload += ",\"encaps_status\":";
    payload += result.encapsStatus;
    payload += ",\"decaps_status\":";
    payload += result.decapsStatus;
    payload += ",\"total_us\":";
    payload += result.totalUs;
    payload += ",\"cycles\":";
    payload += Measurements::cyclesValid(result.totalUs, board_.cpuHz()) ? String(result.totalCycles) : String("null");
    payload += ",\"keypair_us\":";
    payload += result.keypairUs;
    payload += ",\"encaps_us\":";
    payload += result.encapsUs;
    payload += ",\"decaps_us\":";
    payload += result.decapsUs;
    payload += ",\"party_a_keypair_us\":";
    payload += result.partyAKeypairUs;
    payload += ",\"party_b_keypair_us\":";
    payload += result.partyBKeypairUs;
    payload += ",\"party_a_shared_us\":";
    payload += result.partyASharedUs;
    payload += ",\"party_b_shared_us\":";
    payload += result.partyBSharedUs;
    payload += ",\"kdf_us\":";
    payload += result.kdfUs;
    payload += ",\"sign_us\":";
    payload += result.signUs;
    payload += ",\"verify_us\":";
    payload += result.verifyUs;
    payload += ",\"energy_uj_est\":";
    payload += board_.activeCurrentMa() == 0 ? String("null") : String(result.energyUjEst);
    payload += ",\"heap_before\":";
    payload += result.heapBefore;
    payload += ",\"heap_after_alloc\":";
    payload += result.heapAfterAlloc;
    payload += ",\"heap_after\":";
    payload += result.heapAfter;
    payload += ",\"max_block_before\":";
    payload += "null";
    payload += ",\"max_block_after\":";
    payload += "null";
    payload += ",\"frag_before\":";
    payload += "null";
    payload += ",\"frag_after\":";
    payload += "null";
    payload += ",\"pk_b\":";
    payload += result.publicKeyBytes;
    payload += ",\"sk_b\":";
    payload += result.secretKeyBytes;
    payload += ",\"ct_b\":";
    payload += result.ciphertextBytes;
    payload += ",\"ss_b\":";
    payload += result.sharedSecretBytes;
    payload += ",\"sig_b\":";
    payload += result.signatureBytes;
    payload += ",\"message_b\":";
    payload += result.messageBytes;
    payload += Measurements::cycleJson(result.totalCycles, result.totalUs, board_.cpuHz());
    payload += Measurements::memoryJson(result.memory);
    payload += "}";
    return payload;
}

const char* ExperimentRunner::kindName(ExperimentKind kind) const {
    switch (kind) {
        case EXP_PQC_ONLY:
            return "pqc_only";
        case EXP_BEARSSL_X25519_ONLY:
            return "bearssl_x25519_only";
        case EXP_EC_SIGNATURE_ONLY:
            return "ec_signature_only";
        case EXP_PQC_SIGNATURE_ONLY:
            return "pqc_signature_only";
        default:
            return "unknown";
    }
}

const char* ExperimentRunner::algorithmName(ExperimentKind kind) const {
    switch (kind) {
        case EXP_PQC_ONLY:
            return "ML-KEM-512";
        case EXP_BEARSSL_X25519_ONLY:
            return "BearSSL-X25519-BLAKE2b";
        case EXP_EC_SIGNATURE_ONLY:
            return "BearSSL-ECDSA-P256-SHA256";
        case EXP_PQC_SIGNATURE_ONLY:
            return "ML-DSA-44";
        default:
            return "none";
    }
}

void ExperimentRunner::initResult(ExperimentResult& result,
                                  ExperimentKind kind,
                                  uint32_t sampleId) const {
    memset(&result, 0, sizeof(result));
    Measurements::beginMemory();
    result.kind = kind;
    result.algorithm = algorithmName(kind);
    result.sampleId = sampleId;
    result.keypairStatus = -1;
    result.encapsStatus = -1;
    result.decapsStatus = -1;
}

void ExperimentRunner::finishResult(ExperimentResult& result,
                                    const BoardSnapshot& before,
                                    const BoardSnapshot& after,
                                    uint32_t currentMa) const {
    result.heapBefore = before.freeHeap;
    result.memory = Measurements::endMemory();
    result.heapAfter = after.freeHeap;
    result.maxFreeBlockBefore = before.maxFreeBlock;
    result.maxFreeBlockAfter = after.maxFreeBlock;
    result.heapFragBefore = before.heapFragmentation;
    result.heapFragAfter = after.heapFragmentation;
    result.energyUjEst = board_.estimateEnergyUj(result.totalUs, currentMa);
}
