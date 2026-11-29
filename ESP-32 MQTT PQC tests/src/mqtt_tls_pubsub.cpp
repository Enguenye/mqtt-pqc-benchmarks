#include "mqtt_tls_pubsub.h"

#include <esp_heap_caps.h>

#include "local_network_config.h"

#ifndef WIFI_CONNECT_TIMEOUT_MS
#define WIFI_CONNECT_TIMEOUT_MS 30000
#endif

#ifndef MQTT_TLS_PORT
#define MQTT_TLS_PORT 8883
#endif

#ifndef MQTT_PLAIN_PORT
#define MQTT_PLAIN_PORT 1883
#endif

#ifndef MQTT_TOPIC
#define MQTT_TOPIC "bench/esp32/loopback"
#endif

#ifndef MQTT_PUBLISH_INTERVAL_MS
#define MQTT_PUBLISH_INTERVAL_MS 5000
#endif

#ifndef MQTT_SAMPLE_INTERVAL_MS
#define MQTT_SAMPLE_INTERVAL_MS MQTT_PUBLISH_INTERVAL_MS
#endif

#ifndef MQTT_LOOPBACK_TIMEOUT_MS
#define MQTT_LOOPBACK_TIMEOUT_MS 5000
#endif

#ifndef MQTT_TLS_INSECURE
#define MQTT_TLS_INSECURE 1
#endif

#define MQTT_TRANSPORT_ALTERNATE 0
#define MQTT_TRANSPORT_TLS_X25519_MLKEM768 1
#define MQTT_TRANSPORT_TLS_X25519 2
#define MQTT_TRANSPORT_PLAIN 3

#ifndef MQTT_EXPERIMENT_TRANSPORT
#define MQTT_EXPERIMENT_TRANSPORT MQTT_TRANSPORT_ALTERNATE
#endif

#ifndef BOARD_VOLTAGE_MV
#define BOARD_VOLTAGE_MV 3300
#endif

#ifndef BOARD_ACTIVE_CURRENT_MA
#define BOARD_ACTIVE_CURRENT_MA 120
#endif

MqttTlsPubSubExperiment* MqttTlsPubSubExperiment::activeInstance_ = nullptr;

static uint32_t elapsedUs(uint32_t startUs) {
    return micros() - startUs;
}

static uint32_t freeHeap() {
    return ESP.getFreeHeap();
}

static uint32_t maxFreeBlock() {
    return heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
}

static uint8_t heapFragmentation() {
    const uint32_t freeBytes = freeHeap();
    const uint32_t largestBlock = maxFreeBlock();
    if (freeBytes == 0 || largestBlock >= freeBytes) {
        return 0;
    }
    return static_cast<uint8_t>(100 - ((largestBlock * 100U) / freeBytes));
}

static uint32_t estimateEnergyUj(uint32_t elapsedMicroseconds) {
    return static_cast<uint32_t>(
        (static_cast<uint64_t>(elapsedMicroseconds) * BOARD_VOLTAGE_MV * BOARD_ACTIVE_CURRENT_MA) / 1000000ULL);
}

static unsigned long extractNumberAfter(const char* payload, const char* marker) {
    const char* start = strstr(payload, marker);
    if (start == nullptr) {
        return 0;
    }
    return strtoul(start + strlen(marker), nullptr, 10);
}

static void printJsonString(const char* value) {
    Serial.print("\"");
    Serial.print(value == nullptr ? "unknown" : value);
    Serial.print("\"");
}

static void copyResultString(char* destination, size_t destinationSize, const char* source) {
    if (destination == nullptr || destinationSize == 0) {
        return;
    }
    const char* safeSource = source == nullptr ? "unknown" : source;
    strncpy(destination, safeSource, destinationSize - 1);
    destination[destinationSize - 1] = '\0';
}

TimedWiFiClient::TimedWiFiClient()
    : lastTcpConnectUs_(0) {
}

int TimedWiFiClient::connect(IPAddress ip, uint16_t port) {
    const uint32_t startUs = micros();
    const int ret = WiFiClient::connect(ip, port);
    lastTcpConnectUs_ = elapsedUs(startUs);
    return ret;
}

int TimedWiFiClient::connect(const char* host, uint16_t port) {
    const uint32_t startUs = micros();
    const int ret = WiFiClient::connect(host, port);
    lastTcpConnectUs_ = elapsedUs(startUs);
    return ret;
}

uint32_t TimedWiFiClient::lastTcpConnectUs() const {
    return lastTcpConnectUs_;
}

