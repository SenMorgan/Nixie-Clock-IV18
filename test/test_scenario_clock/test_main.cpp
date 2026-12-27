// The firmware in the loop on the host: MqttLink, the port, the settings, the marquee and the
// application over a fake broker, driven as src/main.cpp drives them.

#include <string.h>

#include <memory>
#include <string>
#include <vector>

#include <unity.h>

#include <ClockApp.h>
#include <EspMqttPort.h>
#include <FakeEspMqttClient.h>
#include <hakit/testing/fake_clock.h>
#include <hakit/testing/fake_storage.h>

using hakit::testing::FakeBroker;
using hakit::testing::FakeClock;
using hakit::testing::FakeFlash;
using iv18::testing::FakeEspMqttClient;

#define R "nixie-clock-iv18"
#define DISCOVERY "homeassistant/device/nixie_clock_iv18/config"

namespace {

using Port = iv18::EspMqttPort<FakeEspMqttClient>;
using Link = hakit::MqttLink<Port, iv18::ClockInbox>;
using App = iv18::ClockApp<Link>;

const char kPayload[] = "{\"payload\":\"discovery\",\"sn\":\"############\"}";

uint32_t fixedRandom(uint32_t) { return 3200; }

iv18::ClockSettings defaults() { return iv18::makeSettings(100, true, 300, 15); }

// Everything that lives in RAM: a power cut destroys it.
struct Device {
    FakeEspMqttClient client;
    Port port{client};
    hakit::DiscoverySource source;
    hakit::LinkConfig config;
    Link link{port, config};
    iv18::SettingsStore settings;
    iv18::Marquee marquee;
    App app{link, settings, marquee};

    Device(FakeBroker& broker, FakeClock& clock, FakeFlash& flash)
        : client(broker, clock),
          source(hakit::makeDiscoverySource(DISCOVERY, kPayload, sizeof(kPayload) - 1, "0123456789ab")),
          config(iv18::makeLinkConfig("secret", &source, fixedRandom)),
          settings(flash, defaults()) {
        port.begin("broker", 1883);
        port.setSink(&Device::sink, this);
        settings.begin();
    }
    static void sink(void* self, const char* topic, const uint8_t* payload, size_t length,
                     size_t index, size_t total) {
        static_cast<Device*>(self)->link.onMessageChunk(topic, payload, length, index, total);
    }
};

struct World {
    FakeBroker broker;
    FakeClock clock;
    FakeFlash flash;
    std::unique_ptr<Device> device;
    bool networkUp = true;
    long rssi = -61;
    uint32_t uptimeOverride = 0;
    uint32_t bootedAt = 0;

    void boot() {
        device.reset(new Device(broker, clock, flash));
        bootedAt = clock.ms;
    }
    void step() {
        const uint32_t before = clock.ms;
        const uint32_t uptime = uptimeOverride ? uptimeOverride : (clock.ms - bootedAt) / 1000;
        device->app.loop(clock.ms, networkUp, {rssi, uptime, "power_on"});
        device->settings.loop(clock.ms);
        uint8_t line[iv18::kLineLength];
        device->marquee.render(clock.ms, line);
        TEST_ASSERT_EQUAL_UINT32(before, clock.ms);
    }
    void run(uint32_t ms) {
        step();
        for (uint32_t done = 0; done < ms; done += 10) {
            clock.advance(10);
            step();
        }
    }
    // A command from Home Assistant, followed by enough loops to handle it.
    void command(const char* topic, const std::string& payload) {
        broker.publishFrom(topic, payload);
        run(50);
    }
    std::string last(const char* topic) {
        const hakit::testing::Message* m = broker.last(topic);
        return m ? m->payload : std::string("<none>");
    }
    int connects() { return device->client.connectCalls; }
};

std::unique_ptr<World> w;

void bootConnected() {
    w->boot();
    w->run(100);
    TEST_ASSERT_TRUE(w->device->link.connected());
    w->broker.clearLog();
}

const char* const kControlStates[] = {R "/brightness/state", R "/animations/state",
                                      R "/message/state", R "/scroll_interval/state",
                                      R "/message_duration/state"};

void assertControls(const std::vector<std::string>& values) {
    for (size_t i = 0; i < 5; ++i) {
        const std::string* retained = w->broker.retained(kControlStates[i]);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(values[i].c_str(), retained ? retained->c_str() : "",
                                         kControlStates[i]);
    }
}

}  // namespace

