// The settings on the device: defaults, validation, one write per burst, a write budget,
// torn writes.

#include <stddef.h>
#include <string.h>

#include <unity.h>

#include <SettingsStore.h>
#include <hakit/testing/fake_clock.h>
#include <hakit/testing/fake_storage.h>

using hakit::LoadResult;
using hakit::testing::FakeClock;
using hakit::testing::FakeFlash;
using iv18::ClockSettings;
using iv18::SettingsStore;

namespace {

FakeFlash flash;
FakeClock fakeClock;
SettingsStore* store = nullptr;

ClockSettings defaults() { return iv18::makeSettings(100, true, 300, 15); }

void boot() {
    delete store;
    store = new SettingsStore(flash, defaults());
    store->begin();
}

// Advances the clock in 1 ms steps at the end so that a deadline is hit exactly.
void run(uint32_t ms) {
    store->loop(fakeClock.ms);
    while (ms > 0) {
        const uint32_t step = ms > 100 ? 100 : ms;
        fakeClock.advance(step);
        ms -= step;
        store->loop(fakeClock.ms);
    }
}

void seed(const ClockSettings& s, uint16_t version = iv18::kSettingsVersion) {
    TEST_ASSERT_TRUE(hakit::saveBlob(flash, iv18::kSettingsMagic, version, s));
    flash.writeCount = 0;
}

}  // namespace

void setUp() {
    delete store;
    store = nullptr;
    flash = FakeFlash();
    fakeClock = FakeClock();
}
void tearDown() {}

void test_erased_flash_gives_defaults_and_writes_nothing() {
    SettingsStore s(flash, defaults());
    TEST_ASSERT_TRUE(s.begin() == LoadResult::Empty);
    const ClockSettings d = defaults();
    TEST_ASSERT_EQUAL_MEMORY(&d, &s.get(), sizeof d);
    s.loop(0);
    s.loop(100000);
    TEST_ASSERT_EQUAL(0, flash.writeCount);
}

void test_corrupt_slots_give_defaults_and_write_nothing() {
    seed(iv18::makeSettings(40, true, 300, 15));
    ClockSettings other = iv18::makeSettings(50, true, 300, 15);
    TEST_ASSERT_TRUE(hakit::saveBlob(flash, iv18::kSettingsMagic, iv18::kSettingsVersion, other));
    flash.writeCount = 0;
    flash.corrupt(0, 20);
    flash.corrupt(1, 20);
    SettingsStore s(flash, defaults());
    TEST_ASSERT_TRUE(s.begin() == LoadResult::Corrupt);
    TEST_ASSERT_EQUAL(100, s.get().brightness);
    s.loop(100000);
    TEST_ASSERT_EQUAL(0, flash.writeCount);
}

void test_other_version_gives_defaults() {
    seed(iv18::makeSettings(40, true, 300, 15), 2);
    SettingsStore s(flash, defaults());
    TEST_ASSERT_TRUE(s.begin() == LoadResult::VersionMismatch);
    TEST_ASSERT_EQUAL(100, s.get().brightness);
}

void test_round_trip_survives_a_reset() {
    boot();
    TEST_ASSERT_TRUE(store->setBrightness(40));
    store->setAnimations(false);
    TEST_ASSERT_TRUE(store->setScrollIntervalMs(500));
    TEST_ASSERT_TRUE(store->setMessageDurationS(60));
    run(3000);
    boot();
    TEST_ASSERT_EQUAL(40, store->get().brightness);
    TEST_ASSERT_EQUAL(0, store->get().animations);
    TEST_ASSERT_EQUAL(0, store->get().legacyBlink);
    TEST_ASSERT_EQUAL(500, store->get().scrollIntervalMs);
    TEST_ASSERT_EQUAL(60, store->get().messageDurationS);
}

void test_fifty_changes_cost_one_write() {
    boot();
    for (int i = 1; i <= 50; ++i) {
        store->setBrightness(i);
        run(i < 50 ? 50 : 0);
    }
    run(2999);
    TEST_ASSERT_EQUAL(0, flash.writeCount);
    run(1);
    TEST_ASSERT_EQUAL(1, flash.writeCount);
    boot();
    TEST_ASSERT_EQUAL(50, store->get().brightness);
}

