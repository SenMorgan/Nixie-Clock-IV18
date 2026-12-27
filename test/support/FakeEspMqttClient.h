#pragma once

// The part of espMqttClientAsync 1.7.3 (plus the two members of src/Esp8266MqttClient.h) that
// EspMqttPort uses, over the kit's FakeBroker. Nothing reaches the broker inside connect(),
// publish() or subscribe(): loop() does it. No method advances the clock.
//
// It copies one defect of the library on ESP8266: disconnect(true) does NOT close the socket
// (ClientAsync::stop() has no ESP8266 body), only closeSocket() does.
//
// The library's publish(PayloadCallback) is deliberately absent: in 1.7.3 it is broken for
// payloads above 1440 bytes (docs/migration-2.0.0.md), so the port must not use it.

#include <stddef.h>
#include <stdint.h>

#include <deque>
#include <functional>
#include <string>

#include <hakit/testing/fake_broker.h>
#include <hakit/testing/fake_clock.h>

namespace iv18 {
namespace testing {

struct FakeProperties {
    uint8_t qos;
    bool dup;
    bool retain;
    uint16_t packetId;
};

class FakeEspMqttClient {
public:
    using MessageCallback = std::function<void(const FakeProperties&, const char*, const uint8_t*,
                                               size_t, size_t, size_t)>;

    FakeEspMqttClient(hakit::testing::FakeBroker& broker, hakit::testing::FakeClock& clock)
        : _broker(broker), _clock(clock) {}

    // Fault injection
    uint32_t connectDelayMs = 0;      // CONNACK arrives this long after connect()
    bool hangConnect = false;         // the attempt never completes and never fails (unanswered SYN)
    uint32_t closeDelayMs = 0;        // after closeSocket() the client stays "closing" this long
    int failPublishes = 0;            // the next N publish() calls return 0
    int failSubscribes = 0;           // the next N subscribe() calls return 0
    int dropAfterPayloadBytes = -1;   // the socket dies after this many bytes of a payload (once)
    bool silent = false;              // the network drops everything: the client gives up, the socket stays
    bool resolved = true;             // false: the host name is not resolved yet
    size_t inboundChunk = 0;          // 0 = whole payload per callback, else bytes per callback
    int deliveriesPerLoop = 1;        // inbound messages handed over by one loop()

    // Observation
    int connectCalls = 0;
    int closeCalls = 0;
    std::string host, clientId, user, password, willTopic, willPayload;
    uint16_t port = 0;
    uint16_t keepAlive = 0;
    bool cleanSession = false;
    bool willRetain = false;
    uint8_t willQos = 0;

    FakeEspMqttClient& setServer(const char* h, uint16_t p) { host = h; port = p; return *this; }
    FakeEspMqttClient& setClientId(const char* id) { clientId = id; return *this; }
    FakeEspMqttClient& setCredentials(const char* u, const char* p) {
        user = u ? u : "";
        password = p ? p : "";
        return *this;
    }
    FakeEspMqttClient& setWill(const char* topic, uint8_t qos, bool retain, const char* payload) {
        willTopic = topic;
        willQos = qos;
        willRetain = retain;
        willPayload = payload;
        return *this;
    }
    FakeEspMqttClient& setKeepAlive(uint16_t s) { keepAlive = s; return *this; }
    FakeEspMqttClient& setCleanSession(bool clean) { cleanSession = clean; return *this; }
    FakeEspMqttClient& onMessage(MessageCallback callback) { _onMessage = callback; return *this; }

    bool readyToConnect() { return resolved; }

    bool connect() {
        if (_state != State::Disconnected) return false;
        ++connectCalls;
        _state = State::Connecting;
        _since = _clock.ms;
        return true;
    }

    bool disconnect(bool force = false) {
        if (force && _state != State::Disconnected) {
            _state = State::Stuck;
            return true;
        }
        if (!force && _state == State::Connected) {
            _state = State::Flushing;
            return true;
        }
        return false;
    }