MqttTlsPubSubExperiment::MqttTlsPubSubExperiment()
    : plainClient_(),
      tlsClient_(),
      mqtt_(tlsClient_),
      lastSampleMs_(0),
      sequence_(0),
      pendingSequence_(0),
      transportMode_(MQTT_TRANSPORT_TLS_X25519_MLKEM768),
      waitingForLoopback_(false),
      received_(false),
      loopbackLatencyMs_(0),
      receivedPayloadBytes_(0) {
}

void MqttTlsPubSubExperiment::begin() {
    activeInstance_ = this;

    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    connectWifi();

    Serial.println("MQTT experiment sequence: hybrid TLS, X25519 TLS, plain MQTT.");
    Serial.print("MQTT broker: ");
    Serial.print(MQTT_BROKER_HOST);
    Serial.print(":");
    Serial.print(MQTT_TLS_PORT);
    Serial.print(" TLS / ");
    Serial.print(MQTT_PLAIN_PORT);
    Serial.println(" plain");
    Serial.print("MQTT loopback topic: ");
    Serial.println(MQTT_TOPIC);

    lastSampleMs_ = millis() - MQTT_SAMPLE_INTERVAL_MS;
}

void MqttTlsPubSubExperiment::loop() {
    if (WiFi.status() != WL_CONNECTED) {
        connectWifi();
    }

    const unsigned long now = millis();
    if (WiFi.status() == WL_CONNECTED && now - lastSampleMs_ >= MQTT_SAMPLE_INTERVAL_MS) {
        lastSampleMs_ = now;
        runSample();
    }

    delay(1);
}

void MqttTlsPubSubExperiment::connectWifi() {
    if (WiFi.status() == WL_CONNECTED) {
        return;
    }

    Serial.print("Connecting to Wi-Fi: ");
    Serial.println(WIFI_SSID);

    WiFi.disconnect(true);
    delay(100);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    const unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < WIFI_CONNECT_TIMEOUT_MS) {
        Serial.print(".");
        delay(500);
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("Wi-Fi connected!");
        Serial.print("ESP32 IP address: ");
        Serial.println(WiFi.localIP());
        Serial.print("Signal strength RSSI: ");
        Serial.print(WiFi.RSSI());
        Serial.println(" dBm");
    } else {
        Serial.print("Failed to connect to Wi-Fi. Status code: ");
        Serial.println(WiFi.status());
    }
}

void MqttTlsPubSubExperiment::configureTransport() {
    mqtt_.disconnect();
    tlsClient_.stop();
    plainClient_.stop();

    if (useTls()) {
#if MQTT_TLS_INSECURE
        tlsClient_.setInsecure(true);
#else
        tlsClient_.setInsecure(false);
#endif

        if (transportMode_ == MQTT_TRANSPORT_TLS_X25519) {
            tlsClient_.setKeyExchangeMode(WOLFSSL_KEX_X25519);
        } else {
            tlsClient_.setKeyExchangeMode(WOLFSSL_KEX_X25519_MLKEM768);
        }
        mqtt_.setClient(tlsClient_);
    } else {
        mqtt_.setClient(plainClient_);
    }

    mqtt_.setServer(MQTT_BROKER_HOST, brokerPort());
    mqtt_.setCallback(handleMessageStatic);
    mqtt_.setBufferSize(256);
    mqtt_.setKeepAlive(30);
    mqtt_.setSocketTimeout(20);
}

