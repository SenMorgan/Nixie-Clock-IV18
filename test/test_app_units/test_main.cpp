#include <unity.h>

#include <LoopWatch.h>

void setUp() {}
void tearDown() {}

void test_loop_watch_reports_the_longest_gap() {
    iv18::LoopWatch watch;
    const uint32_t at[] = {0, 10, 20, 270, 280};
    for (uint32_t t : at) watch.tick(t);
    TEST_ASSERT_EQUAL_UINT32(250, watch.takeMaxGapMs());
}

void test_loop_watch_take_resets_but_keeps_the_last_tick() {
    iv18::LoopWatch watch;
    watch.tick(0);
    watch.tick(40);
    watch.takeMaxGapMs();
    TEST_ASSERT_EQUAL_UINT32(0, watch.takeMaxGapMs());
    watch.tick(47);
    TEST_ASSERT_EQUAL_UINT32(7, watch.takeMaxGapMs());
}

void test_loop_watch_across_rollover() {
    iv18::LoopWatch watch;
    watch.tick(0xFFFFFFF0u);
    watch.tick(0x10u);
    TEST_ASSERT_EQUAL_UINT32(32, watch.takeMaxGapMs());
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_loop_watch_reports_the_longest_gap);
    RUN_TEST(test_loop_watch_take_resets_but_keeps_the_last_tick);
    RUN_TEST(test_loop_watch_across_rollover);
    return UNITY_END();
}
