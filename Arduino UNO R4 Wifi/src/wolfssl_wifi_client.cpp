#include "wolfssl_wifi_client.h"
#include <experiment_measurements.h>

#include "unor4_board_metrics.h"
#include "unor4_tls_debug.h"
#include <wolfssl/error-ssl.h>

#ifndef WOLFSSL_IO_TIMEOUT_MS
#define WOLFSSL_IO_TIMEOUT_MS 15000
#endif

extern "C" int wolfsslArduinoGenerateSeed(unsigned char* output, unsigned int sz) {
    return UnoR4BoardMetrics::randomBytes(output, sz) ? 0 : -1;
}

WolfsslWifiClient::WolfsslWifiClient()
    : ctx_(nullptr),
      ssl_(nullptr),
      insecure_(true),
      keyExchangeMode_(WOLFSSL_KEX_X25519_MLKEM768),
      lastError_(0),
      lastTcpConnectUs_(0),
      lastTlsHandshakeUs_(0),
      peekByte_(0),
      hasPeekByte_(false) {
}

WolfsslWifiClient::~WolfsslWifiClient() {
    stop();
}

int WolfsslWifiClient::connect(IPAddress ip, uint16_t port) {
    Measurements::ScopedMicros transportTiming(lastTransportConnectUs_);
    lastTlsSetupUs_ = lastTlsTotalUs_ = lastTlsHandshakeUs_ = 0;
    stop();
    const uint32_t tcpStartUs = micros();
    if (!tcp_.connect(ip, port)) {
        lastTcpConnectUs_ = micros() - tcpStartUs;
        lastTlsHandshakeUs_ = 0;
        lastError_ = -1;
        return 0;
    }
    lastTcpConnectUs_ = micros() - tcpStartUs;
    return connectTls(nullptr);
}

int WolfsslWifiClient::connect(const char* host, uint16_t port) {
    Measurements::ScopedMicros transportTiming(lastTransportConnectUs_);
    lastTlsSetupUs_ = lastTlsTotalUs_ = lastTlsHandshakeUs_ = 0;
    stop();
    const uint32_t tcpStartUs = micros();
    if (!tcp_.connect(host, port)) {
        lastTcpConnectUs_ = micros() - tcpStartUs;
        lastTlsHandshakeUs_ = 0;
        lastError_ = -1;
        return 0;
    }
    lastTcpConnectUs_ = micros() - tcpStartUs;
    return connectTls(host);
}

size_t WolfsslWifiClient::write(uint8_t data) {
    return write(&data, 1);
}

size_t WolfsslWifiClient::write(const uint8_t* buffer, size_t size) {
    if (ssl_ == nullptr || !tcp_.connected()) {
        return 0;
    }

    size_t written = 0;
    const unsigned long start = millis();
    while (written < size) {
        if (millis() - start >= WOLFSSL_IO_TIMEOUT_MS) {
            lastError_ = WOLFSSL_CBIO_ERR_TIMEOUT;
            break;
        }
        const int ret = wolfSSL_write(ssl_, buffer + written, static_cast<int>(size - written));
        if (ret > 0) {
            written += static_cast<size_t>(ret);
            continue;
        }

        lastError_ = wolfSSL_get_error(ssl_, ret);
        if (lastError_ == WOLFSSL_ERROR_WANT_READ || lastError_ == WOLFSSL_ERROR_WANT_WRITE) {
            delay(1);
            continue;
        }
        break;
    }
    return written;
}

int WolfsslWifiClient::available() {
    if (hasPeekByte_) {
        return 1;
    }
    if (ssl_ == nullptr) {
        return 0;
    }

    const int pending = wolfSSL_pending(ssl_);
    if (pending > 0) {
        return pending;
    }
    return tcp_.available();
}

int WolfsslWifiClient::read() {
    uint8_t value;
    const int ret = read(&value, 1);
    return ret == 1 ? value : -1;
}

int WolfsslWifiClient::read(uint8_t* buffer, size_t size) {
    if (buffer == nullptr || size == 0 || ssl_ == nullptr) {
        return -1;
    }

    if (hasPeekByte_) {
        buffer[0] = peekByte_;
        hasPeekByte_ = false;
        if (size == 1) {
            return 1;
        }
        const int rest = read(buffer + 1, size - 1);
        return rest < 0 ? 1 : rest + 1;
    }

    const int ret = wolfSSL_read(ssl_, buffer, static_cast<int>(size));
    if (ret > 0) {
        return ret;
    }

    lastError_ = wolfSSL_get_error(ssl_, ret);
    if (lastError_ == WOLFSSL_ERROR_WANT_READ || lastError_ == WOLFSSL_ERROR_WANT_WRITE) {
        return -1;
    }
    return -1;
}