void MqttTlsPubSubExperiment::runSample() {
    transportMode_ = transportModeForSample(sequence_);
    configureTransport();
    Measurements::beginMemory();

    Result result = {};
    result.sample = sequence_;
    result.rssi = WiFi.RSSI();
    result.heapBefore = freeHeap();
    result.maxBlockBefore = maxFreeBlock();
    result.fragBefore = heapFragmentation();
    fillKeySizes(result);

    const uint64_t mac = ESP.getEfuseMac();
    char clientId[56];
    snprintf(clientId,
             sizeof(clientId),
             useTls() ? "esp32-tls-%04x%08x-%lu" : "esp32-plain-%04x%08x-%lu",
             static_cast<unsigned int>((mac >> 32) & 0xFFFF),
             static_cast<unsigned int>(mac & 0xFFFFFFFF),
             static_cast<unsigned long>(sequence_));

    Measurements::padClientId(clientId);
    const uint32_t totalStartUs = micros();
    result.clientIdBytes = strlen(clientId);

    const uint32_t mqttConnectStartUs = micros();
    result.connected = mqtt_.connect(clientId);
    result.mqttConnectTotalUs = elapsedUs(mqttConnectStartUs);
    result.mqttState = mqtt_.state();
    result.wolfsslError = useTls() ? tlsClient_.lastError() : 0;
    result.tcpConnectUs = lastTcpConnectUs();
    result.tlsHandshakeUs = useTls() ? tlsClient_.lastTlsTotalUs() : 0;
    result.tlsSetupUs = useTls() ? tlsClient_.lastTlsSetupUs() : 0;
    result.tlsExchangeUs = useTls() ? tlsClient_.lastTlsHandshakeUs() : 0;
    result.transportConnectUs = useTls() ? tlsClient_.lastTransportConnectUs() : result.tcpConnectUs;
    copyResultString(result.tlsVersion, sizeof(result.tlsVersion), tlsVersionName());
    copyResultString(result.tlsCipher, sizeof(result.tlsCipher), tlsCipherName());
    copyResultString(result.negotiatedKeyExchange,
                     sizeof(result.negotiatedKeyExchange),
                     negotiatedKeyExchangeName());
    result.mqttConnectProtocolUs =
        result.connected ? Measurements::protocolTime(result.mqttConnectTotalUs, result.transportConnectUs) : 0;
    result.heapAfterConnect = freeHeap();

    if (result.connected) {
        const uint32_t subscribeStartUs = micros();
        result.subscribed = mqtt_.subscribe(MQTT_TOPIC);
        result.subscribeUs = elapsedUs(subscribeStartUs);
    }
    result.heapAfterSubscribe = freeHeap();

    char payload[Measurements::PayloadBytes + 1];
    const unsigned long sentMs = millis();
    pendingSequence_ = sequence_;
    waitingForLoopback_ = true;
    received_ = false;
    loopbackLatencyMs_ = 0;
    receivedPayloadBytes_ = 0;
    Measurements::makePayload(payload, sequence_, sentMs);
    const int payloadLength = Measurements::PayloadBytes;

    if (result.connected && result.subscribed && payloadLength > 0) {
        const uint32_t publishStartUs = micros();
        result.published =
            mqtt_.publish(MQTT_TOPIC, reinterpret_cast<const uint8_t*>(payload), static_cast<unsigned int>(payloadLength));
        result.publishUs = elapsedUs(publishStartUs);
        result.mqttPayloadBytes = static_cast<uint16_t>(payloadLength);
    }
    result.heapAfterPublish = freeHeap();

    const uint32_t waitStartUs = micros();
    const unsigned long waitStartMs = millis();
    while (result.connected && result.subscribed && result.published && !received_ &&
           millis() - waitStartMs < MQTT_LOOPBACK_TIMEOUT_MS) {
        mqtt_.loop();
        delay(1);
    }
    result.receiveWaitUs = elapsedUs(waitStartUs);
    result.received = received_;
    result.loopbackLatencyMs = loopbackLatencyMs_;
    result.rxPayloadBytes = receivedPayloadBytes_;

    waitingForLoopback_ = false;

    const uint32_t disconnectStartUs = micros();
    mqtt_.disconnect();
    tlsClient_.stop();
    plainClient_.stop();
    result.disconnectUs = elapsedUs(disconnectStartUs);

    result.totalUs = elapsedUs(totalStartUs);
    result.energyUjEst = estimateEnergyUj(result.totalUs);
    result.heapAfter = freeHeap();
    result.maxBlockAfter = maxFreeBlock();
    result.fragAfter = heapFragmentation();
    result.ok = result.connected && result.subscribed && result.published && result.received;

    result.memory = Measurements::endMemory();
    Measurements::includeHeapSnapshots(result.memory, {
        result.heapBefore, result.heapAfterConnect, result.heapAfterSubscribe,
        result.heapAfterPublish, result.heapAfter
    });
    printResult(result);
    sequence_++;
}

uint8_t MqttTlsPubSubExperiment::transportModeForSample(uint32_t sample) const {
    if (MQTT_EXPERIMENT_TRANSPORT != MQTT_TRANSPORT_ALTERNATE) {
        return MQTT_EXPERIMENT_TRANSPORT;
    }

    switch (sample % 3) {
        case 0:
            return MQTT_TRANSPORT_TLS_X25519_MLKEM768;
        case 1:
            return MQTT_TRANSPORT_TLS_X25519;
        default:
            return MQTT_TRANSPORT_PLAIN;
    }
}

