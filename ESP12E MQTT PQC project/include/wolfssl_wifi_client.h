#pragma once

#include <Arduino.h>
#include <Client.h>
#include <ESP8266WiFi.h>

#include <wolfssl/ssl.h>

enum WolfsslKeyExchangeMode {
    WOLFSSL_KEX_X25519_MLKEM768 = 1,
    WOLFSSL_KEX_X25519 = 2
};

class WolfsslWifiClient : public Client {
public:
    WolfsslWifiClient();
    ~WolfsslWifiClient() override;

    int connect(IPAddress ip, uint16_t port) override;
    int connect(const char* host, uint16_t port) override;
    size_t write(uint8_t data) override;
    size_t write(const uint8_t* buffer, size_t size) override;
    int available() override;
    int read() override;
    int read(uint8_t* buffer, size_t size) override;
    int peek() override;
    void flush() override;
    void stop() override;
    uint8_t connected() override;
    operator bool() override;

    void setInsecure(bool insecure);
    void setKeyExchangeMode(WolfsslKeyExchangeMode mode);
    int lastError() const;
    const char* tlsVersion() const;
    const char* cipherName() const;
    const char* keyExchangeGroup() const;
    uint32_t lastTcpConnectUs() const;
    uint32_t lastTlsHandshakeUs() const;
    uint32_t lastTlsSetupUs() const { return lastTlsSetupUs_; }
    uint32_t lastTlsTotalUs() const { return lastTlsTotalUs_; }
    uint32_t lastTransportConnectUs() const { return lastTransportConnectUs_; }

private:
    WiFiClient tcp_;
    WOLFSSL_CTX* ctx_;
    WOLFSSL* ssl_;
    bool insecure_;
    WolfsslKeyExchangeMode keyExchangeMode_;
    int lastError_;
    uint32_t lastTcpConnectUs_;
    uint32_t lastTlsHandshakeUs_;
    uint32_t lastTlsSetupUs_ = 0;
    uint32_t lastTlsTotalUs_ = 0;
    uint32_t lastTransportConnectUs_ = 0;
    uint8_t peekByte_;
    bool hasPeekByte_;

    int connectTls(const char* host);
    void freeTls();

    static int ioRecv(WOLFSSL* ssl, char* buffer, int size, void* ctx);
    static int ioSend(WOLFSSL* ssl, char* buffer, int size, void* ctx);
};
