// The discovery payload: golden file, topics, serial slot, kept entity ids.

#include <string.h>

#include <unity.h>

#include <ha_discovery.h>
#include <hakit/testing/golden.h>

void setUp() {}
void tearDown() {}

void test_discovery_matches_golden() {
    TEST_ASSERT_TRUE(hakit::testing::matchesGolden("contract/discovery.json", kDiscoveryPayload,
                                                   sizeof(kDiscoveryPayload) - 1));
}

void test_topics() {
    TEST_ASSERT_EQUAL_STRING("homeassistant/device/nixie_clock_iv18/config", HA_TOPIC_DISCOVERY);
    TEST_ASSERT_EQUAL_STRING("nixie-clock-iv18/state", HA_TOPIC_STATE);
    TEST_ASSERT_EQUAL_STRING("nixie-clock-iv18/availability", HA_TOPIC_AVAILABILITY);
    TEST_ASSERT_EQUAL_STRING("nixie-clock-iv18/+/set", HA_SUB_COMMANDS);
    TEST_ASSERT_EQUAL_STRING("nixie-clock-iv18/scroll_interval/set", HA_TOPIC_SET(scroll_interval));
    TEST_ASSERT_EQUAL_STRING("nixie-clock-iv18/message/state", HA_TOPIC_CONTROL_STATE(message));
}

void test_payload_fits_and_has_a_serial_slot() {
    auto s = hakit::makeDiscoverySource(HA_TOPIC_DISCOVERY, kDiscoveryPayload,
                                        sizeof(kDiscoveryPayload) - 1, "0123456789ab");
    TEST_ASSERT_TRUE(s.serialOffset != hakit::kNoSerial);
    TEST_ASSERT_LESS_THAN(4096, s.length);
}

void test_old_entity_ids_are_kept() {
    const char* wanted[] = {
        "\"def_ent_id\":\"number.iv18_clock_brightness\"",
        "\"def_ent_id\":\"switch.iv18_clock_animations\"",
        "\"def_ent_id\":\"text.iv18_clock_display_text\"",
        "\"def_ent_id\":\"number.iv18_clock_scroll_interval\"",
        "\"def_ent_id\":\"number.iv18_clock_message_duration\"",
        "\"def_ent_id\":\"sensor.nixie_clock_iv18_uptime\"",
        "\"uniq_id\":\"nixie_clock_iv18_brightness\"",
        // Both message entities write to the one command topic of the message
        "\"def_ent_id\":\"notify.iv18_clock_message\",\"cmd_t\":\"nixie-clock-iv18/message/set\"",
    };
    for (const char* text : wanted) {
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(kDiscoveryPayload, text), text);
    }
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_discovery_matches_golden);
    RUN_TEST(test_topics);
    RUN_TEST(test_payload_fits_and_has_a_serial_slot);
    RUN_TEST(test_old_entity_ids_are_kept);
    return UNITY_END();
}