void setUp() { w.reset(new World); }
void tearDown() {}

void test_boot_sequence_on_the_broker() {
    w->boot();
    w->run(100);
    const char* expected[][2] = {
        {R "/brightness/set", ""},         {R "/animations/set", ""},
        {R "/message/set", ""},            {R "/scroll_interval/set", ""},
        {R "/message_duration/set", ""},
        {DISCOVERY, "{\"payload\":\"discovery\",\"sn\":\"0123456789ab\"}"},
        {R "/availability", "online"},     {R "/brightness/state", "100"},
        {R "/animations/state", "ON"},     {R "/message/state", ""},
        {R "/scroll_interval/state", "300"},
        {R "/message_duration/state", "15"}};
    TEST_ASSERT_EQUAL(12, w->broker.log.size());
    for (size_t i = 0; i < 12; ++i) {
        TEST_ASSERT_EQUAL_STRING(expected[i][0], w->broker.log[i].topic.c_str());
        TEST_ASSERT_EQUAL_STRING(expected[i][1], w->broker.log[i].payload.c_str());
        TEST_ASSERT_TRUE(w->broker.log[i].retained);
    }
    w->run(9800);
    TEST_ASSERT_EQUAL(0, w->broker.count(R "/state"));
    w->run(300);
    TEST_ASSERT_EQUAL(1, w->broker.count(R "/state"));
    TEST_ASSERT_EQUAL_STRING("{\"rssi\":-61,\"restart_reason\":\"power_on\",\"uptime\":10}",
                             w->last(R "/state").c_str());
    TEST_ASSERT_FALSE(w->broker.last(R "/state")->retained);
}

void test_stored_settings_are_published_at_power_up() {
    const iv18::ClockSettings s = iv18::makeSettings(40, false, 500, 60);
    TEST_ASSERT_TRUE(hakit::saveBlob(w->flash, iv18::kSettingsMagic, iv18::kSettingsVersion, s));
    w->boot();
    w->run(100);
    assertControls({"40", "OFF", "", "500", "60"});
}

void test_stale_retained_commands_are_never_applied() {
    w->broker.setRetained(R "/brightness/set", "5");
    w->broker.setRetained(R "/message/set", "OLD");
    w->boot();
    w->run(1000);
    TEST_ASSERT_EQUAL(100, w->device->settings.get().brightness);
    TEST_ASSERT_FALSE(w->device->marquee.active());
    TEST_ASSERT_NULL(w->broker.retained(R "/brightness/set"));
    TEST_ASSERT_NULL(w->broker.retained(R "/message/set"));
}

void test_brightness_command() {
    bootConnected();
    w->command(R "/brightness/set", "40");
    TEST_ASSERT_EQUAL(40, w->device->settings.get().brightness);
    TEST_ASSERT_EQUAL_STRING("40", w->last(R "/brightness/state").c_str());
    w->command(R "/brightness/set", "41.0");
    TEST_ASSERT_EQUAL_STRING("41", w->last(R "/brightness/state").c_str());
}

void test_rejected_commands_republish_the_current_state() {
    bootConnected();
    const char* bad[] = {"101", "-1", "abc", "", "4 0", "50.5"};
    for (const char* payload : bad) {
        const size_t before = w->broker.count(R "/brightness/state");
        w->command(R "/brightness/set", payload);
        TEST_ASSERT_EQUAL_MESSAGE(100, w->device->settings.get().brightness, payload);
        TEST_ASSERT_EQUAL_MESSAGE(before + 1, w->broker.count(R "/brightness/state"), payload);
        TEST_ASSERT_EQUAL_STRING("100", w->last(R "/brightness/state").c_str());
    }
}

void test_switch_payloads_are_exact() {
    bootConnected();
    w->command(R "/animations/set", "OFF");
    TEST_ASSERT_EQUAL_STRING("OFF", w->last(R "/animations/state").c_str());
    w->command(R "/animations/set", "ON");
    const char* bad[] = {"off", "0", ""};
    for (const char* payload : bad) {
        const size_t before = w->broker.count(R "/animations/state");
        w->command(R "/animations/set", payload);
        TEST_ASSERT_EQUAL(1, w->device->settings.get().animations);
        TEST_ASSERT_EQUAL(before + 1, w->broker.count(R "/animations/state"));
        TEST_ASSERT_EQUAL_STRING("ON", w->last(R "/animations/state").c_str());
    }
}