void test_same_value_is_not_a_change() {
    boot();
    TEST_ASSERT_TRUE(store->setBrightness(100));
    store->setAnimations(true);
    TEST_ASSERT_EQUAL_UINT32(0, store->revision());
    TEST_ASSERT_FALSE(store->dirty());
}

void test_back_to_the_saved_value_writes_nothing() {
    boot();
    store->setBrightness(40);
    run(1000);
    store->setBrightness(100);
    run(10000);
    TEST_ASSERT_EQUAL(0, flash.writeCount);
    TEST_ASSERT_FALSE(store->dirty());
}

void test_out_of_range_is_rejected_not_clamped() {
    boot();
    TEST_ASSERT_FALSE(store->setBrightness(101));
    TEST_ASSERT_FALSE(store->setBrightness(-1));
    TEST_ASSERT_FALSE(store->setScrollIntervalMs(49));
    TEST_ASSERT_FALSE(store->setScrollIntervalMs(5001));
    TEST_ASSERT_FALSE(store->setMessageDurationS(0));
    TEST_ASSERT_FALSE(store->setMessageDurationS(3601));
    TEST_ASSERT_EQUAL_UINT32(0, store->revision());
    TEST_ASSERT_EQUAL(100, store->get().brightness);
    TEST_ASSERT_TRUE(store->setBrightness(0));
    TEST_ASSERT_TRUE(store->setBrightness(100));
    TEST_ASSERT_TRUE(store->setScrollIntervalMs(50));
    TEST_ASSERT_TRUE(store->setScrollIntervalMs(5000));
    TEST_ASSERT_TRUE(store->setMessageDurationS(1));
    TEST_ASSERT_TRUE(store->setMessageDurationS(3600));
}

void test_revision_counts_accepted_changes_only() {
    boot();
    store->setBrightness(40);
    store->setBrightness(40);
    store->setBrightness(101);
    store->setAnimations(false);
    TEST_ASSERT_EQUAL_UINT32(2, store->revision());
}

void test_budget_eight_saves_then_one_per_hour() {
    boot();
    for (int i = 0; i < 9; ++i) {                  // changes at t = 0, 10 s, ... 80 s
        store->setBrightness(i + 1);
        run(10000);
    }
    TEST_ASSERT_EQUAL(8, flash.writeCount);
    run(3602999 - fakeClock.ms);
    TEST_ASSERT_EQUAL(8, flash.writeCount);
    run(1);
    TEST_ASSERT_EQUAL(9, flash.writeCount);
}

void test_latest_value_is_saved_when_a_token_returns() {
    boot();
    for (int i = 0; i < 10; ++i) {
        store->setBrightness(i + 1);
        run(10000);
    }
    TEST_ASSERT_EQUAL(8, flash.writeCount);
    run(3600000);
    TEST_ASSERT_EQUAL(9, flash.writeCount);
    boot();
    TEST_ASSERT_EQUAL(10, store->get().brightness);
}

void test_flush_saves_at_once_and_ignores_the_budget() {
    boot();
    for (int i = 0; i < 8; ++i) {
        store->setBrightness(i + 1);
        run(10000);
    }
    store->setBrightness(60);
    TEST_ASSERT_TRUE(store->flush());
    TEST_ASSERT_EQUAL(9, flash.writeCount);
    TEST_ASSERT_FALSE(store->dirty());
}

void test_flush_with_nothing_dirty_writes_nothing() {
    boot();
    TEST_ASSERT_TRUE(store->flush());
    TEST_ASSERT_EQUAL(0, flash.writeCount);
}

void test_failed_write_stays_dirty_and_is_retried() {
    boot();
    flash.failWrites = true;
    store->setBrightness(40);
    run(3000);
    TEST_ASSERT_TRUE(store->dirty());
    TEST_ASSERT_FALSE(store->flush());
    flash.failWrites = false;
    run(3000);
    TEST_ASSERT_FALSE(store->dirty());
    boot();
    TEST_ASSERT_EQUAL(40, store->get().brightness);
}