int WolfsslWifiClient::peek() {
    if (hasPeekByte_) {
        return peekByte_;
    }
    const int value = read();
    if (value < 0) {
        return -1;
    }
    peekByte_ = static_cast<uint8_t>(value);
    hasPeekByte_ = true;
    return value;
}

void WolfsslWifiClient::flush() {
    tcp_.flush();
}

void WolfsslWifiClient::stop() {
    if (ssl_ != nullptr && wolfSSL_is_init_finished(ssl_)) wolfSSL_shutdown(ssl_);
    freeTls();
    tcp_.stop();
    hasPeekByte_ = false;
}

uint8_t WolfsslWifiClient::connected() {
    return tcp_.connected() && ssl_ != nullptr;
}

WolfsslWifiClient::operator bool() {
    return connected();
}

void WolfsslWifiClient::setInsecure(bool insecure) {
    insecure_ = insecure;
}

void WolfsslWifiClient::setKeyExchangeMode(WolfsslKeyExchangeMode mode) {
    keyExchangeMode_ = mode;
}

int WolfsslWifiClient::lastError() const {
    return lastError_;
}

const char* WolfsslWifiClient::tlsVersion() const {
    return ssl_ == nullptr ? "none" : wolfSSL_get_version(ssl_);
}

const char* WolfsslWifiClient::cipherName() const {
    return ssl_ == nullptr ? "none" : wolfSSL_get_cipher_name(ssl_);
}

const char* WolfsslWifiClient::keyExchangeGroup() const {
    if (ssl_ == nullptr) {
        return "none";
    }
    const char* group = wolfSSL_get_curve_name(ssl_);
    return group == nullptr ? "unknown" : group;
}

uint32_t WolfsslWifiClient::lastTcpConnectUs() const {
    return lastTcpConnectUs_;
}

uint32_t WolfsslWifiClient::lastTlsHandshakeUs() const {
    return lastTlsHandshakeUs_;
}