bool MqttTlsPubSubExperiment::useTls() const {
    return transportMode_ != MQTT_TRANSPORT_PLAIN;
}

uint16_t MqttTlsPubSubExperiment::brokerPort() const {
    return useTls() ? MQTT_TLS_PORT : MQTT_PLAIN_PORT;
}

const char* MqttTlsPubSubExperiment::boardName() const {
    return ESP.getChipModel();
}

const char* MqttTlsPubSubExperiment::transportName() const {
    if (transportMode_ == MQTT_TRANSPORT_TLS_X25519_MLKEM768) {
        return "tls_x25519_mlkem768";
    }
    if (transportMode_ == MQTT_TRANSPORT_TLS_X25519) {
        return "tls_x25519";
    }
    if (transportMode_ == MQTT_TRANSPORT_PLAIN) {
        return "plain_mqtt";
    }
    return "unknown";
}

const char* MqttTlsPubSubExperiment::requestedKeyExchangeName() const {
    if (transportMode_ == MQTT_TRANSPORT_TLS_X25519_MLKEM768) {
        return "X25519MLKEM768";
    }
    if (transportMode_ == MQTT_TRANSPORT_TLS_X25519) {
        return "X25519";
    }
    return "none";
}

const char* MqttTlsPubSubExperiment::tlsVersionName() const {
    return useTls() ? tlsClient_.tlsVersion() : "none";
}

const char* MqttTlsPubSubExperiment::tlsCipherName() const {
    return useTls() ? tlsClient_.cipherName() : "none";
}

const char* MqttTlsPubSubExperiment::negotiatedKeyExchangeName() const {
    return useTls() ? tlsClient_.keyExchangeGroup() : "none";
}

uint32_t MqttTlsPubSubExperiment::lastTcpConnectUs() const {
    return useTls() ? tlsClient_.lastTcpConnectUs() : plainClient_.lastTcpConnectUs();
}

void MqttTlsPubSubExperiment::fillKeySizes(Result& result) const {
    if (transportMode_ == MQTT_TRANSPORT_TLS_X25519_MLKEM768) {
        result.clientKeyShareBytes = 1216;
        result.serverKeyShareBytes = 1120;
        result.eccPublicBytes = 32;
        result.pqcPublicBytes = 1184;
        result.pqcCiphertextBytes = 1088;
        result.sharedSecretBytes = 32;
        return;
    }

    if (transportMode_ == MQTT_TRANSPORT_TLS_X25519) {
        result.clientKeyShareBytes = 32;
        result.serverKeyShareBytes = 32;
        result.eccPublicBytes = 32;
        result.sharedSecretBytes = 32;
    }
}