void test_torn_write_keeps_the_previous_settings() {
    boot();
    store->setBrightness(40);
    run(3000);
    flash.tearNextWriteAfter = 9;
    store->setBrightness(60);
    run(3000);
    boot();
    TEST_ASSERT_EQUAL(40, store->get().brightness);
}

void test_out_of_range_field_in_a_valid_blob_falls_back_alone() {
    ClockSettings bad = iv18::makeSettings(40, true, 700, 15);
    bad.brightness = 200;
    seed(bad);
    boot();
    TEST_ASSERT_EQUAL(100, store->get().brightness);
    TEST_ASSERT_EQUAL(700, store->get().scrollIntervalMs);
    run(10000);
    TEST_ASSERT_EQUAL(0, flash.writeCount);
}

// A blob written by the layout of the web-page era carries a time zone. The zone is a build
// setting now: the stored one is ignored, every other field is kept.
ClockSettings blobWithZone(const char* zone) {
    ClockSettings s = iv18::makeSettings(40, false, 500, 60);
    s.legacyBlink = 1;
    strncpy(s.legacyTimezone, zone, sizeof s.legacyTimezone - 1);
    return s;
}

void test_layout_is_the_stored_format() {
    static_assert(sizeof(ClockSettings) == 56, "the stored size");
    TEST_ASSERT_EQUAL(8, offsetof(ClockSettings, legacyTimezone));
    TEST_ASSERT_EQUAL_UINT32(0x49563138, iv18::kSettingsMagic);
    TEST_ASSERT_EQUAL_UINT16(1, iv18::kSettingsVersion);
}

void test_stored_settings_survive_and_the_stored_zone_is_ignored() {
    seed(blobWithZone("CET-1CEST,M3.5.0,M10.5.0/3"));
    boot();
    TEST_ASSERT_EQUAL(40, store->get().brightness);
    TEST_ASSERT_EQUAL(0, store->get().animations);
    TEST_ASSERT_EQUAL(0, store->get().legacyBlink);
    TEST_ASSERT_EQUAL(500, store->get().scrollIntervalMs);
    TEST_ASSERT_EQUAL(60, store->get().messageDurationS);
    TEST_ASSERT_EQUAL_STRING("", store->get().legacyTimezone);
    TEST_ASSERT_FALSE(store->dirty());
    run(100000);
    TEST_ASSERT_EQUAL(0, flash.writeCount);  // nothing is rewritten because of the zone
}

void test_next_save_drops_the_stored_zone_and_keeps_the_rest() {
    seed(blobWithZone("EST5EDT,M3.2.0,M11.1.0"));
    boot();
    TEST_ASSERT_TRUE(store->setBrightness(70));
    run(3000);
    TEST_ASSERT_EQUAL(1, flash.writeCount);
    ClockSettings stored;
    TEST_ASSERT_TRUE(hakit::loadBlob(flash, iv18::kSettingsMagic, iv18::kSettingsVersion, stored) ==
                     LoadResult::Ok);
    TEST_ASSERT_EQUAL(70, stored.brightness);
    TEST_ASSERT_EQUAL(500, stored.scrollIntervalMs);
    TEST_ASSERT_EQUAL(0, stored.legacyBlink);
    TEST_ASSERT_EQUAL_STRING("", stored.legacyTimezone);
}

void test_garbage_in_the_zone_field_changes_nothing_else() {
    ClockSettings bad = iv18::makeSettings(40, true, 300, 15);
    memset(bad.legacyTimezone, 'A', sizeof bad.legacyTimezone);
    seed(bad);
    boot();
    TEST_ASSERT_EQUAL_STRING("", store->get().legacyTimezone);
    TEST_ASSERT_EQUAL(40, store->get().brightness);
}

