// Host tests for local-brand materials: pio test -e native -f test_local_materials
#include <unity.h>
#include <ArduinoJson.h>
#include <local_materials.h>
#include <bundled_local_materials.h>

void setUp() {}
void tearDown() {}

static const char* MAIN_DB = R"({"result":{"list":[
  {"base":{"id":"00003","brand":"Generic","name":"Generic PETG","meterialType":"PETG"}}
]}})";

static const char* HATCHBOX = R"({"result":{"list":[
  {"base":{"id":"HB001","tagId":"00003","brand":"Hatchbox","name":"PETG Standard","meterialType":"PETG",
           "colors":["#B87333"],"mixColorInfoList":[{"colorEn":"Copper","hexValue":"#B87333"}]},"kvParam":{}}
]}})";

static void loadMain(JsonDocument& db) { deserializeJson(db, MAIN_DB); }
static JsonArray list(JsonDocument& db) { return db["result"]["list"].as<JsonArray>(); }

void test_tag_id_prefers_tagId() { TEST_ASSERT_EQUAL_STRING("00003", tagMaterialId("HB001", "00003").c_str()); }
void test_tag_id_falls_back_to_id() { TEST_ASSERT_EQUAL_STRING("01001", tagMaterialId("01001", "").c_str()); }

void test_valid_entry_appended() {
    JsonDocument db; loadMain(db); LocalMergeStats st;
    TEST_ASSERT_TRUE(appendLocalMaterials(db, HATCHBOX, st));
    TEST_ASSERT_EQUAL(1u, st.added);
    TEST_ASSERT_EQUAL(2, list(db).size());
    TEST_ASSERT_EQUAL_STRING("HB001", list(db)[1]["base"]["id"]);
    TEST_ASSERT_EQUAL_STRING("#B87333", list(db)[1]["base"]["colors"][0]);
}

void test_id_clash_skipped() {
    JsonDocument db; loadMain(db); LocalMergeStats st;
    appendLocalMaterials(db, R"({"result":{"list":[{"base":{"id":"00003","tagId":"00003","name":"Impostor"}}]}})", st);
    TEST_ASSERT_EQUAL(1u, st.skippedIdClash);
    TEST_ASSERT_EQUAL(0u, st.added);
    TEST_ASSERT_EQUAL(1, list(db).size());
    TEST_ASSERT_EQUAL_STRING("Generic PETG", list(db)[0]["base"]["name"]);
}

static void expectBadTagId(const char* local) {
    JsonDocument db; loadMain(db); LocalMergeStats st;
    appendLocalMaterials(db, local, st);
    TEST_ASSERT_EQUAL(1u, st.skippedBadTagId);
    TEST_ASSERT_EQUAL(0u, st.added);
    TEST_ASSERT_EQUAL(1, list(db).size());
}

void test_missing_tagId_skipped() { expectBadTagId(R"({"result":{"list":[{"base":{"id":"HB001"}}]}})"); }
void test_short_tagId_skipped() { expectBadTagId(R"({"result":{"list":[{"base":{"id":"HB001","tagId":"0003"}}]}})"); }
void test_unknown_tagId_skipped() { expectBadTagId(R"({"result":{"list":[{"base":{"id":"HB001","tagId":"99999"}}]}})"); }

void test_tagId_pointing_at_local_entry_skipped() {
    JsonDocument db; loadMain(db); LocalMergeStats st;
    appendLocalMaterials(db, R"({"result":{"list":[
        {"base":{"id":"HB001","tagId":"00003"}},
        {"base":{"id":"HB002","tagId":"HB001"}}]}})", st);
    TEST_ASSERT_EQUAL(1u, st.added);
    TEST_ASSERT_EQUAL(1u, st.skippedBadTagId);
    TEST_ASSERT_EQUAL(2, list(db).size());
}

void test_malformed_local_returns_false() {
    for (const char* bad : {"{not json", "{}"}) {
        JsonDocument db; loadMain(db); LocalMergeStats st;
        TEST_ASSERT_FALSE(appendLocalMaterials(db, bad, st));
        TEST_ASSERT_EQUAL(1, list(db).size());
        TEST_ASSERT_EQUAL(0u, st.added + st.skippedIdClash + st.skippedBadTagId);
    }
}

void test_bundled_hatchbox_entry() {
    JsonDocument db; loadMain(db); LocalMergeStats st;
    TEST_ASSERT_TRUE(appendLocalMaterials(db, BUNDLED_LOCAL_MATERIALS, st));
    TEST_ASSERT_EQUAL(1u, st.added);
    JsonObject b = list(db)[1]["base"];
    TEST_ASSERT_EQUAL_STRING("HB001", b["id"]);
    TEST_ASSERT_EQUAL_STRING("Hatchbox", b["brand"]);
    TEST_ASSERT_EQUAL_STRING("PETG Standard", b["name"]);
    TEST_ASSERT_EQUAL_STRING("PETG", b["meterialType"]);
    TEST_ASSERT_EQUAL_STRING("00003", b["tagId"]);
    TEST_ASSERT_EQUAL_STRING("#B87333", b["colors"][0]);
    TEST_ASSERT_EQUAL_STRING("Copper", b["mixColorInfoList"][0]["colorEn"]);
    JsonObject kv = list(db)[1]["kvParam"];   // Hatchbox spec 230-260 °C; bed from the Creality Print preset
    TEST_ASSERT_EQUAL_STRING("230", kv["nozzle_temperature_range_low"]);
    TEST_ASSERT_EQUAL_STRING("260", kv["nozzle_temperature_range_high"]);
    TEST_ASSERT_EQUAL_STRING("250", kv["nozzle_temperature"]);
    TEST_ASSERT_EQUAL_STRING("70", kv["hot_plate_temp"]);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_tag_id_prefers_tagId);
    RUN_TEST(test_tag_id_falls_back_to_id);
    RUN_TEST(test_valid_entry_appended);
    RUN_TEST(test_id_clash_skipped);
    RUN_TEST(test_missing_tagId_skipped);
    RUN_TEST(test_short_tagId_skipped);
    RUN_TEST(test_unknown_tagId_skipped);
    RUN_TEST(test_tagId_pointing_at_local_entry_skipped);
    RUN_TEST(test_malformed_local_returns_false);
    RUN_TEST(test_bundled_hatchbox_entry);
    return UNITY_END();
}
