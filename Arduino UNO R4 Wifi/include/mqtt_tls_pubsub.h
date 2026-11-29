#pragma once

#include <Arduino.h>
#include <PubSubClient.h>
#include <WiFiS3.h>

#include "wolfssl_wifi_client.h"
#include <experiment_measurements.h>

class TimedWiFiClient : public WiFiClient {
public:
    TimedWiFiClient();

    int connect(IPAddress ip, uint16_t port) override;
    int connect(const char* host, uint16_t port) override;
    uint32_t lastTcpConnectUs() const;

private:
    uint32_t lastTcpConnectUs_;
};

class MqttTlsPubSubExperiment {
public:
    MqttTlsPubSubExperiment();

    void begin();
    void loop();

private:
    struct Result {
        Measurements::MemorySample memory;
        uint32_t tlsSetupUs;
        uint32_t tlsExchangeUs;
        uint32_t transportConnectUs;
        uint16_t clientIdBytes;
        uint32_t sample;
        bool ok;
        bool connected;
        bool subscribed;
        bool published;
        bool received;
        int mqttState;
        int wolfsslError;
        char tlsVersion[24];
        char tlsCipher[48];
        char negotiatedKeyExchange[32];
        uint32_t totalUs;
        uint32_t tcpConnectUs;
        uint32_t tlsHandshakeUs;
        uint32_t mqttConnectTotalUs;
        uint32_t mqttConnectProtocolUs;
        uint32_t subscribeUs;
        uint32_t publishUs;
        uint32_t receiveWaitUs;
        uint32_t disconnectUs;
        uint32_t loopbackLatencyMs;
        uint32_t energyUjEst;
        uint32_t heapBefore;
        uint32_t heapAfterConnect;
        uint32_t heapAfterSubscribe;
        uint32_t heapAfterPublish;
        uint32_t heapAfter;
        uint32_t maxBlockBefore;
        uint32_t maxBlockAfter;
        uint8_t fragBefore;
        uint8_t fragAfter;
        uint16_t clientKeyShareBytes;
        uint16_t serverKeyShareBytes;
        uint16_t eccPublicBytes;
        uint16_t pqcPublicBytes;
        uint16_t pqcCiphertextBytes;
        uint16_t sharedSecretBytes;
        uint16_t mqttPayloadBytes;
        uint16_t rxPayloadBytes;
        int32_t rssi;
    };

    TimedWiFiClient plainClient_;
    WolfsslWifiClient tlsClient_;
    PubSubClient mqtt_;
    unsigned long lastSampleMs_;
    uint32_t sequence_;
    uint32_t pendingSequence_;
    uint8_t transportMode_;
    bool waitingForLoopback_;
    bool received_;
    uint32_t loopbackLatencyMs_;
    uint16_t receivedPayloadBytes_;

    static MqttTlsPubSubExperiment* activeInstance_;

    void connectWifi();
    void configureTransport();
    void runSample();
    uint8_t transportModeForSample(uint32_t sample) const;
    bool useTls() const;
    uint16_t brokerPort() const;
    const char* boardName() const;
    const char* transportName() const;
    const char* requestedKeyExchangeName() const;
    const char* tlsVersionName() const;
    const char* tlsCipherName() const;
    const char* negotiatedKeyExchangeName() const;
    uint32_t lastTcpConnectUs() const;
    void fillKeySizes(Result& result) const;
    void printResult(const Result& result) const;
    void handleMessage(char* topic, uint8_t* payload, unsigned int length);

    static void handleMessageStatic(char* topic, uint8_t* payload, unsigned int length);
};