void MqttTlsPubSubExperiment::printResult(const Result& result) const {
    Serial.print("{\"board\":");
    printJsonString(boardName());
    Serial.print(",\"sample\":");
    Serial.print(result.sample);
    Serial.print(",\"kind\":\"mqtt_loopback\"");
    Serial.print(",\"transport\":");
    printJsonString(transportName());
    Serial.print(",\"requested_key_exchange\":");
    printJsonString(requestedKeyExchangeName());
    Serial.print(",\"tls_version\":");
    printJsonString(result.tlsVersion);
    Serial.print(",\"tls_cipher\":");
    printJsonString(result.tlsCipher);
    Serial.print(",\"negotiated_key_exchange\":");
    printJsonString(result.negotiatedKeyExchange);
    Serial.print(",\"ok\":");
    Serial.print(result.ok ? "true" : "false");
    Serial.print(",\"connected\":");
    Serial.print(result.connected ? "true" : "false");
    Serial.print(",\"subscribed\":");
    Serial.print(result.subscribed ? "true" : "false");
    Serial.print(",\"published\":");
    Serial.print(result.published ? "true" : "false");
    Serial.print(",\"received\":");
    Serial.print(result.received ? "true" : "false");
    Serial.print(",\"mqtt_state\":");
    Serial.print(result.mqttState);
    Serial.print(",\"wolfssl_error\":");
    Serial.print(result.wolfsslError);
    Serial.print(",\"total_us\":");
    Serial.print(result.totalUs);
    Serial.print(",\"tcp_connect_us\":");
    Serial.print(result.tcpConnectUs);
    Serial.print(",\"tls_handshake_us\":");
    Serial.print(result.tlsHandshakeUs);
    Serial.print(",\"mqtt_connect_total_us\":");
    Serial.print(result.mqttConnectTotalUs);
    Serial.print(",\"mqtt_connect_protocol_us\":");
    Serial.print(result.mqttConnectProtocolUs);
    Serial.print(",\"subscribe_us\":");
    Serial.print(result.subscribeUs);
    Serial.print(",\"publish_us\":");
    Serial.print(result.publishUs);
    Serial.print(",\"receive_wait_us\":");
    Serial.print(result.receiveWaitUs);
    Serial.print(",\"disconnect_us\":");
    Serial.print(result.disconnectUs);
    Serial.print(",\"loopback_latency_ms\":");
    Serial.print(result.loopbackLatencyMs);
    Serial.print(",\"energy_uj_est\":");
    Serial.print(result.energyUjEst);
    Serial.print(",\"heap_before\":");
    Serial.print(result.heapBefore);
    Serial.print(",\"heap_after_connect\":");
    Serial.print(result.heapAfterConnect);
    Serial.print(",\"heap_after_subscribe\":");
    Serial.print(result.heapAfterSubscribe);
    Serial.print(",\"heap_after_publish\":");
    Serial.print(result.heapAfterPublish);
    Serial.print(",\"heap_after\":");
    Serial.print(result.heapAfter);
    Serial.print(",\"max_block_before\":");
    Serial.print(result.maxBlockBefore);
    Serial.print(",\"max_block_after\":");
    Serial.print(result.maxBlockAfter);
    Serial.print(",\"frag_before\":");
    Serial.print(result.fragBefore);
    Serial.print(",\"frag_after\":");
    Serial.print(result.fragAfter);
    Serial.print(",\"client_keyshare_b\":");
    Serial.print(result.clientKeyShareBytes);
    Serial.print(",\"server_keyshare_b\":");
    Serial.print(result.serverKeyShareBytes);
    Serial.print(",\"ecc_pk_b\":");
    Serial.print(result.eccPublicBytes);
    Serial.print(",\"pqc_pk_b\":");
    Serial.print(result.pqcPublicBytes);
    Serial.print(",\"pqc_ct_b\":");
    Serial.print(result.pqcCiphertextBytes);
    Serial.print(",\"ss_b\":");
    Serial.print(result.sharedSecretBytes);
    Serial.print(",\"mqtt_payload_b\":");
    Serial.print(result.mqttPayloadBytes);
    Serial.print(",\"rx_payload_b\":");
    Serial.print(result.rxPayloadBytes);
    Serial.print(",\"rssi\":");
    Serial.print(result.rssi);
    Serial.print(",\"tls_setup_us\":");
    Serial.print(result.tlsSetupUs);
    Serial.print(",\"tls_exchange_us\":");
    Serial.print(result.tlsExchangeUs);
    Serial.print(",\"transport_connect_us\":");
    Serial.print(result.transportConnectUs);
    Serial.print(",\"mqtt_connect_protocol_valid\":");
    Serial.print(result.connected ? "true" : "false");
    Serial.print(",\"mqtt_topic_b\":");
    Serial.print(strlen(MQTT_TOPIC));
    Serial.print(",\"mqtt_client_id_b\":");
    Serial.print(result.clientIdBytes);
    Serial.print(Measurements::memoryJson(result.memory));
    Serial.println("}");
}

void MqttTlsPubSubExperiment::handleMessage(char* topic, uint8_t* payload, unsigned int length) {
    if (!waitingForLoopback_ || strcmp(topic, MQTT_TOPIC) != 0 || length != Measurements::PayloadBytes) {
        return;
    }

    char message[Measurements::PayloadBytes + 1];
    const unsigned int copyLength = min(length, static_cast<unsigned int>(sizeof(message) - 1));
    memcpy(message, payload, copyLength);
    message[copyLength] = '\0';

    const unsigned long seq = extractNumberAfter(message, "seq=");
    if (seq != pendingSequence_) {
        return;
    }

    const unsigned long sentMs = extractNumberAfter(message, "sent_ms=");
    char expected[Measurements::PayloadBytes + 1];
    Measurements::makePayload(expected, seq, sentMs);
    if (memcmp(payload, expected, Measurements::PayloadBytes) != 0) return;
    received_ = true;
    receivedPayloadBytes_ = static_cast<uint16_t>(length);
    loopbackLatencyMs_ = millis() - sentMs;
}

void MqttTlsPubSubExperiment::handleMessageStatic(char* topic, uint8_t* payload, unsigned int length) {
    if (activeInstance_ != nullptr) {
        activeInstance_->handleMessage(topic, payload, length);
    }
}
