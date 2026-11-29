#include <Arduino.h>
#include <experiment_measurements.h>

#include "esp32_board_metrics.h"
#include "experiment_mode.h"
#include "experiment_runner.h"
#include "mqtt_tls_pubsub.h"
#include "pqc_config.h"

#ifndef EXPERIMENT_INTERVAL_MS
#define EXPERIMENT_INTERVAL_MS 3000
#endif

#if EXPERIMENT_MODE == EXPERIMENT_MODE_CRYPTO
static Esp32BoardMetrics boardMetrics;
static ExperimentRunner experiments(boardMetrics);
static unsigned long lastExperimentTime = 0;
static uint32_t sampleCounter = 0;
#elif EXPERIMENT_MODE == EXPERIMENT_MODE_MQTT_TLS_PUBSUB
static MqttTlsPubSubExperiment mqttTlsExperiment;
#else
#error "Unsupported EXPERIMENT_MODE. Use 1 for crypto or 2 for MQTT TLS/pub-sub."
#endif

#if HAS_LIBOQS
void oqsArduinoRandom(uint8_t* randomArray, size_t bytesToRead) {
    for (size_t i = 0; i < bytesToRead; i++) {
        randomArray[i] = static_cast<uint8_t>(esp_random() & 0xFF);
    }
}

extern "C" void oqs_esp8266_yield(void) {
#if !defined(ARDUINO_ARCH_ESP32)
    delay(0);
#endif
}
#endif

void setup() {
    Serial.begin(115200);
    delay(2000);
    Measurements::printBuildConfig();

#if EXPERIMENT_MODE == EXPERIMENT_MODE_MQTT_TLS_PUBSUB
    Serial.println();
    Serial.println("ESP32 MQTT transport loopback experiment starting...");
    Serial.print("Chip model: ");
    Serial.println(ESP.getChipModel());
    Serial.print("CPU MHz: ");
    Serial.println(ESP.getCpuFreqMHz());
    Serial.print("Free heap: ");
    Serial.println(ESP.getFreeHeap());
    Serial.print("PSRAM found: ");
    Serial.println(psramFound() ? "yes" : "no");
    mqttTlsExperiment.begin();
#elif EXPERIMENT_MODE == EXPERIMENT_MODE_CRYPTO
#if HAS_LIBOQS
    OQS_randombytes_custom_algorithm(oqsArduinoRandom);
#else
    Serial.println("liboqs not found: PQC experiments will report failure.");
#endif

#if !HAS_MONOCYPHER
    Serial.println("Monocypher not found: BearSSL X25519 KDF experiment will report failure.");
#endif

    if (!experiments.begin()) {
        Serial.println("Experiment runner could not find any enabled liboqs KEMs.");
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
    delay(250);
#endif
}
