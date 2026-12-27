// A message is plain text, or a JSON object with "text" and optionally "blink" and "duration".
// Whatever is not such an object is shown as it came, so parse() has to refuse it as a whole.

#include <string.h>

#include <string>

#include <unity.h>

#include <MessageRequest.h>

using iv18::MessageRequest;

namespace {

MessageRequest out;

bool parse(const std::string& payload) {
    out = MessageRequest();
    return iv18::parseMessageRequest(payload.data(), payload.size(), out);
}

}  // namespace

void setUp() {}
void tearDown() {}

void test_text_alone_uses_the_defaults() {
    TEST_ASSERT_TRUE(parse("{\"text\":\"HELLO\"}"));
    TEST_ASSERT_EQUAL_STRING("HELLO", out.text);
    TEST_ASSERT_EQUAL(0, out.blinks);
    TEST_ASSERT_EQUAL(500, out.blinkMs);
    TEST_ASSERT_EQUAL_UINT32(0, out.durationS);
}

void test_all_fields_in_any_order_with_white_space() {
    TEST_ASSERT_TRUE(parse("{\n \"duration\" : 60 ,\t\"blink\": true, \"text\" : \"DOOR OPEN\" }\r\n"));
    TEST_ASSERT_EQUAL_STRING("DOOR OPEN", out.text);
    TEST_ASSERT_EQUAL(3, out.blinks);
    TEST_ASSERT_EQUAL_UINT32(60, out.durationS);
    TEST_ASSERT_TRUE(parse("{\"text\":\"A\",\"blink\":false,\"duration\":3600}"));
    TEST_ASSERT_EQUAL(0, out.blinks);
    TEST_ASSERT_EQUAL_UINT32(3600, out.durationS);
}

void test_number_and_speed_of_the_blinks() {
    TEST_ASSERT_TRUE(parse("{\"text\":\"A\",\"blink\":10,\"interval\":300}"));
    TEST_ASSERT_EQUAL(10, out.blinks);
    TEST_ASSERT_EQUAL(300, out.blinkMs);
    TEST_ASSERT_TRUE(parse("{\"text\":\"A\",\"blink\":0}"));
    TEST_ASSERT_EQUAL(0, out.blinks);
    TEST_ASSERT_TRUE(parse("{\"text\":\"A\",\"blink\":100,\"interval\":5000}"));
    TEST_ASSERT_TRUE(parse("{\"text\":\"A\",\"blink\":1,\"interval\":100}"));
    TEST_ASSERT_FALSE(parse("{\"text\":\"A\",\"blink\":101}"));
    TEST_ASSERT_FALSE(parse("{\"text\":\"A\",\"blink\":-1}"));
    TEST_ASSERT_FALSE(parse("{\"text\":\"A\",\"blink\":2.5}"));
    TEST_ASSERT_FALSE(parse("{\"text\":\"A\",\"blink\":05}"));
    TEST_ASSERT_FALSE(parse("{\"text\":\"A\",\"interval\":99}"));
    TEST_ASSERT_FALSE(parse("{\"text\":\"A\",\"interval\":5001}"));
    TEST_ASSERT_FALSE(parse("{\"text\":\"A\",\"interval\":true}"));
}

void test_escapes() {
    TEST_ASSERT_TRUE(parse("{\"text\":\"A \\\"B\\\" \\\\ \\/ \\u0041\\u007e\"}"));
    TEST_ASSERT_EQUAL_STRING("A \"B\" \\ / A~", out.text);
}

void test_empty_text_is_a_request_too() {
    TEST_ASSERT_TRUE(parse("{\"text\":\"\"}"));
    TEST_ASSERT_EQUAL_STRING("", out.text);
}

void test_unknown_fields_are_skipped() {
    TEST_ASSERT_TRUE(parse("{\"color\":\"red\",\"n\":-1.5e3,\"z\":null,\"b\":false,\"text\":\"A\"}"));
    TEST_ASSERT_EQUAL_STRING("A", out.text);
}

void test_the_longest_text() {
    TEST_ASSERT_TRUE(parse("{\"text\":\"" + std::string(128, 'x') + "\",\"blink\":true,\"duration\":3600}"));
    TEST_ASSERT_EQUAL(128, strlen(out.text));
    TEST_ASSERT_FALSE(parse("{\"text\":\"" + std::string(129, 'x') + "\"}"));
}

void test_everything_else_is_refused() {
    const char* bad[] = {
        "", " ", " {\"text\":\"A\"}", "HELLO", "{", "}", "{}", "[]", "\"A\"", "null", "{HI}",
        "{\"text\"}", "{\"text\":}", "{\"text\":\"A\"", "{\"text\":\"A}", "{\"text\":\"A\",}",
        "{\"text\":\"A\"}x", "{\"text\":\"A\"}{}", "{,\"text\":\"A\"}", "{\"text\":\"A\" \"blink\":true}",
        "{'text':'A'}", "{text:\"A\"}", "{\"blink\":true}", "{\"Text\":\"A\"}",
        "{\"text\":5}", "{\"text\":null}", "{\"text\":true}",
        "{\"text\":\"A\",\"blink\":\"true\"}",
        "{\"text\":\"A\",\"blink\":True}", "{\"text\":\"A\",\"blink\":truex}",
        "{\"text\":\"A\",\"duration\":0}", "{\"text\":\"A\",\"duration\":3601}",
        "{\"text\":\"A\",\"duration\":-5}", "{\"text\":\"A\",\"duration\":1.5}",
        "{\"text\":\"A\",\"duration\":\"60\"}", "{\"text\":\"A\",\"duration\":060}",
        "{\"text\":\"A\",\"duration\":4294967297}", "{\"text\":\"A\",\"duration\":}",
        "{\"text\":\"\\x41\"}", "{\"text\":\"\\u00\"}", "{\"text\":\"\\u041f\"}", "{\"text\":\"\\u0000\"}",
        "{\"text\":\"\\n\"}", "{\"text\":\"A\nB\"}", "{\"text\":\"\xd0\x9f\"}", "{\"text\":\"\\",
        "{\"text\":\"A\",\"x\":{}}", "{\"text\":\"A\",\"x\":[1]}", "{\"text\":\"A\",\"x\":-}",
    };
    for (const char* payload : bad) TEST_ASSERT_FALSE_MESSAGE(parse(payload), payload);
    TEST_ASSERT_FALSE(parse(std::string("{\"text\":\"A\0B\"}", 14)));
}

// Every beginning of a valid request is refused, and nothing is read behind its end.
void test_a_request_cut_short_is_refused() {
    const std::string whole = "{\"text\":\"A\\u0041\",\"blink\":true,\"duration\":60}";
    for (size_t n = 0; n < whole.size(); ++n) {
        char* exact = new char[n + 1];
        memcpy(exact, whole.data(), n);
        exact[n] = '}';
        MessageRequest r;
        TEST_ASSERT_FALSE(iv18::parseMessageRequest(exact, n, r));
        delete[] exact;
    }
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_text_alone_uses_the_defaults);
    RUN_TEST(test_all_fields_in_any_order_with_white_space);
    RUN_TEST(test_number_and_speed_of_the_blinks);
    RUN_TEST(test_escapes);
    RUN_TEST(test_empty_text_is_a_request_too);
    RUN_TEST(test_unknown_fields_are_skipped);
    RUN_TEST(test_the_longest_text);
    RUN_TEST(test_everything_else_is_refused);
    RUN_TEST(test_a_request_cut_short_is_refused);
    return UNITY_END();
}
