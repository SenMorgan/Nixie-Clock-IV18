// EspMqttPort over the fake client: the kit's port contract for a queueing, asynchronous client.

#include <string.h>

#include <memory>
#include <string>

#include <unity.h>

#include <EspMqttPort.h>
#include <FakeEspMqttClient.h>
#include <hakit/inbox.h>
#include <hakit/mqtt_link.h>

using hakit::PortState;
using hakit::testing::FakeBroker;
using hakit::testing::FakeClock;
using iv18::testing::FakeEspMqttClient;
using Port = iv18::EspMqttPort<FakeEspMqttClient>;
using Inbox = hakit::Inbox<4, 96, 128>;

namespace {

const char kId[] = "nixie-clock-iv18";
const char kWillTopic[] = "nixie-clock-iv18/availability";

struct Rig {
    FakeBroker broker;
    FakeClock clock;
    FakeEspMqttClient client{broker, clock};
    Port port{client};
    Inbox inbox;
    int chunks = 0;
    hakit::ConnectOptions options{kId, kId, "pw", kWillTopic, "offline"};

    Rig() {
        port.begin("broker.example", 1883);
        port.setSink(&Rig::sink, this);
    }
    static void sink(void* context, const char* topic, const uint8_t* payload, size_t length,
                     size_t index, size_t total) {
        Rig* rig = static_cast<Rig*>(context);
        ++rig->chunks;
        rig->inbox.pushChunk(topic, payload, length, index, total);
    }
    void pump(uint32_t ms) {
        port.loop();
        for (uint32_t done = 0; done < ms; done += 10) {
            clock.advance(10);
            port.loop();
        }
    }
    void connect() {
        port.startConnect(options);
        pump(10);
        TEST_ASSERT_TRUE(port.state() == PortState::Connected);
    }
    bool publish(const char* topic, const char* payload, bool retain) {
        return port.publish(topic, reinterpret_cast<const uint8_t*>(payload), strlen(payload), retain);
    }
};

std::unique_ptr<Rig> rig;

// Longer than the 1440 byte chunk of the client, with the serial slot near the end.
std::string bigPayload() {
    std::string p = "{\"x\":\"";
    for (int i = 0; i < 3000; ++i) p += static_cast<char>('a' + i % 26);
    p += "\",\"sn\":\"############\"}";
    return p;
}

}  // namespace

void setUp() { rig.reset(new Rig); }
void tearDown() {}

void test_fake_connect_is_asynchronous() {
    rig->client.setClientId(kId);
    rig->client.connect();
    TEST_ASSERT_FALSE(rig->client.connected());
    TEST_ASSERT_FALSE(rig->client.disconnected());
    rig->client.loop();
    TEST_ASSERT_TRUE(rig->client.connected());
}

void test_fake_publish_reaches_the_broker_only_in_loop() {
    rig->connect();
    TEST_ASSERT_TRUE(rig->publish("t", "1", false));
    TEST_ASSERT_EQUAL(0, rig->broker.count("t"));
    rig->port.loop();
    TEST_ASSERT_EQUAL(1, rig->broker.count("t"));
}

void test_fake_disconnect_alone_leaves_the_socket_open() {
    rig->connect();
    rig->client.disconnect(true);
    for (int i = 0; i < 100; ++i) rig->client.loop();
    TEST_ASSERT_FALSE(rig->client.disconnected());
    rig->client.closeSocket();
    TEST_ASSERT_TRUE(rig->client.disconnected());
}

void test_start_connect_passes_identity_will_and_session_options() {
    rig->connect();
    TEST_ASSERT_EQUAL_STRING("broker.example", rig->client.host.c_str());
    TEST_ASSERT_EQUAL(1883, rig->client.port);
    TEST_ASSERT_EQUAL_STRING(kId, rig->client.clientId.c_str());
    TEST_ASSERT_EQUAL_STRING(kId, rig->client.user.c_str());
    TEST_ASSERT_EQUAL_STRING("pw", rig->client.password.c_str());
    TEST_ASSERT_EQUAL(15, rig->client.keepAlive);
    TEST_ASSERT_TRUE(rig->client.cleanSession);
    TEST_ASSERT_EQUAL_STRING(kWillTopic, rig->client.willTopic.c_str());
    TEST_ASSERT_EQUAL_STRING("offline", rig->client.willPayload.c_str());
    TEST_ASSERT_TRUE(rig->client.willRetain);
    TEST_ASSERT_EQUAL(1, rig->client.willQos);
}

