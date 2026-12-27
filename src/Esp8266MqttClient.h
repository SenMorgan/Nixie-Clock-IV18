#pragma once

// espMqttClientAsync 1.7.3 as iv18::EspMqttPort needs it on the ESP8266. Host-tested with the real
// library in test/test_real_client.

#include <Arduino.h>
#include <espMqttClientAsync.h>
#include <lwip/dns.h>

class Esp8266MqttClient : public espMqttClientAsync {
public:
    // Only if lwIP never reported an attempt: well above its own SYN timeout of about 20 s.
    static constexpr uint32_t kHandshakeLimitMs = 60000;

    Esp8266MqttClient() {
        _transport = &_recorder;
        _clientAsync.client.onConnect(&Esp8266MqttClient::tcpConnected, this);
        _clientAsync.client.onDisconnect(&Esp8266MqttClient::tcpDisconnected, this);
    }

    // host must outlive the client. It is resolved here and not by the library: with a name that
    // is not cached yet, lwIP would open the connection after the library has given it up.
    void setServer(const char* host, uint16_t port) {
        _serverName = host;
        _serverPort = port;
    }

    // Never waits. False while the name is being looked up or cannot be resolved.
    bool readyToConnect() {
        if (_resolving) return false;
        ip_addr_t address;
        switch (dns_gethostbyname(_serverName, &address, &Esp8266MqttClient::resolved, this)) {
            case ERR_OK:
                espMqttClientAsync::setServer(IPAddress(address), _serverPort);
                return true;
            case ERR_INPROGRESS:
                _resolving = true;
                return false;
            default:
                return false;
        }
    }

    bool connect() {
        _startedAt = millis();
        _abandoned = false;
        return espMqttClientAsync::connect();
    }

    // AsyncClient has no socket to show until TCP is up, so it reads as "disconnected" during the
    // handshake and the library's loop() would give the attempt up, CONNECT packet included.
    // The callbacks below drive the library themselves once TCP connected or failed.
    void loop() {
        if (_recorder.pending) {
            if (millis() - _startedAt < kHandshakeLimitMs) return;
            _recorder.pending = false;
        }
        espMqttClientAsync::loop();
    }

    // Closes TCP at once. ClientAsync::stop() has no ESP8266 body in espMqttClient 1.7.3.
    // During the handshake there is nothing to close yet: the attempt is marked and closed as soon
    // as it connects, before anything is sent. No other attempt starts while it is pending.
    void closeSocket() {
        if (_recorder.pending) _abandoned = true;
        _clientAsync.client.abort();
        _clientAsync.availableData = 0;
    }

private:
    // The library's transport, noting whether a TCP handshake was really started.
    class Recorder : public espMqttClientInternals::Transport {
    public:
        explicit Recorder(espMqttClientInternals::ClientAsync& tcp) : _tcp(tcp) {}
        bool connect(IPAddress ip, uint16_t port) override { return pending = _tcp.connect(ip, port); }
        bool connect(const char* host, uint16_t port) override { return pending = _tcp.connect(host, port); }
        size_t write(const uint8_t* buf, size_t size) override { return _tcp.write(buf, size); }
        int read(uint8_t* buf, size_t size) override { return _tcp.read(buf, size); }
        void stop() override { _tcp.stop(); }
        bool connected() override { return _tcp.connected(); }
        bool disconnected() override { return _tcp.disconnected(); }

        bool pending = false;

    private:
        espMqttClientInternals::ClientAsync& _tcp;
    };

    static void tcpConnected(void* self, AsyncClient* tcp) {
        Esp8266MqttClient* me = static_cast<Esp8266MqttClient*>(self);
        me->_recorder.pending = false;
        if (me->_abandoned) {
            tcp->close(true);  // not abort(): lwIP goes on using the socket after this callback
            return;
        }
        onConnectCb(static_cast<espMqttClientAsync*>(me), tcp);
    }

    static void tcpDisconnected(void* self, AsyncClient* tcp) {
        Esp8266MqttClient* me = static_cast<Esp8266MqttClient*>(self);
        me->_recorder.pending = false;
        onDisconnectCb(static_cast<espMqttClientAsync*>(me), tcp);
    }

    // The answer is in lwIP's cache: the next readyToConnect() reads it.
    static void resolved(const char*, const ip_addr_t*, void* self) {
        static_cast<Esp8266MqttClient*>(self)->_resolving = false;
    }

    Recorder _recorder{_clientAsync};
    const char* _serverName = "";
    uint16_t _serverPort = 0;
    uint32_t _startedAt = 0;
    bool _resolving = false;
    bool _abandoned = false;
};
