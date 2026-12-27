#pragma once

// The kit's MQTT port (hakit/mqtt_port.h) over espMqttClientAsync, or anything of its shape.
//
// Nothing here waits: connect() only starts, publish() copies into the client's outbox and
// loop() writes what the TCP window takes. The shape the client needs, besides the library's
// own members:
//   bool readyToConnect();   // false while the broker's host name is still being resolved
//   void loop();             // must leave a TCP handshake in progress alone
//   void closeSocket();      // closes TCP at once: the library's disconnect(true) does not do
//                            // that on ESP8266 (ClientAsync::stop() is empty in 1.7.3)

#include <stddef.h>
#include <stdint.h>

#include <memory>
#include <new>

#include <hakit/discovery.h>
#include <hakit/mqtt_port.h>

namespace iv18 {

template <class Client>
class EspMqttPort {
public:
    static constexpr bool kBlockingConnect = false;
    static constexpr uint16_t kKeepAliveS = 15;

    using ChunkSink = void (*)(void* context, const char* topic, const uint8_t* payload,
                               size_t length, size_t index, size_t total);

    explicit EspMqttPort(Client& client) : _client(client) {}

    void begin(const char* host, uint16_t port) {
        _client.setServer(host, port);
        _client.setKeepAlive(kKeepAliveS);
        _client.setCleanSession(true);
        _client.onMessage([this](const auto&, const char* topic, const uint8_t* payload,
                                 size_t length, size_t index, size_t total) {
            if (_sink != nullptr) _sink(_context, topic, payload, length, index, total);
        });
    }

    void setSink(ChunkSink sink, void* context) {
        _sink = sink;
        _context = context;
    }

    // The client keeps the pointers: the strings must outlive the connection.
    void startConnect(const hakit::ConnectOptions& options) {
        _client.setClientId(options.clientId);
        _client.setCredentials(options.user, options.password);
        if (options.willTopic != nullptr) {
            _client.setWill(options.willTopic, 1, true, options.willPayload);
        }
        _wanted = true;
        _live = false;
    }

    hakit::PortState state() {
        if (_wanted) return hakit::PortState::Connecting;
        if (_client.connected()) return hakit::PortState::Connected;
        return _client.disconnected() ? hakit::PortState::Disconnected
                                      : hakit::PortState::Connecting;
    }

    void loop() {
        _client.loop();
        if (_wanted) {
            if (!_client.disconnected()) _client.closeSocket();  // left over from the last connection
            if (_client.disconnected() && _client.readyToConnect()) {
                _wanted = false;
                _client.connect();
            }
        } else if (_client.connected()) {
            _live = true;
        } else if (_live) {  // lost: the library may leave the socket open
            _live = false;
            _client.closeSocket();
        }
    }

    // QoS 0. True: accepted by the client's outbox (rule 7.6 in its weaker form).
    bool publish(const char* topic, const uint8_t* payload, size_t length, bool retain) {
        static const uint8_t kEmpty[1] = {0};
        return state() == hakit::PortState::Connected &&
               _client.publish(topic, 0, retain, payload != nullptr ? payload : kEmpty, length) != 0;
    }

    bool subscribe(const char* filter) {
        return state() == hakit::PortState::Connected && _client.subscribe(filter, 0) != 0;
    }

    // Retained and whole. The payload is rendered into a temporary buffer: the library's
    // callback publish passes a wrong offset for every chunk after the first 1440 bytes.
    bool publishDiscovery(const hakit::DiscoverySource& source) {
        std::unique_ptr<uint8_t[]> buffer(new (std::nothrow) uint8_t[source.length]);
        if (!buffer) return false;
        size_t done = 0;
        while (done < source.length) {
            const size_t n =
                hakit::readDiscovery(source, done, buffer.get() + done, source.length - done);
            if (n == 0) return false;
            done += n;
        }
        return publish(source.topic, buffer.get(), source.length, true);
    }

    bool canPublishNow(size_t) { return state() == hakit::PortState::Connected; }

    void abort() {
        _wanted = false;
        _live = false;
        _client.disconnect(true);
        _client.closeSocket();
        _client.loop();
    }

    void disconnect() {
        _wanted = false;
        _live = false;
        _client.disconnect(false);
    }

private:
    Client& _client;
    ChunkSink _sink = nullptr;
    void* _context = nullptr;
    bool _wanted = false;
    bool _live = false;
};

}  // namespace iv18
