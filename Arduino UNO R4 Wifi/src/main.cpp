#include <Arduino.h>
#include <experiment_measurements.h>
#include "experiment_mode.h"
#include "unor4_board_metrics.h"

#ifndef UNOR4_STARTUP_DEBUG
#define UNOR4_STARTUP_DEBUG 0
#endif
#if UNOR4_STARTUP_DEBUG != 0 && UNOR4_STARTUP_DEBUG != 1
#error "UNOR4_STARTUP_DEBUG must be 0 or 1."
#endif

static void startupTrace(const char* stage) {
#if UNOR4_STARTUP_DEBUG
    Serial.print("# startup_debug ");
    Serial.println(stage);
    delay(20);
#else
    (void)stage;
#endif
}

static UnoR4BoardMetrics board;
#if EXPERIMENT_MODE == 1
#include "experiment_runner.h"
static ExperimentRunner experiments(board);
static uint32_t sample = 0;
static uint32_t lastSampleMs = 0;
static void oqsRandom(uint8_t* output, size_t length) {
    if (!UnoR4BoardMetrics::randomBytes(output, length)) {
        Serial.println("RA4M1 hardware RNG failed; experiment aborted.");
        abort();
    }
}
#else
#include "mqtt_tls_pubsub.h"
static MqttTlsPubSubExperiment experiments;
#endif

void setup() {
    pinMode(LED_BUILTIN, OUTPUT);
    Serial.begin(115200);

#if UNOR4_STARTUP_DEBUG
    // UART::operator bool() is always true on this board's bridge serial path.
    // Repeat before initialization so opening the monitor cannot miss every marker.
    for (unsigned int i = 0; i < 16; ++i) {
        digitalWrite(LED_BUILTIN, HIGH);
        delay(100);
        digitalWrite(LED_BUILTIN, LOW);
        Serial.println("# startup_debug setup_reached; diagnostic run, not final timing data");
        delay(400);
    }
#endif

    // Keep standalone operation possible when no serial monitor is attached.
    const unsigned long startMs = millis();
    while (!Serial && millis() - startMs < 3000UL) {
        delay(10);
    }

    Serial.println("Arduino UNO R4 WiFi experiment runner starting...");
    startupTrace("serial_flush_start");
    Serial.flush();
    startupTrace("serial_flush_done");
    startupTrace("board_begin_start");
    board.begin();
    startupTrace("board_begin_done");
    startupTrace("build_config_start");
    Measurements::printBuildConfig();
    startupTrace("build_config_done");
    Serial.print("CPU MHz: ");
    Serial.println(F_CPU / 1000000UL);
    Serial.print("Free heap: ");
    Serial.println(board.freeHeap());
    Serial.print("Reserved stack bytes: ");
    Serial.println(UNOR4_STACK_BYTES);
#if EXPERIMENT_MODE == 1
    startupTrace("crypto_init_start");
    OQS_randombytes_custom_algorithm(oqsRandom);
    experiments.begin();
    startupTrace("crypto_init_done");
    lastSampleMs = millis() - EXPERIMENT_INTERVAL_MS;
    Serial.println("Crypto tests: status -3 means not run due to the RAM budget.");
#if UNOR4_KEM_RAM_GUARD
    Serial.println("KEM RAM guard: ON (HQC, NTRU and FrodoKEM skipped).");
#else
    Serial.println("WARNING: KEM RAM guard OFF. Stack overflow, corruption or reset may occur.");
#endif
#else
    startupTrace("mqtt_begin_start");
    experiments.begin();
    startupTrace("mqtt_begin_done");
#endif
}

void loop() {
#if EXPERIMENT_MODE == 1
    if (millis() - lastSampleMs >= EXPERIMENT_INTERVAL_MS) {
        lastSampleMs = millis();
        Serial.print("Running crypto experiment sample ");
        Serial.println(sample);
        startupTrace("sample_serial_flush_start");
        Serial.flush();
        startupTrace("sample_serial_flush_done");
        digitalWrite(LED_BUILTIN, HIGH);
        startupTrace("crypto_batch_start");
        experiments.runBatch(sample++);
        startupTrace("crypto_batch_done");
        digitalWrite(LED_BUILTIN, LOW);
    }
#else
    experiments.loop();
#endif
    delay(1);
}