    void closeSocket() {
        ++closeCalls;
        if (_state == State::Disconnected || _state == State::Closing) return;
        _outbox.clear();
        _broker.disconnect(_session, false);  // RST or FIN without DISCONNECT: the will
        _session = -1;
        _since = _clock.ms;
        _state = closeDelayMs ? State::Closing : State::Disconnected;
    }

    bool connected() const { return _state == State::Connected; }
    bool disconnected() const { return _state == State::Disconnected; }

    uint16_t publish(const char* topic, uint8_t qos, bool retain, const uint8_t* payload, size_t length) {
        (void)qos;
        if (_state != State::Connected) return 0;
        if (failPublishes > 0) {
            --failPublishes;
            return 0;
        }
        _outbox.push_back({false, topic, std::string(reinterpret_cast<const char*>(payload), length), retain});
        return 1;
    }

    uint16_t subscribe(const char* topic, uint8_t qos) {
        (void)qos;
        if (_state != State::Connected) return 0;
        if (failSubscribes > 0) {
            --failSubscribes;
            return 0;
        }
        _outbox.push_back({true, topic, "", false});
        return 1;
    }

    void loop() {
        switch (_state) {
            case State::Connecting: connectStep(); break;
            case State::Connected: connectedStep(); break;
            case State::Flushing:
                if (flush()) {
                    _broker.disconnect(_session, true);
                    _state = State::Disconnected;
                }
                break;
            case State::Closing:
                if (_clock.ms - _since >= closeDelayMs) _state = State::Disconnected;
                break;
            case State::Disconnected:
            case State::Stuck: break;
        }
    }

private:
    enum class State { Disconnected, Connecting, Connected, Flushing, Stuck, Closing };
    struct Out {
        bool subscribe;
        std::string topic;
        std::string payload;
        bool retain;
    };

    void connectStep() {
        if (hangConnect || _clock.ms - _since < connectDelayMs) return;
        hakit::testing::Will will{willTopic, willPayload, willRetain};
        _session = silent ? -1 : _broker.connect(clientId, willTopic.empty() ? nullptr : &will);
        _state = _session < 0 ? State::Disconnected : State::Connected;
    }

    void connectedStep() {
        if (silent) {  // keep-alive ran out: the client stops, nothing closes the socket
            _broker.disconnect(_session, false);
            _outbox.clear();
            _state = State::Stuck;
            return;
        }
        if (!_broker.alive(_session)) {  // the broker closed the connection
            _outbox.clear();
            _state = State::Disconnected;
            return;
        }
        if (!flush()) return;
        hakit::testing::Message message;
        for (int i = 0; i < deliveriesPerLoop && _broker.pollDelivery(_session, message); ++i) {
            deliver(message);
        }
    }

    // False: the connection died on the way.
    bool flush() {
        while (!_outbox.empty()) {
            const Out out = _outbox.front();
            _outbox.pop_front();
            if (out.subscribe) {
                _broker.subscribe(_session, out.topic);
            } else if (dropAfterPayloadBytes >= 0 && out.payload.size() > static_cast<size_t>(dropAfterPayloadBytes)) {
                dropAfterPayloadBytes = -1;
                _outbox.clear();
                _broker.disconnect(_session, false);
                _state = State::Disconnected;
                return false;
            } else {
                _broker.publish(_session, {out.topic, out.payload, out.retain});
            }
        }
        return true;
    }

    void deliver(const hakit::testing::Message& message) {
        const FakeProperties properties{0, false, message.retained, 0};
        const uint8_t* data = reinterpret_cast<const uint8_t*>(message.payload.data());
        const size_t total = message.payload.size();
        const size_t chunk = inboundChunk ? inboundChunk : total;
        size_t index = 0;
        do {
            const size_t length = total - index < chunk ? total - index : chunk;
            if (_onMessage) _onMessage(properties, message.topic.c_str(), data + index, length, index, total);
            index += length;
        } while (index < total);
    }

    hakit::testing::FakeBroker& _broker;
    hakit::testing::FakeClock& _clock;
    MessageCallback _onMessage;
    std::deque<Out> _outbox;
    State _state = State::Disconnected;
    int _session = -1;
    uint32_t _since = 0;
};

}  // namespace testing
}  // namespace iv18