void test_null_user_means_no_credentials() {
    rig->options.user = nullptr;
    rig->options.password = nullptr;
    rig->connect();
    TEST_ASSERT_TRUE(rig->client.user.empty());
}

void test_state_is_connecting_until_connack() {
    rig->client.connectDelayMs = 200;
    rig->port.startConnect(rig->options);
    TEST_ASSERT_TRUE(rig->port.state() == PortState::Connecting);
    rig->pump(190);
    TEST_ASSERT_TRUE(rig->port.state() == PortState::Connecting);
    rig->pump(20);
    TEST_ASSERT_TRUE(rig->port.state() == PortState::Connected);
}

void test_broker_down_ends_in_disconnected() {
    rig->broker.up = false;
    rig->port.startConnect(rig->options);
    rig->pump(10);
    TEST_ASSERT_TRUE(rig->port.state() == PortState::Disconnected);
}

void test_hanging_connect_stays_connecting_until_abort() {
    rig->client.hangConnect = true;
    rig->port.startConnect(rig->options);
    rig->pump(60000);
    TEST_ASSERT_TRUE(rig->port.state() == PortState::Connecting);
    rig->port.abort();
    TEST_ASSERT_TRUE(rig->port.state() == PortState::Disconnected);
}

void test_unresolved_host_name_waits_without_connecting() {
    rig->client.resolved = false;
    rig->port.startConnect(rig->options);
    rig->pump(1000);
    TEST_ASSERT_TRUE(rig->port.state() == PortState::Connecting);
    TEST_ASSERT_EQUAL(0, rig->client.connectCalls);
    rig->client.resolved = true;
    rig->pump(10);
    TEST_ASSERT_TRUE(rig->port.state() == PortState::Connected);
    TEST_ASSERT_EQUAL(1, rig->client.connectCalls);
}

void test_connect_requested_while_client_is_still_closing_is_deferred() {
    rig->connect();
    rig->client.closeDelayMs = 500;
    rig->port.abort();
    rig->port.startConnect(rig->options);
    rig->pump(400);
    TEST_ASSERT_EQUAL(1, rig->client.connectCalls);
    TEST_ASSERT_TRUE(rig->port.state() == PortState::Connecting);
    rig->pump(200);
    TEST_ASSERT_EQUAL(2, rig->client.connectCalls);
    TEST_ASSERT_TRUE(rig->port.state() == PortState::Connected);
}

void test_silently_lost_session_is_reported_and_its_socket_closed() {
    rig->connect();
    rig->client.silent = true;
    rig->pump(10);
    TEST_ASSERT_TRUE(rig->port.state() == PortState::Disconnected);
    TEST_ASSERT_TRUE(rig->client.disconnected());
}

void test_no_port_call_advances_the_clock() {
    rig->connect();
    const uint32_t before = rig->clock.ms;
    rig->publish("t", "1", false);
    rig->port.subscribe("t");
    rig->port.loop();
    rig->port.disconnect();
    rig->port.abort();
    rig->port.startConnect(rig->options);
    rig->port.loop();
    TEST_ASSERT_EQUAL_UINT32(before, rig->clock.ms);
}

void test_publish_sends_bytes_and_retain_flag() {
    rig->connect();
    TEST_ASSERT_TRUE(rig->publish("t", "abc", true));
    TEST_ASSERT_TRUE(rig->port.publish("u", nullptr, 0, false));
    rig->pump(10);
    TEST_ASSERT_EQUAL_STRING("abc", rig->broker.retained("t")->c_str());
    TEST_ASSERT_EQUAL(1, rig->broker.count("u"));
    TEST_ASSERT_TRUE(rig->port.canPublishNow(100));
}

void test_publish_fails_when_not_connected() {
    TEST_ASSERT_FALSE(rig->publish("t", "1", false));
    TEST_ASSERT_FALSE(rig->port.subscribe("t"));
    TEST_ASSERT_FALSE(rig->port.canPublishNow(10));
    TEST_ASSERT_EQUAL(0, rig->broker.log.size());
}

void test_publish_and_subscribe_failures_are_reported() {
    rig->connect();
    rig->client.failPublishes = 1;
    rig->client.failSubscribes = 1;
    TEST_ASSERT_FALSE(rig->publish("t", "1", false));
    TEST_ASSERT_FALSE(rig->port.subscribe("t"));
}