void test_interval_and_duration_bounds() {
    bootConnected();
    const char* interval[] = {"50", "5000"};
    for (const char* v : interval) {
        w->command(R "/scroll_interval/set", v);
        TEST_ASSERT_EQUAL_STRING(v, w->last(R "/scroll_interval/state").c_str());
    }
    const char* duration[] = {"1", "3600"};
    for (const char* v : duration) {
        w->command(R "/message_duration/set", v);
        TEST_ASSERT_EQUAL_STRING(v, w->last(R "/message_duration/state").c_str());
    }
    w->command(R "/scroll_interval/set", "49");
    w->command(R "/scroll_interval/set", "5001");
    w->command(R "/message_duration/set", "0");
    w->command(R "/message_duration/set", "3601");
    TEST_ASSERT_EQUAL(5000, w->device->settings.get().scrollIntervalMs);
    TEST_ASSERT_EQUAL(3600, w->device->settings.get().messageDurationS);
}

void test_message_is_shown_and_its_state_follows() {
    bootConnected();
    w->command(R "/message/set", "HELLO");
    TEST_ASSERT_TRUE(w->device->marquee.active());
    TEST_ASSERT_EQUAL_STRING("HELLO", w->last(R "/message/state").c_str());
    w->broker.clearLog();
    w->run(16000);
    TEST_ASSERT_FALSE(w->device->marquee.active());
    TEST_ASSERT_EQUAL(1, w->broker.count(R "/message/state"));
    TEST_ASSERT_EQUAL_STRING("", w->last(R "/message/state").c_str());
}

void test_empty_message_stops_and_clears_the_state() {
    bootConnected();
    w->command(R "/message/set", "HELLO");
    w->command(R "/message/set", "");
    TEST_ASSERT_FALSE(w->device->marquee.active());
    TEST_ASSERT_EQUAL_STRING("", w->last(R "/message/state").c_str());
}

void test_message_replaced_by_the_clock_itself_clears_the_state() {
    bootConnected();
    w->command(R "/message/set", "HELLO");
    // main.cpp scrolls the address once the previous message ended, possibly in the same pass.
    w->device->marquee.start("192.0.2.7", w->clock.ms, iv18::Marquee::Options());
    w->run(50);
    TEST_ASSERT_EQUAL_STRING("", w->last(R "/message/state").c_str());
}

void test_bad_messages_are_rejected() {
    bootConnected();
    const std::string bad[] = {"\x01" "abc", std::string("A\0B", 3)};
    for (const std::string& payload : bad) {
        const size_t before = w->broker.count(R "/message/state");
        w->command(R "/message/set", payload);
        TEST_ASSERT_FALSE(w->device->marquee.active());
        TEST_ASSERT_EQUAL(before + 1, w->broker.count(R "/message/state"));
    }
    w->command(R "/message/set", std::string(129, 'x'));
    TEST_ASSERT_FALSE(w->device->marquee.active());
    TEST_ASSERT_EQUAL_UINT32(0, w->device->link.droppedCommands());
    w->command(R "/message/set", std::string(257, 'x'));
    TEST_ASSERT_FALSE(w->device->marquee.active());
    TEST_ASSERT_EQUAL_UINT32(1, w->device->link.droppedCommands());
    TEST_ASSERT_TRUE(w->device->link.connected());
}

bool darkAt(uint32_t ms) {  // is the tube dark this long from now, while a message runs
    uint8_t line[iv18::kLineLength];
    w->run(ms);
    TEST_ASSERT_TRUE(w->device->marquee.render(w->clock.ms, line));
    return line[0] == 0;
}

void test_plain_text_uses_the_stored_duration_and_does_not_blink() {
    bootConnected();
    w->command(R "/message_duration/set", "10");
    w->command(R "/message/set", "HI");
    TEST_ASSERT_FALSE(darkAt(300));  // the second half period of a blink
    w->run(9000);
    TEST_ASSERT_TRUE(w->device->marquee.active());
    w->run(1000);
    TEST_ASSERT_FALSE(w->device->marquee.active());
}

