// Host tests for the material-selection status line: pio test -e native -f test_select_status
#include <unity.h>
#include <select_status.h>

void setUp() {}
void tearDown() {}

static char buf[96];

void test_match_is_plain() {
    TEST_ASSERT_FALSE(selectionStatus(true, false, "Creality", "PLA", "Hyper PLA", buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("Selected Hyper PLA", buf);
}

// Brand switch landing on another type is normal (Hatchbox has only PETG): say why, no warning.
void test_brand_change_fallback_is_neutral() {
    TEST_ASSERT_FALSE(selectionStatus(false, true, "Hatchbox", "PLA", "PETG Standard", buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("Selected PETG Standard (Hatchbox has no PLA)", buf);
}

// Choosing a type the brand doesn't make is a real miss: keep the warning.
void test_type_change_fallback_warns() {
    TEST_ASSERT_TRUE(selectionStatus(false, false, "Polymaker", "ASA", "Generic ASA", buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("No Polymaker ASA in DB - using Generic ASA", buf);
}

void test_long_name_truncates_safely() {
    char small[16];
    selectionStatus(false, true, "Hatchbox", "PLA", "PETG Standard", small, sizeof(small));
    TEST_ASSERT_EQUAL_UINT(15, strlen(small));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_match_is_plain);
    RUN_TEST(test_brand_change_fallback_is_neutral);
    RUN_TEST(test_type_change_fallback_warns);
    RUN_TEST(test_long_name_truncates_safely);
    return UNITY_END();
}
