// Host tests for printer model detection: pio test -e native -f test_printer_model
#include <unity.h>
#include <cstring>
#include <printer_model.h>

void setUp() {}
void tearDown() {}

static const char* c[8];

void test_saved_first_then_others_then_generic() {
    const size_t n = modelCandidates("F012", c, 8);
    TEST_ASSERT_EQUAL_UINT(5, n);
    TEST_ASSERT_EQUAL_STRING("F012", c[0]);
    TEST_ASSERT_EQUAL_STRING("F008", c[1]);
    TEST_ASSERT_EQUAL_STRING("F021", c[2]);
    TEST_ASSERT_EQUAL_STRING("F016", c[3]);
    TEST_ASSERT_EQUAL_STRING("", c[4]);
}

void test_default_saved_is_k2_plus_first() {
    modelCandidates("F008", c, 8);
    TEST_ASSERT_EQUAL_STRING("F008", c[0]);
    TEST_ASSERT_EQUAL_STRING("F012", c[1]);
}

void test_unknown_saved_code_still_tried_first() {
    const size_t n = modelCandidates("F099", c, 8);
    TEST_ASSERT_EQUAL_UINT(6, n);
    TEST_ASSERT_EQUAL_STRING("F099", c[0]);
    TEST_ASSERT_EQUAL_STRING("", c[5]);
}

void test_empty_saved_tries_known_then_generic() {
    const size_t n = modelCandidates("", c, 8);
    TEST_ASSERT_EQUAL_UINT(5, n);
    TEST_ASSERT_EQUAL_STRING("F008", c[0]);
    TEST_ASSERT_EQUAL_STRING("", c[4]);
}

void test_small_out_array_is_capped() {
    TEST_ASSERT_EQUAL_UINT(2, modelCandidates("F012", c, 2));
}

void test_probe_step() {
    TEST_ASSERT_EQUAL_INT((int)ProbeStep::Found, (int)probeStep(200));
    TEST_ASSERT_EQUAL_INT((int)ProbeStep::Found, (int)probeStep(206));
    TEST_ASSERT_EQUAL_INT((int)ProbeStep::TryNext, (int)probeStep(404));
    TEST_ASSERT_EQUAL_INT((int)ProbeStep::TryNext, (int)probeStep(500));
    TEST_ASSERT_EQUAL_INT((int)ProbeStep::Stop, (int)probeStep(-1));
}

void test_model_names() {
    TEST_ASSERT_EQUAL_STRING("K2 Plus", modelName("F008"));
    TEST_ASSERT_EQUAL_STRING("K2 Pro", modelName("F012"));
    TEST_ASSERT_EQUAL_STRING("generic", modelName(""));
    TEST_ASSERT_EQUAL_STRING("F099", modelName("F099"));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_saved_first_then_others_then_generic);
    RUN_TEST(test_default_saved_is_k2_plus_first);
    RUN_TEST(test_unknown_saved_code_still_tried_first);
    RUN_TEST(test_empty_saved_tries_known_then_generic);
    RUN_TEST(test_small_out_array_is_capped);
    RUN_TEST(test_probe_step);
    RUN_TEST(test_model_names);
    return UNITY_END();
}