int WolfsslWifiClient::connectTls(const char* host) {
    Measurements::ScopedMicros tlsTiming(lastTlsTotalUs_);
    Measurements::ScopedMicros setupTiming(lastTlsSetupUs_);
    lastTlsHandshakeUs_ = 0;
    if (!tlsDebugBegin(keyExchangeMode_ == WOLFSSL_KEX_X25519_MLKEM768 ?
                       "X25519MLKEM768" : "X25519")) {
        lastError_ = -1;
        tcp_.stop();
        return 0;
    }
    static bool wolfsslReady = false;
    if (!wolfsslReady) {
        tlsDebugStage("wolfSSL_Init_start");
        const int initStatus = wolfSSL_Init();
        tlsDebugStage("wolfSSL_Init_done", initStatus);
        if (initStatus != WOLFSSL_SUCCESS) {
            lastError_ = initStatus;
            tcp_.stop();
            tlsDebugEnd(lastError_);
            return 0;
        }
        wolfsslReady = true;
    }

    tlsDebugStage("ctx_new_start");
    ctx_ = wolfSSL_CTX_new(wolfTLSv1_3_client_method());
    tlsDebugStage("ctx_new_done", ctx_ != nullptr);
    if (ctx_ == nullptr) {
        lastError_ = -2;
        tcp_.stop();
        tlsDebugEnd(lastError_);
        return 0;
    }

    wolfSSL_CTX_SetIORecv(ctx_, ioRecv);
    wolfSSL_CTX_SetIOSend(ctx_, ioSend);

    if (insecure_) {
        wolfSSL_CTX_set_verify(ctx_, WOLFSSL_VERIFY_NONE, nullptr);
    }

    tlsDebugStage("ssl_new_start");
    ssl_ = wolfSSL_new(ctx_);
    tlsDebugStage("ssl_new_done", ssl_ != nullptr);
    if (ssl_ == nullptr) {
        lastError_ = -3;
        freeTls();
        tcp_.stop();
        tlsDebugEnd(lastError_);
        return 0;
    }

    wolfSSL_SetIOReadCtx(ssl_, this);
    wolfSSL_SetIOWriteCtx(ssl_, this);
    wolfSSL_set_using_nonblock(ssl_, 1);

    if (host != nullptr) {
        wolfSSL_UseSNI(ssl_, WOLFSSL_SNI_HOST_NAME, host, static_cast<unsigned short>(strlen(host)));
    }

    int group = keyExchangeMode_ == WOLFSSL_KEX_X25519_MLKEM768 ?
        WOLFSSL_X25519MLKEM768 : WOLFSSL_ECC_X25519;
    tlsDebugStage("set_groups_start");
    int configStatus = wolfSSL_set_groups(ssl_, &group, 1);
    tlsDebugStage("set_groups_done", configStatus);
    if (configStatus == WOLFSSL_SUCCESS) {
        tlsDebugStage("keyshare_start");
        configStatus = wolfSSL_UseKeyShare(ssl_, group);
        tlsDebugStage("keyshare_done", configStatus);
    }
    if (configStatus != WOLFSSL_SUCCESS) {
        lastError_ = configStatus;
        freeTls();
        tcp_.stop();
        tlsDebugEnd(lastError_);
        return 0;
    }

    tlsDebugStage("handshake_start");
    const unsigned long start = millis();
    const uint32_t tlsStartUs = micros();
    setupTiming.finish();
    while (true) {
        const int ret = wolfSSL_connect(ssl_);
        if (ret == WOLFSSL_SUCCESS) {
            lastTlsHandshakeUs_ = micros() - tlsStartUs;
            lastError_ = 0;
            tlsDebugStage("handshake_ok", ret);
            tlsDebugEnd(0);
            return 1;
        }

        lastError_ = wolfSSL_get_error(ssl_, ret);
        if (lastError_ != WOLFSSL_ERROR_WANT_READ && lastError_ != WOLFSSL_ERROR_WANT_WRITE) {
            lastTlsHandshakeUs_ = micros() - tlsStartUs;
            tlsDebugStage("handshake_failed_ret", ret);
            tlsDebugStage("handshake_failed_error", lastError_);
            freeTls();
            tcp_.stop();
            tlsDebugEnd(lastError_);
            return 0;
        }
        if (millis() - start > WOLFSSL_IO_TIMEOUT_MS) {
            lastTlsHandshakeUs_ = micros() - tlsStartUs;
            lastError_ = WOLFSSL_CBIO_ERR_TIMEOUT;
            tlsDebugStage("handshake_timeout", lastError_);
            freeTls();
            tcp_.stop();
            tlsDebugEnd(lastError_);
            return 0;
        }
        delay(1);
    }
}

void WolfsslWifiClient::freeTls() {
    tlsDebugStage("cleanup_start");
    if (ssl_ != nullptr) {
        wolfSSL_free(ssl_);
        ssl_ = nullptr;
    }
    if (ctx_ != nullptr) {
        wolfSSL_CTX_free(ctx_);
        ctx_ = nullptr;
    }
    tlsDebugStage("cleanup_done");
}

int WolfsslWifiClient::ioRecv(WOLFSSL*, char* buffer, int size, void* ctx) {
    WolfsslWifiClient* self = static_cast<WolfsslWifiClient*>(ctx);
    if (self == nullptr || !self->tcp_.connected()) {
        return WOLFSSL_CBIO_ERR_CONN_CLOSE;
    }

    const unsigned long start = millis();
    while (!self->tcp_.available()) {
        if (!self->tcp_.connected()) {
            return WOLFSSL_CBIO_ERR_CONN_CLOSE;
        }
        if (millis() - start > WOLFSSL_IO_TIMEOUT_MS) {
            return WOLFSSL_CBIO_ERR_WANT_READ;
        }
        delay(1);
    }

    return self->tcp_.read(reinterpret_cast<uint8_t*>(buffer), size);
}

int WolfsslWifiClient::ioSend(WOLFSSL*, char* buffer, int size, void* ctx) {
    WolfsslWifiClient* self = static_cast<WolfsslWifiClient*>(ctx);
    if (self == nullptr || !self->tcp_.connected()) {
        return WOLFSSL_CBIO_ERR_CONN_CLOSE;
    }

    const size_t written = self->tcp_.write(reinterpret_cast<const uint8_t*>(buffer), size);
    return written == 0 ? WOLFSSL_CBIO_ERR_WANT_WRITE : static_cast<int>(written);
}
