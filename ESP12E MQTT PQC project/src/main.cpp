#include <Arduino.h>
#include <experiment_measurements.h>

#include "esp8266_board_metrics.h"
#include "experiment_mode.h"
#include "experiment_runner.h"
#include "mqtt_tls_pubsub.h"
#include "pqc_config.h"

#ifndef EXPERIMENT_INTERVAL_MS
#define EXPERIMENT_INTERVAL_MS 3000
#endif

#if EXPERIMENT_MODE == EXPERIMENT_MODE_CRYPTO
static Esp8266BoardMetrics boardMetrics;
static ExperimentRunner experiments(boardMetrics);
static unsigned long lastExperimentTime = 0;
static uint32_t sampleCounter = 0;
#elif EXPERIMENT_MODE == EXPERIMENT_MODE_MQTT_TLS_PUBSUB
static MqttTlsPubSubExperiment mqttTlsExperiment;
#else
#error "Unsupported EXPERIMENT_MODE. Use 1 for crypto or 2 for MQTT TLS pub/sub."
#endif

#if HAS_LIBOQS
static inline void feedHardwareWatchdogForBenchmark() {
    // ESP8266 hardware WDT feed sequence used by the Arduino GDB stub.
    volatile uint64_t* wdtValue = reinterpret_cast<volatile uint64_t*>(0x3ff21048);
    volatile uint64_t* wdtOverflow = reinterpret_cast<volatile uint64_t*>(0x3ff210cc);
    volatile uint32_t* wdtControl = reinterpret_cast<volatile uint32_t*>(0x3ff210c8);

    *wdtOverflow = *wdtValue + 1600000ULL;
    *wdtControl |= (1UL << 31);
}

void oqsArduinoRandom(uint8_t* randomArray, size_t bytesToRead) {
    // Smoke-test RNG only. Replace for security-sensitive experiments.
    for (size_t i = 0; i < bytesToRead; i++) {
        randomArray[i] = static_cast<uint8_t>(random(0, 256));
    }
}

extern "C" void oqs_esp8266_yield(void) {
    feedHardwareWatchdogForBenchmark();
    ESP.wdtFeed();
    optimistic_yield(1000);
    feedHardwareWatchdogForBenchmark();
    ESP.wdtFeed();
}
#endif

void setup() {
    Serial.begin(115200);
    delay(2000);

    Serial.println();
    Measurements::printBuildConfig();

#if EXPERIMENT_MODE == EXPERIMENT_MODE_MQTT_TLS_PUBSUB
    Serial.println("ESP8266 MQTT transport loopback experiment starting...");
    mqttTlsExperiment.begin();
#elif EXPERIMENT_MODE == EXPERIMENT_MODE_CRYPTO
    Serial.println("ESP8266 crypto experiment runner starting...");
#if EXPERIMENT_EC_ONLY
    Serial.println("Running BearSSL X25519 key-establishment tests only (EXPERIMENT_EC_ONLY=1).");
#elif ENABLE_SIGNATURE_TESTS && ENABLE_ML_DSA_SIGNATURE_TEST
    Serial.println("Running ML-KEM-512, BearSSL X25519, BearSSL ECDSA P-256, and ML-DSA-44 tests.");
#elif ENABLE_SIGNATURE_TESTS
    Serial.println("Running ML-KEM-512, BearSSL X25519, and BearSSL ECDSA P-256 tests.");
    Serial.println("ML-DSA-44 signature test is disabled by default on ESP8266.");
#else
    Serial.println("Running enabled liboqs KEMs and BearSSL X25519 key-establishment tests.");
    Serial.println("Digital signature tests are disabled by default on ESP8266.");
#endif

    randomSeed(ESP.getCycleCount() ^ micros());

#if HAS_LIBOQS
    OQS_randombytes_custom_algorithm(oqsArduinoRandom);
#else
    Serial.println("liboqs not found: PQC experiments will report failure.");
#endif

#if !HAS_MONOCYPHER
    Serial.println("Monocypher not found: BearSSL X25519 KDF experiment will report failure.");
#endif

    if (!experiments.begin()) {
#if EXPERIMENT_EC_ONLY
        Serial.println("EC-only experiment requires Monocypher for its BLAKE2b KDF.");
#else
        Serial.println("Experiment runner could not find any enabled liboqs KEMs.");
#endif
    }
#endif
}

void loop() {
#if EXPERIMENT_MODE == EXPERIMENT_MODE_MQTT_TLS_PUBSUB
    mqttTlsExperiment.loop();
#elif EXPERIMENT_MODE == EXPERIMENT_MODE_CRYPTO
    unsigned long now = millis();
    if (now - lastExperimentTime < EXPERIMENT_INTERVAL_MS) {
        delay(1);
        return;
    }

    lastExperimentTime = now;

    Serial.print("Running crypto experiment sample ");
    Serial.println(sampleCounter);

    experiments.runBatch(sampleCounter);
    sampleCounter++;
    ESP.wdtFeed();
    delay(250);
    ESP.wdtFeed();
#endif
}
