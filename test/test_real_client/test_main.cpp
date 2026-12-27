// The real espMqttClient 1.7.3 with src/Esp8266MqttClient.h, the port and the kit's MqttLink over
// a model of ESPAsyncTCP (test/stubs). One pass of loop() per millisecond.

#define ARDUINO_ARCH_ESP8266 1
#define EMC_ALLOW_NOT_CONNECTED_PUBLISH 0  // as in platformio.ini
#define EMC_MIN_FREE_MEMORY 8192

#include <memory>
#include <mutex>  // MqttClient.h declares one on Linux hosts without including it

#include <unity.h>

#include <ESPAsyncTCP.h>
#include <Esp8266MqttClient.h>
#include <EspMqttPort.h>
#include <hakit/mqtt_link.h>

// The library's translation units (not built as a library: it declares ESP platforms only).
#include <MqttClient.cpp>
#include <Packets/Packet.cpp>
#include <Packets/Parser.cpp>
#include <Packets/RemainingLength.cpp>
#include <Packets/StringUtil.cpp>
#include <Transport/ClientAsync.cpp>
#include <TypeDefs.cpp>
#include <espMqttClientAsync.cpp>

IPAddress::IPAddress() : _address(0) {}
IPAddress::IPAddress(uint32_t address) : _address(address) {}

namespace {

using Port = iv18::EspMqttPort<Esp8266MqttClient>;
using Link = hakit::MqttLink<Port>;

hakit::LinkConfig makeConfig() {
    hakit::LinkConfig config;
    config.connect.clientId = "clock";
    config.connect.user = "clock";
    config.connect.password = "***";
    config.connect.willTopic = "clock/availability";
    config.connect.willPayload = "offline";
    config.connectTimeoutMs = 5000;
    return config;
}

struct Rig {
    Esp8266MqttClient client;
    Port port{client};
    const hakit::LinkConfig config = makeConfig();
    Link link{port, config};
    int connected = 0;
    int disconnected = 0;

    Rig() { port.begin("192.0.2.1", 1883); }
    void run(uint32_t ms) {
        for (uint32_t i = 0; i < ms; ++i) {
            const hakit::LinkEvent event = link.poll(g_millis, true, true);
            if (event == hakit::LinkEvent::Connected) ++connected;
            if (event == hakit::LinkEvent::Disconnected) ++disconnected;
            g_net.step();
            ++g_millis;
        }
    }
};

std::unique_ptr<Rig> rig;

void assertOneStableSession() {
    TEST_ASSERT_TRUE(rig->link.connected());
    TEST_ASSERT_EQUAL(1, rig->connected);
    TEST_ASSERT_EQUAL(0, rig->disconnected);
    TEST_ASSERT_EQUAL(1, g_net.pcbs.size());
}

}  // namespace

void setUp() {
    g_millis = 0;
    g_net = StubNet();
    rig.reset(new Rig);
}

void tearDown() {
    rig.reset();
    while (!g_net.pcbs.empty()) g_net.remove(g_net.pcbs.front());
}

void test_connects_when_the_syn_ack_takes_2_ms() {
    g_net.rtt = 2;
    rig->run(60000);
    assertOneStableSession();
    TEST_ASSERT_EQUAL(1, g_net.syns);
    TEST_ASSERT_EQUAL(1, g_net.mqttConnects);
}

void test_connects_when_the_syn_ack_takes_50_ms() {
    g_net.rtt = 50;
    rig->run(60000);
    assertOneStableSession();
    TEST_ASSERT_EQUAL(1, g_net.syns);
}

void test_unanswered_broker_never_has_two_attempts_and_is_recovered() {
    g_net.mode = StubNet::Mode::Silent;
    rig->run(300000);
    TEST_ASSERT_EQUAL(0, rig->connected);
    TEST_ASSERT_EQUAL(1, g_net.maxPcbs);
    TEST_ASSERT_GREATER_THAN(3, g_net.syns);
    g_net.mode = StubNet::Mode::Answer;
    rig->run(90000);
    assertOneStableSession();
}

void test_refused_connection_is_retried_and_recovered() {
    g_net.mode = StubNet::Mode::Refuse;
    rig->run(60000);
    TEST_ASSERT_EQUAL(0, rig->connected);
    TEST_ASSERT_GREATER_THAN(3, g_net.syns);
    TEST_ASSERT_EQUAL(0, g_net.pcbs.size());
    g_net.mode = StubNet::Mode::Answer;
    rig->run(65000);
    assertOneStableSession();
}

void test_attempt_lwip_never_reports_does_not_stick_the_port() {
    g_net.mode = StubNet::Mode::Never;
    rig->run(10000);
    g_net.mode = StubNet::Mode::Answer;
    rig->run(120000);
    TEST_ASSERT_TRUE(rig->link.connected());
    TEST_ASSERT_EQUAL(1, rig->connected);
}

void test_connect_that_fails_at_once_is_retried_without_delay() {
    g_net.connectFails = true;
    rig->run(100);
    g_net.connectFails = false;
    rig->run(5100);
    assertOneStableSession();
}

// The broker is away for a while: the link gives an attempt up after 5 s, lwIP only after 21 s.
// The old attempt's error must not reach a newer connection.
void test_old_attempt_timing_out_does_not_drop_the_new_connection() {
    g_net.mode = StubNet::Mode::Silent;
    rig->run(12000);  // an attempt is pending in lwIP, the link has given it up
    TEST_ASSERT_EQUAL(1, g_net.pcbs.size());
    g_net.mode = StubNet::Mode::Answer;
    rig->run(120000);
    assertOneStableSession();
    TEST_ASSERT_EQUAL(1, g_net.maxPcbs);
}

// TCP comes up after the link stopped waiting: nothing is sent on it, so no session and no will.
void test_attempt_that_succeeds_too_late_is_closed_unused() {
    g_net.rtt = 8000;
    rig->run(7000);
    g_net.rtt = 2;
    rig->run(1500);  // the old attempt's SYN-ACK arrives now
    TEST_ASSERT_EQUAL(0, g_net.mqttConnects);
    TEST_ASSERT_EQUAL(0, g_net.pcbs.size());
    TEST_ASSERT_EQUAL(0, g_net.usesAfterFree);
    rig->run(60000);
    assertOneStableSession();
    TEST_ASSERT_EQUAL(1, g_net.mqttConnects);
    TEST_ASSERT_EQUAL(0, g_net.wills);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_connects_when_the_syn_ack_takes_2_ms);
    RUN_TEST(test_connects_when_the_syn_ack_takes_50_ms);
    RUN_TEST(test_unanswered_broker_never_has_two_attempts_and_is_recovered);
    RUN_TEST(test_refused_connection_is_retried_and_recovered);
    RUN_TEST(test_attempt_lwip_never_reports_does_not_stick_the_port);
    RUN_TEST(test_connect_that_fails_at_once_is_retried_without_delay);
    RUN_TEST(test_old_attempt_timing_out_does_not_drop_the_new_connection);
    RUN_TEST(test_attempt_that_succeeds_too_late_is_closed_unused);
    return UNITY_END();
}