void test_json_message_blinks_and_has_its_own_duration() {
    bootConnected();
    w->command(R "/message/set", "{\"text\":\"DOOR\",\"blink\":true,\"duration\":30}");
    TEST_ASSERT_EQUAL_STRING("DOOR", w->last(R "/message/state").c_str());
    TEST_ASSERT_TRUE(darkAt(300));
    w->run(29000);
    TEST_ASSERT_TRUE(w->device->marquee.active());
    w->run(1000);
    TEST_ASSERT_FALSE(w->device->marquee.active());
    // Neither is remembered.
    TEST_ASSERT_EQUAL(15, w->device->settings.get().messageDurationS);
    w->command(R "/message/set", "HI");
    TEST_ASSERT_FALSE(darkAt(300));
}

void test_json_message_sets_number_and_speed_of_the_blinks() {
    bootConnected();
    w->command(R "/message/set", "{\"text\":\"DOOR\",\"blink\":2,\"interval\":2000}");
    TEST_ASSERT_FALSE(darkAt(500));
    TEST_ASSERT_TRUE(darkAt(1000));
    TEST_ASSERT_TRUE(darkAt(2000));
    TEST_ASSERT_FALSE(darkAt(1000));  // 4.5 s: both are over
}

void test_the_longest_json_message_arrives() {
    bootConnected();
    const std::string text(128, 'x');
    w->command(R "/message/set", "{\"text\": \"" + text + "\", \"blink\": 100, \"interval\": 5000, \"duration\": 3600}");
    TEST_ASSERT_EQUAL_STRING(text.c_str(), w->last(R "/message/state").c_str());
}

void test_json_with_an_empty_text_clears() {
    bootConnected();
    w->command(R "/message/set", "HELLO");
    w->command(R "/message/set", "{\"text\":\"\"}");
    TEST_ASSERT_FALSE(w->device->marquee.active());
    TEST_ASSERT_EQUAL_STRING("", w->last(R "/message/state").c_str());
}

void test_what_is_not_valid_json_is_shown_as_text() {
    bootConnected();
    const char* plain[] = {"{HI}", "{\"text\":\"A\"", "{\"text\":\"A\",\"duration\":0}", "{\"blink\":true}"};
    for (const char* payload : plain) {
        w->command(R "/message/set", payload);
        TEST_ASSERT_TRUE(w->device->marquee.active());
        TEST_ASSERT_EQUAL_STRING(payload, w->last(R "/message/state").c_str());
        TEST_ASSERT_FALSE(darkAt(300));
    }
}

void test_local_changes_are_published() {
    bootConnected();
    w->device->settings.setBrightness(30);
    w->run(10);
    TEST_ASSERT_EQUAL_STRING("30", w->last(R "/brightness/state").c_str());
    TEST_ASSERT_TRUE(w->device->app.showMessage("HELLO", w->clock.ms));
    w->run(10);
    TEST_ASSERT_EQUAL_STRING("HELLO", w->last(R "/message/state").c_str());
    TEST_ASSERT_FALSE(w->device->app.showMessage("", w->clock.ms));
}

void test_settings_survive_a_power_cut() {
    bootConnected();
    w->command(R "/brightness/set", "40");
    w->run(3000);
    w->broker.disconnect(w->broker.sessionOf(R), false);
    TEST_ASSERT_EQUAL_STRING("offline", w->broker.retained(R "/availability")->c_str());
    w->boot();
    w->run(100);
    TEST_ASSERT_EQUAL_STRING("40", w->broker.retained(R "/brightness/state")->c_str());
    TEST_ASSERT_EQUAL(1, w->flash.writeCount);
}

void test_a_command_sent_while_off_is_lost() {
    w->broker.publishFrom(R "/brightness/set", "10");
    w->boot();
    w->run(1000);
    TEST_ASSERT_EQUAL(100, w->device->settings.get().brightness);
}

void test_state_document_follows_the_heartbeat_only() {
    bootConnected();
    w->run(10000);
    TEST_ASSERT_EQUAL(1, w->broker.count(R "/state"));
    w->run(299000);
    TEST_ASSERT_EQUAL(1, w->broker.count(R "/state"));
    w->run(2000);
    TEST_ASSERT_EQUAL(2, w->broker.count(R "/state"));
    w->rssi = -90;  // a weaker signal alone never publishes
    w->run(1000);
    TEST_ASSERT_EQUAL(2, w->broker.count(R "/state"));
    w->run(300000);
    TEST_ASSERT_EQUAL(3, w->broker.count(R "/state"));
    TEST_ASSERT_TRUE(w->last(R "/state").find("\"rssi\":-90") != std::string::npos);
}

