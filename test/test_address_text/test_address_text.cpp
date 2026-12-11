// Host tests for address tidying and connection-test wording: pio test -e native -f test_address_text
#include <unity.h>
#include <address_text.h>

void setUp() {}
void tearDown() {}

static char out[96];

static void spool(const char* in, AddrError want, const char* expect) {
    TEST_ASSERT_EQUAL_INT((int)want, (int)tidySpoolmanUrl(in, out, sizeof(out)));
    if (expect) TEST_ASSERT_EQUAL_STRING(expect, out);
}
static void printer(const char* in, AddrError want, const char* expect) {
    TEST_ASSERT_EQUAL_INT((int)want, (int)tidyPrinterHost(in, out, sizeof(out)));
    if (expect) TEST_ASSERT_EQUAL_STRING(expect, out);
}

void test_spoolman_bare_name()      { spool("spoolman.lan", AddrError::Ok, "http://spoolman.lan:7912"); }
void test_spoolman_ip()             { spool("10.0.0.5", AddrError::Ok, "http://10.0.0.5:7912"); }
// HTTPClient compares the scheme case-sensitively, so it must be stored lower-case.
void test_spoolman_full_kept()      { spool(" HTTP://Spoolman.lan:8000/ ", AddrError::Ok, "http://Spoolman.lan:8000"); }
void test_spoolman_api_path_dropped() { spool("spoolman.lan:7912/api/v1/", AddrError::Ok, "http://spoolman.lan:7912"); }
void test_spoolman_scheme_only()     { spool("http://", AddrError::Empty, nullptr); }
void test_printer_scheme_only()      { printer("http://", AddrError::Empty, nullptr); }
void test_spoolman_scheme_no_port() { spool("http://spoolman.lan/", AddrError::Ok, "http://spoolman.lan:7912"); }
void test_spoolman_https_refused()  { spool("https://x.lan", AddrError::Https, nullptr); }
void test_spoolman_blank()          { spool("   ", AddrError::Empty, nullptr); }
void test_spoolman_too_long() {
    char tiny[10];
    TEST_ASSERT_EQUAL_INT((int)AddrError::TooLong, (int)tidySpoolmanUrl("spoolman.lan", tiny, sizeof(tiny)));
}

// Only letters, digits, dots, dashes and a numeric :port in the host; anything else is refused.
void test_spoolman_space_refused()   { spool("spoolman .lan", AddrError::BadChars, nullptr); }
void test_spoolman_symbols_refused() { spool("spool<man>.lan", AddrError::BadChars, nullptr); }
void test_spoolman_bad_port_refused(){ spool("spoolman.lan:79x2", AddrError::BadChars, nullptr); }
void test_spoolman_empty_port()      { spool("spoolman.lan:", AddrError::BadChars, nullptr); }
void test_printer_space_refused()    { printer("k2 plus.lan", AddrError::BadChars, nullptr); }
void test_printer_query_refused()    { printer("k2.lan?x=1", AddrError::BadChars, nullptr); }
// A path after the host is percent-encoded.
void test_spoolman_path_encoded()    { spool("host:7912/my path", AddrError::Ok, "http://host:7912/my%20path"); }
void test_printer_strips_scheme()   { printer("http://K2Plus.lan/", AddrError::Ok, "K2Plus.lan"); }
void test_printer_keeps_port()      { printer(" 10.0.0.5:4408/x ", AddrError::Ok, "10.0.0.5:4408"); }
void test_printer_blank()           { printer("", AddrError::Empty, nullptr); }
void test_printer_https_stripped()  { printer("HTTPS://k2.lan", AddrError::Ok, "k2.lan"); }

void test_classify_spoolman() {
    char v[16];
    TEST_ASSERT_EQUAL_INT((int)TestOutcome::Ok, (int)classifySpoolman(200, R"({"version":"0.27.1","x":1})", v, sizeof(v)));
    TEST_ASSERT_EQUAL_STRING("0.27.1", v);
    TEST_ASSERT_EQUAL_INT((int)TestOutcome::WrongServer, (int)classifySpoolman(200, "<html>", v, sizeof(v)));
    TEST_ASSERT_EQUAL_INT((int)TestOutcome::WrongServer, (int)classifySpoolman(200, "{}", v, sizeof(v)));
    TEST_ASSERT_EQUAL_INT((int)TestOutcome::WrongServer, (int)classifySpoolman(404, "", v, sizeof(v)));
    TEST_ASSERT_EQUAL_INT((int)TestOutcome::Unreachable, (int)classifySpoolman(-1, "", v, sizeof(v)));
}

void test_classify_printer() {
    TEST_ASSERT_EQUAL_INT((int)TestOutcome::Ok, (int)classifyPrinter(200));
    TEST_ASSERT_EQUAL_INT((int)TestOutcome::Ok, (int)classifyPrinter(206));
    TEST_ASSERT_EQUAL_INT((int)TestOutcome::WrongServer, (int)classifyPrinter(404));
    TEST_ASSERT_EQUAL_INT((int)TestOutcome::Unreachable, (int)classifyPrinter(-1));
}

void test_result_texts() {
    testResultText(true, TestOutcome::Ok, "0.27.1", out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("Connected - Spoolman 0.27.1", out);
    testResultText(true, TestOutcome::Unreachable, "", out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("Can't reach this address", out);
    testResultText(true, TestOutcome::WrongServer, "", out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("Answered, but it isn't Spoolman", out);
    testResultText(false, TestOutcome::Ok, "", out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("Connected - material database found", out);
    testResultText(false, TestOutcome::Ok, "K2 Pro", out, sizeof(out));   // detected model
    TEST_ASSERT_EQUAL_STRING("Connected - material database found (K2 Pro)", out);
    testResultText(false, TestOutcome::Unreachable, "", out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("Can't reach this address", out);
    testResultText(false, TestOutcome::WrongServer, "", out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("Reached, but no material database there", out);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_spoolman_bare_name);
    RUN_TEST(test_spoolman_ip);
    RUN_TEST(test_spoolman_full_kept);
    RUN_TEST(test_spoolman_api_path_dropped);
    RUN_TEST(test_spoolman_scheme_only);
    RUN_TEST(test_printer_scheme_only);
    RUN_TEST(test_spoolman_scheme_no_port);
    RUN_TEST(test_spoolman_https_refused);
    RUN_TEST(test_spoolman_blank);
    RUN_TEST(test_spoolman_too_long);
    RUN_TEST(test_spoolman_space_refused);
    RUN_TEST(test_spoolman_symbols_refused);
    RUN_TEST(test_spoolman_bad_port_refused);
    RUN_TEST(test_spoolman_empty_port);
    RUN_TEST(test_printer_space_refused);
    RUN_TEST(test_printer_query_refused);
    RUN_TEST(test_spoolman_path_encoded);
    RUN_TEST(test_printer_strips_scheme);
    RUN_TEST(test_printer_keeps_port);
    RUN_TEST(test_printer_blank);
    RUN_TEST(test_printer_https_stripped);
    RUN_TEST(test_classify_spoolman);
    RUN_TEST(test_classify_printer);
    RUN_TEST(test_result_texts);
    return UNITY_END();
}