void test_discovery_longer_than_a_client_chunk_is_published_whole() {
    rig->connect();
    const std::string payload = bigPayload();
    const hakit::DiscoverySource source =
        hakit::makeDiscoverySource("d", payload.c_str(), payload.size(), "0123456789ab");
    TEST_ASSERT_TRUE(rig->port.publishDiscovery(source));
    rig->pump(10);
    std::string expected = payload;
    expected.replace(expected.find("############"), 12, "0123456789ab");
    TEST_ASSERT_EQUAL_STRING(expected.c_str(), rig->broker.retained("d")->c_str());
}

void test_discovery_interrupted_stores_nothing() {
    rig->connect();
    rig->broker.setRetained("d", "old");
    rig->client.dropAfterPayloadBytes = 300;
    const std::string payload = bigPayload();
    const hakit::DiscoverySource source =
        hakit::makeDiscoverySource("d", payload.c_str(), payload.size(), "0123456789ab");
    TEST_ASSERT_TRUE(rig->port.publishDiscovery(source));  // accepted by the outbox
    rig->pump(10);
    TEST_ASSERT_EQUAL_STRING("old", rig->broker.retained("d")->c_str());
    TEST_ASSERT_EQUAL_STRING("offline", rig->broker.retained(kWillTopic)->c_str());
    TEST_ASSERT_TRUE(rig->port.state() == PortState::Disconnected);
}

void test_inbound_chunks_reach_the_sink_and_reassemble() {
    rig->connect();
    rig->port.subscribe("t");
    rig->pump(10);
    rig->client.inboundChunk = 5;
    rig->broker.publishFrom("t", "HELLO WORLD");
    rig->pump(10);
    TEST_ASSERT_EQUAL(3, rig->chunks);
    Inbox::Message message;
    TEST_ASSERT_TRUE(rig->inbox.pop(message));
    TEST_ASSERT_EQUAL_STRING("HELLO WORLD", message.payload);
}

void test_abort_is_unclean_and_the_will_fires() {
    rig->connect();
    rig->port.abort();
    TEST_ASSERT_EQUAL_STRING("offline", rig->broker.retained(kWillTopic)->c_str());
    TEST_ASSERT_TRUE(rig->client.disconnected());
}

void test_disconnect_is_clean_and_sends_what_was_queued_first() {
    rig->connect();
    rig->publish(kWillTopic, "offline", true);
    rig->port.disconnect();
    rig->pump(10);
    TEST_ASSERT_EQUAL(1, rig->broker.count(kWillTopic));
    TEST_ASSERT_TRUE(rig->port.state() == PortState::Disconnected);
}

void test_port_satisfies_the_kit_concept() {
    hakit::LinkConfig config;
    hakit::MqttLink<Port> link(rig->port, config);
    TEST_ASSERT_FALSE(link.connected());
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_fake_connect_is_asynchronous);
    RUN_TEST(test_fake_publish_reaches_the_broker_only_in_loop);
    RUN_TEST(test_fake_disconnect_alone_leaves_the_socket_open);
    RUN_TEST(test_start_connect_passes_identity_will_and_session_options);
    RUN_TEST(test_null_user_means_no_credentials);
    RUN_TEST(test_state_is_connecting_until_connack);
    RUN_TEST(test_broker_down_ends_in_disconnected);
    RUN_TEST(test_hanging_connect_stays_connecting_until_abort);
    RUN_TEST(test_unresolved_host_name_waits_without_connecting);
    RUN_TEST(test_connect_requested_while_client_is_still_closing_is_deferred);
    RUN_TEST(test_silently_lost_session_is_reported_and_its_socket_closed);
    RUN_TEST(test_no_port_call_advances_the_clock);
    RUN_TEST(test_publish_sends_bytes_and_retain_flag);
    RUN_TEST(test_publish_fails_when_not_connected);
    RUN_TEST(test_publish_and_subscribe_failures_are_reported);
    RUN_TEST(test_discovery_longer_than_a_client_chunk_is_published_whole);
    RUN_TEST(test_discovery_interrupted_stores_nothing);
    RUN_TEST(test_inbound_chunks_reach_the_sink_and_reassemble);
    RUN_TEST(test_abort_is_unclean_and_the_will_fires);
    RUN_TEST(test_disconnect_is_clean_and_sends_what_was_queued_first);
    RUN_TEST(test_port_satisfies_the_kit_concept);
    rig.reset();
    return UNITY_END();
}