void test_uptime_continues_past_millis_rollover() {
    bootConnected();
    w->uptimeOverride = 4294968;  // more seconds than millis() can hold
    w->run(10100);
    TEST_ASSERT_TRUE(w->last(R "/state").find("\"uptime\":4294968") != std::string::npos);
}

void test_home_assistant_online_rearms_the_state_document() {
    bootConnected();
    w->run(20000);
    w->broker.clearLog();
    w->broker.publishFrom("homeassistant/status", "online");
    w->run(3000);
    TEST_ASSERT_EQUAL(0, w->broker.count(R "/state"));
    w->run(500);
    TEST_ASSERT_EQUAL(1, w->broker.count(R "/state"));
    TEST_ASSERT_EQUAL(0, w->broker.count(DISCOVERY));
}

void test_broker_down_from_boot_backs_off() {
    w->broker.up = false;
    w->boot();
    const uint32_t at[] = {0, 5000, 15000, 35000, 75000, 135000, 195000};
    uint32_t elapsed = 0;
    int attempts = 0;
    for (uint32_t t : at) {
        if (t > 0) {
            w->run(t - 500 - elapsed);
            TEST_ASSERT_EQUAL(attempts, w->connects());
            elapsed = t - 500;
        }
        w->run(1000);
        elapsed += 1000;
        TEST_ASSERT_EQUAL(++attempts, w->connects());
    }
}

void test_broker_that_never_answers_is_abandoned_after_5_s() {
    w->boot();
    w->device->client.hangConnect = true;
    w->run(9900);
    TEST_ASSERT_EQUAL(1, w->connects());
    TEST_ASSERT_TRUE(w->device->client.disconnected());
    w->run(300);
    TEST_ASSERT_EQUAL(2, w->connects());
    w->run(14600);  // 24.8 s: abandoned at 15 s, pause 10 s
    TEST_ASSERT_EQUAL(2, w->connects());
    w->run(500);
    TEST_ASSERT_EQUAL(3, w->connects());
}

void test_everything_local_works_without_the_broker() {
    w->broker.up = false;
    w->boot();
    w->run(100);
    TEST_ASSERT_TRUE(w->device->app.showMessage("LOCAL", w->clock.ms));
    w->device->settings.setBrightness(55);
    w->run(4000);
    TEST_ASSERT_EQUAL(1, w->flash.writeCount);
    w->broker.up = true;
    w->run(5000);
    TEST_ASSERT_EQUAL_STRING("55", w->broker.retained(R "/brightness/state")->c_str());
    TEST_ASSERT_EQUAL_STRING("LOCAL", w->broker.retained(R "/message/state")->c_str());
}

void test_broker_restart_is_recovered() {
    bootConnected();
    w->run(20000);
    w->broker.restart(false);
    w->broker.clearLog();
    w->run(5100);
    TEST_ASSERT_EQUAL(1, w->broker.count(DISCOVERY));
    TEST_ASSERT_EQUAL_STRING("online", w->broker.retained(R "/availability")->c_str());
    assertControls({"100", "ON", "", "300", "15"});
    w->run(10000);
    TEST_ASSERT_EQUAL(1, w->broker.count(R "/state"));
}

void test_silently_lost_broker_is_recovered() {
    bootConnected();
    w->device->client.silent = true;
    w->run(100);
    TEST_ASSERT_FALSE(w->device->link.connected());
    w->device->client.silent = false;
    w->run(5100);
    TEST_ASSERT_TRUE(w->device->link.connected());
}

void test_discovery_cut_off_never_announces_online() {
    w->boot();
    w->device->client.dropAfterPayloadBytes = 20;
    w->run(100);
    TEST_ASSERT_NULL(w->broker.retained(DISCOVERY));
    TEST_ASSERT_FALSE(w->broker.has(R "/availability", "online"));
    w->run(5100);
    TEST_ASSERT_NOT_NULL(w->broker.retained(DISCOVERY));
    TEST_ASSERT_EQUAL_STRING("online", w->broker.retained(R "/availability")->c_str());
}

void test_no_attempts_while_wifi_is_down() {
    w->networkUp = false;
    w->boot();
    w->run(60000);
    TEST_ASSERT_EQUAL(0, w->connects());
    w->networkUp = true;
    w->run(10);
    TEST_ASSERT_EQUAL(1, w->connects());
}

void test_failed_control_publish_is_retried() {
    bootConnected();
    w->device->client.failPublishes = 1;
    w->device->settings.setBrightness(20);
    w->run(20);
    TEST_ASSERT_EQUAL_STRING("20", w->last(R "/brightness/state").c_str());
}

