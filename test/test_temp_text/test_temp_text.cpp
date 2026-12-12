// Host tests for filament temperature parsing/formatting: pio test -e native -f test_temp_text
#include <unity.h>
#include <ArduinoJson.h>
#include <temp_text.h>

void setUp() {}
void tearDown() {}

static uint16_t parse(const char* json) {
    JsonDocument d;
    deserializeJson(d, json);
    return parseTemp(d["v"]);
}

// Why parseTemp exists: the DB stores temps as strings, and is<uint16_t>() rejects strings.
void test_old_check_rejected_strings() {
    JsonDocument d;
    deserializeJson(d, R"({"v":"250"})");
    TEST_ASSERT_FALSE(d["v"].is<uint16_t>());
}

void test_parse_string()      { TEST_ASSERT_EQUAL_UINT16(250, parse(R"({"v":"250"})")); }
void test_parse_number()      { TEST_ASSERT_EQUAL_UINT16(250, parse(R"({"v":250})")); }
void test_parse_missing()     { TEST_ASSERT_EQUAL_UINT16(0, parse(R"({})")); }
void test_parse_non_numeric() { TEST_ASSERT_EQUAL_UINT16(0, parse(R"({"v":"abc"})")); }
void test_parse_empty()       { TEST_ASSERT_EQUAL_UINT16(0, parse(R"({"v":""})")); }
void test_parse_too_big()     { TEST_ASSERT_EQUAL_UINT16(0, parse(R"({"v":"1500"})")); }

static void expect(FilamentTemps t, const char* longText, const char* shortText) {
    char buf[64];
    formatTempsLong(t, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING(longText, buf);
    formatTempsShort(t, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING(shortText, buf);
}

void test_full()        { expect({230, 260, 250, 70}, "Nozzle 230-260°C (250) • Bed 70°C", "230-260° • bed 70°"); }
void test_no_range()    { expect({0, 0, 250, 70},     "Nozzle 250°C • Bed 70°C",            "250° • bed 70°"); }
void test_no_nozzle()   { expect({230, 260, 0, 70},   "Nozzle 230-260°C • Bed 70°C",        "230-260° • bed 70°"); }
void test_no_bed()      { expect({230, 260, 250, 0},  "Nozzle 230-260°C (250)",             "230-260°"); }
void test_equal_range() { expect({250, 250, 250, 70}, "Nozzle 250°C • Bed 70°C",            "250° • bed 70°"); }
void test_all_zero()    { expect({0, 0, 0, 0},        "no temps",                           "no temps"); }
// Only one end of the range known: show the nozzle value, not the max (eSUN PETG-CF: high 270, nozzle 255).
void test_high_only_prefers_nozzle() { expect({0, 270, 255, 70}, "Nozzle 255°C • Bed 70°C", "255° • bed 70°"); }
void test_low_only_no_nozzle()       { expect({230, 0, 0, 0},    "Nozzle 230°C",            "230°"); }
void test_bed_only()    { expect({0, 0, 0, 70},       "Bed 70°C",                           "bed 70°"); }

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_old_check_rejected_strings);
    RUN_TEST(test_parse_string);
    RUN_TEST(test_parse_number);
    RUN_TEST(test_parse_missing);
    RUN_TEST(test_parse_non_numeric);
    RUN_TEST(test_parse_empty);
    RUN_TEST(test_parse_too_big);
    RUN_TEST(test_full);
    RUN_TEST(test_no_range);
    RUN_TEST(test_no_nozzle);
    RUN_TEST(test_no_bed);
    RUN_TEST(test_equal_range);
    RUN_TEST(test_all_zero);
    RUN_TEST(test_bed_only);
    RUN_TEST(test_high_only_prefers_nozzle);
    RUN_TEST(test_low_only_no_nozzle);
    return UNITY_END();
}