// The bytes the present firmware stores, written out by hand (slot header, then the 56-byte payload):
// brightness 40, animations 0, blink 1, reserved 0, scroll interval 700 (0x02BC), duration 90
// (0x005A), then the old zone field with "CET-1CEST,M3.5.0,M10.5.0/3". Every field has its own
// value, so two fields that swap places in the struct are noticed. The other tests build their
// blobs from the struct and cannot see that.
const uint8_t kStoredBlob[16 + 56] = {
    0x38, 0x31, 0x56, 0x49, 0x01, 0x00, 0x38, 0x00,
    0x01, 0x00, 0x00, 0x00, 0x78, 0x33, 0x28, 0x96,
    0x28, 0x00, 0x01, 0x00, 0xBC, 0x02, 0x5A, 0x00,
    0x43, 0x45, 0x54, 0x2D, 0x31, 0x43, 0x45, 0x53,
    0x54, 0x2C, 0x4D, 0x33, 0x2E, 0x35, 0x2E, 0x30,
    0x2C, 0x4D, 0x31, 0x30, 0x2E, 0x35, 0x2E, 0x30,
    0x2F, 0x33, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

void test_stored_blob_as_the_present_firmware_writes_it() {
    memcpy(flash.raw(0).data(), kStoredBlob, sizeof kStoredBlob);
    boot();
    TEST_ASSERT_EQUAL(40, store->get().brightness);
    TEST_ASSERT_EQUAL(0, store->get().animations);
    TEST_ASSERT_EQUAL(0, store->get().legacyBlink);
    TEST_ASSERT_EQUAL(700, store->get().scrollIntervalMs);
    TEST_ASSERT_EQUAL(90, store->get().messageDurationS);
    TEST_ASSERT_EQUAL_STRING("", store->get().legacyTimezone);
    TEST_ASSERT_FALSE(store->dirty());

    // What is written back has the same byte layout, with the blink flag and the zone field zeroed.
    TEST_ASSERT_TRUE(store->setBrightness(41));
    run(3000);
    TEST_ASSERT_EQUAL(1, flash.writeCount);
    const uint8_t* payload = flash.raw(1).data() + 16;
    const uint8_t expected[8] = {41, 0, 0, 0, 0xBC, 0x02, 0x5A, 0x00};
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, payload, sizeof expected);
    for (size_t i = 8; i < 56; ++i) TEST_ASSERT_EQUAL_UINT8(0, payload[i]);
}

void test_settle_and_refill_across_rollover() {
    fakeClock.set(0xFFFFF000u);
    boot();
    for (int i = 0; i < 9; ++i) {
        store->setBrightness(i + 1);
        run(10000);
    }
    TEST_ASSERT_EQUAL(8, flash.writeCount);
    run(3600000);
    TEST_ASSERT_EQUAL(9, flash.writeCount);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_erased_flash_gives_defaults_and_writes_nothing);
    RUN_TEST(test_corrupt_slots_give_defaults_and_write_nothing);
    RUN_TEST(test_other_version_gives_defaults);
    RUN_TEST(test_round_trip_survives_a_reset);
    RUN_TEST(test_fifty_changes_cost_one_write);
    RUN_TEST(test_same_value_is_not_a_change);
    RUN_TEST(test_back_to_the_saved_value_writes_nothing);
    RUN_TEST(test_out_of_range_is_rejected_not_clamped);
    RUN_TEST(test_revision_counts_accepted_changes_only);
    RUN_TEST(test_budget_eight_saves_then_one_per_hour);
    RUN_TEST(test_latest_value_is_saved_when_a_token_returns);
    RUN_TEST(test_flush_saves_at_once_and_ignores_the_budget);
    RUN_TEST(test_flush_with_nothing_dirty_writes_nothing);
    RUN_TEST(test_failed_write_stays_dirty_and_is_retried);
    RUN_TEST(test_torn_write_keeps_the_previous_settings);
    RUN_TEST(test_out_of_range_field_in_a_valid_blob_falls_back_alone);
    RUN_TEST(test_layout_is_the_stored_format);
    RUN_TEST(test_stored_settings_survive_and_the_stored_zone_is_ignored);
    RUN_TEST(test_next_save_drops_the_stored_zone_and_keeps_the_rest);
    RUN_TEST(test_garbage_in_the_zone_field_changes_nothing_else);
    RUN_TEST(test_stored_blob_as_the_present_firmware_writes_it);
    RUN_TEST(test_settle_and_refill_across_rollover);
    delete store;
    return UNITY_END();
}