void test_command_burst_overflows_the_inbox_without_harm() {
    bootConnected();
    w->device->client.deliveriesPerLoop = 6;
    for (int i = 1; i <= 6; ++i) w->broker.publishFrom(R "/brightness/set", std::to_string(i));
    w->run(200);
    TEST_ASSERT_EQUAL(4, w->device->settings.get().brightness);
    TEST_ASSERT_EQUAL_UINT32(2, w->device->link.droppedCommands());
    TEST_ASSERT_TRUE(w->device->link.connected());
}

void test_prepare_for_restart_saves_and_goes_offline() {
    bootConnected();
    w->command(R "/brightness/set", "33");
    w->run(1000);
    w->device->app.prepareForRestart();
    TEST_ASSERT_EQUAL(1, w->flash.writeCount);
    for (int i = 0; i < 5; ++i) w->device->port.loop();
    TEST_ASSERT_EQUAL_STRING("offline", w->broker.retained(R "/availability")->c_str());
    TEST_ASSERT_EQUAL(1, w->broker.count(R "/availability"));  // ours, not the will
    TEST_ASSERT_TRUE(w->device->client.disconnected());
}

void test_update_that_fails_reconnects() {
    bootConnected();
    w->device->app.prepareForRestart();
    w->run(100);
    w->device->link.resume();
    w->run(100);
    TEST_ASSERT_TRUE(w->device->link.connected());
}

void test_whole_sequence_across_millis_rollover() {
    w->clock.set(0xFFFFF000u);
    w->boot();
    w->run(100);
    TEST_ASSERT_EQUAL(12, w->broker.log.size());
    w->run(10100);
    TEST_ASSERT_EQUAL(1, w->broker.count(R "/state"));
    w->run(300100);
    TEST_ASSERT_EQUAL(2, w->broker.count(R "/state"));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_boot_sequence_on_the_broker);
    RUN_TEST(test_stored_settings_are_published_at_power_up);
    RUN_TEST(test_stale_retained_commands_are_never_applied);
    RUN_TEST(test_brightness_command);
    RUN_TEST(test_rejected_commands_republish_the_current_state);
    RUN_TEST(test_switch_payloads_are_exact);
    RUN_TEST(test_interval_and_duration_bounds);
    RUN_TEST(test_message_is_shown_and_its_state_follows);
    RUN_TEST(test_empty_message_stops_and_clears_the_state);
    RUN_TEST(test_message_replaced_by_the_clock_itself_clears_the_state);
    RUN_TEST(test_bad_messages_are_rejected);
    RUN_TEST(test_plain_text_uses_the_stored_duration_and_does_not_blink);
    RUN_TEST(test_json_message_blinks_and_has_its_own_duration);
    RUN_TEST(test_json_message_sets_number_and_speed_of_the_blinks);
    RUN_TEST(test_the_longest_json_message_arrives);
    RUN_TEST(test_json_with_an_empty_text_clears);
    RUN_TEST(test_what_is_not_valid_json_is_shown_as_text);
    RUN_TEST(test_local_changes_are_published);
    RUN_TEST(test_settings_survive_a_power_cut);
    RUN_TEST(test_a_command_sent_while_off_is_lost);
    RUN_TEST(test_state_document_follows_the_heartbeat_only);
    RUN_TEST(test_uptime_continues_past_millis_rollover);
    RUN_TEST(test_home_assistant_online_rearms_the_state_document);
    RUN_TEST(test_broker_down_from_boot_backs_off);
    RUN_TEST(test_broker_that_never_answers_is_abandoned_after_5_s);
    RUN_TEST(test_everything_local_works_without_the_broker);
    RUN_TEST(test_broker_restart_is_recovered);
    RUN_TEST(test_silently_lost_broker_is_recovered);
    RUN_TEST(test_discovery_cut_off_never_announces_online);
    RUN_TEST(test_no_attempts_while_wifi_is_down);
    RUN_TEST(test_failed_control_publish_is_retried);
    RUN_TEST(test_command_burst_overflows_the_inbox_without_harm);
    RUN_TEST(test_prepare_for_restart_saves_and_goes_offline);
    RUN_TEST(test_update_that_fails_reconnects);
    RUN_TEST(test_whole_sequence_across_millis_rollover);
    w.reset();
    return UNITY_END();
}
