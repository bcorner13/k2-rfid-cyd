#include <filament_db.h> // Updated include path

#include <FS.h>
#include <LittleFS.h>
#include <esp_heap_caps.h> // Required for heap_caps_malloc, heap_caps_free
#include <StreamUtils.h>   // Include StreamUtils library
#include <psram_allocator.h>
#include <color_names.h>
#include <SD.h>
#include <material_db_store.h>
#include <sd_storage.h>
#include <local_materials.h>
#include <bundled_local_materials.h>
#include <temp_text.h>

FilamentDB filamentDB;

MaterialDbLocation materialDbReadLocation() {
    if (sdStorage.mounted() && SD.exists(MATERIAL_DB_PATH)) return {&SD, "SD"};
    return {&LittleFS, "LittleFS"};
}

MaterialDbLocation materialDbWriteLocation() {
    if (sdStorage.mounted()) return {&SD, "SD"};
    return {&LittleFS, "LittleFS"};
}

FilamentDB::FilamentDB() = default;

bool FilamentDB::init() {
    Serial.println("FilamentDB::init() called.");

    // --- PSRAM Check ---
    if (!psramFound()) {
        Serial.println("WARNING: PSRAM not found or not initialized!");
    } else {
        Serial.println("PSRAM found and should be used by allocator.");
    }
    // --- End PSRAM Check ---

    if (!LittleFS.begin(true)) {
        Serial.println("ERROR: LittleFS Mount Failed!");
        return false;
    }
    Serial.println("LittleFS Mounted Successfully.");
    return loadDatabase();
}
#include "esp_task_wdt.h"

bool FilamentDB::loadDatabase() {
    Serial.println("\nFilamentDB::loadDatabase() called.");

    const MaterialDbLocation loc = materialDbReadLocation();
    File file = loc.fs->open(MATERIAL_DB_PATH, "r");
    if (!file) {
        Serial.printf("ERROR: Failed to open material_database.json on %s!\n", loc.name);
        return false;
    }
    Serial.printf("Material DB: %s%s\n", loc.name, MATERIAL_DB_PATH);

    Serial.printf("JSON file size: %u bytes\n", file.size());
    Serial.printf("Free heap (internal): %u bytes\n", ESP.getFreeHeap());
    Serial.printf("Free PSRAM: %u bytes\n",
        heap_caps_get_free_size(MALLOC_CAP_SPIRAM));

    /* ----------------------------------------------------
       ArduinoJson v7 document in PSRAM. Without the allocator, its small
       blocks went to internal RAM: the 711 KB printer DB drove internal
       MinFree to 1.2 KB at boot.
       ---------------------------------------------------- */
    JsonDocument doc(psramJsonAllocator());

    // Keep only the fields read below; printer entries carry dozens more.
    JsonDocument filter(psramJsonAllocator());
    JsonObject fBase = filter["result"]["list"][0]["base"].to<JsonObject>();
    fBase["id"] = true;
    fBase["brand"] = true;
    fBase["name"] = true;
    fBase["meterialType"] = true;
    fBase["colors"] = true;
    fBase["mixColorInfoList"][0]["colorEn"] = true;    // colour names, matched by hex
    fBase["mixColorInfoList"][0]["hexValue"] = true;
    JsonObject fKv = filter["result"]["list"][0]["kvParam"].to<JsonObject>();
    fKv["nozzle_temperature"] = true;
    fKv["hot_plate_temp"] = true;
    fKv["nozzle_temperature_range_low"] = true;
    fKv["nozzle_temperature_range_high"] = true;

    /* ----------------------------------------------------
       Temporarily remove task from WDT
       ---------------------------------------------------- */
    TaskHandle_t thisTask = xTaskGetCurrentTaskHandle();
    esp_task_wdt_delete(thisTask);

    Serial.println("Starting JSON deserialization...");
    uint32_t t0 = millis();

    DeserializationError error =
        deserializeJson(doc, file,
            DeserializationOption::Filter(filter),
            DeserializationOption::NestingLimit(20));

    uint32_t dt = millis() - t0;

    esp_task_wdt_add(thisTask);

    Serial.printf("Deserialization completed in %u ms\n", dt);

    if (error) {
        Serial.print("ERROR: JSON parse failed: ");
        Serial.println(error.c_str());
        file.close();
        return false;
    }

    if (!doc["result"]["list"].isNull()) {
        // Brands Creality doesn't catalogue (Hatchbox, ...). Compiled in, so Update DB never touches them.
        // They are appended after deserialization, so they bypass the filter: that is why base.tagId survives.
        LocalMergeStats lst;
        if (appendLocalMaterials(doc, BUNDLED_LOCAL_MATERIALS, lst))
            Serial.printf("Local materials: %u added, %u id clashes, %u bad tagId skipped\n",
                          lst.added, lst.skippedIdClash, lst.skippedBadTagId);
        else
            Serial.println("Local materials: bundled JSON invalid, skipped");
    }

    JsonArray arr = doc["result"]["list"].as<JsonArray>();
    if (arr.isNull()) {
        Serial.println("ERROR: 'result.list' missing or invalid");
        file.close();
        return false;
    }

    cache.clear();
    cache.reserve(arr.size());
    size_t skippedDup = 0;

    for (JsonObject obj : arr) {
        JsonObject base = obj["base"];
        JsonObject kv   = obj["kvParam"];

        // The tag carries only the 5-digit id, so keep one profile per id: the first one.
        // The printer's live DB appends user slicer presets under an existing id
        // (e.g. "CR-Silk @Creality K2 Plus 0.4 nozzle - Safer" = 05001 again).
        String id = base["id"] | "";
        bool dup = false;
        for (const auto& c : cache) if (c.id == id) { dup = true; break; }
        if (dup) { skippedDup++; continue; }

        FilamentProfile profile;
        profile.id            = id;
        profile.tag_id        = base["tagId"] | "";
        profile.brand         = base["brand"] | "";
        profile.name          = base["name"] | "";
        profile.material_type = base["meterialType"] | "";
        profile.material_type.trim();

        JsonArray colors = base["colors"];
        JsonArrayConst mix = base["mixColorInfoList"];
        for (JsonVariant c : colors) {
            const char* s = c.as<const char*>();
            if (!s || s[0] != '#') continue;
            const uint32_t rgb = ::dbHexToRgb(s);   // "#RRGGBBAA" (clear/translucent) -> RGB
            profile.colors.push_back(rgb);
            std::string cname = ::productColorNameForHex(mix, s);
            if (cname.empty()) cname = ::productColorName(mix, rgb);
            profile.color_names.push_back(String(cname.c_str()));
            profile.color_alphas.push_back(::dbHexAlpha(s));
        }
        if (!colors.isNull() && colors.size() > 0) {
            profile.color_name = colors[0].as<String>();
            if (profile.color_name.startsWith("#")) {
                profile.color_hex = ::dbHexToRgb(profile.color_name.c_str());
            } else {
                profile.color_hex = 0xFFFFFF;
            }
        } else {
            profile.color_name = "#FFFFFF";
            profile.color_hex  = 0xFFFFFF;
        }

        // Stored as strings ("250"); is<uint16_t>() rejected those, so every entry used to load 0.
        profile.nozzle_temp = parseTemp(kv["nozzle_temperature"]);
        profile.bed_temp    = parseTemp(kv["hot_plate_temp"]);
        profile.nozzle_min  = parseTemp(kv["nozzle_temperature_range_low"]);
        profile.nozzle_max  = parseTemp(kv["nozzle_temperature_range_high"]);

        cache.push_back(profile);
        yield();
    }

    file.close();
    Serial.printf("Loaded %u filaments successfully (%u duplicate ids skipped).\n",
                  (unsigned)cache.size(), (unsigned)skippedDup);
    return true;
}


std::vector<FilamentProfile> FilamentDB::getAllFilaments() {
    return cache;
}

FilamentProfile FilamentDB::getProfileById(const String& id) const {
    FilamentProfile out;
    if (getProfileById(id, out)) return out;
    return {};
}

bool FilamentDB::getProfileById(const String& id, FilamentProfile& out) const {
    for (const auto& p : cache) {
        if (p.id == id) {
            out = p;
            return true;
        }
    }
    return false;
}

String FilamentDB::getBrandOptionsForDropdown() const {
    std::vector<String> seen;
    String result;
    for (const auto& p : cache) {
        if (p.brand.isEmpty()) continue;
        bool found = false;
        for (const auto& s : seen) if (s == p.brand) { found = true; break; }
        if (found) continue;
        seen.push_back(p.brand);
        if (result.length()) result += "\n";
        result += p.brand;
    }
    return result;
}

String FilamentDB::getMaterialTypeOptionsForDropdown() const {
    std::vector<String> seen;
    String result;
    for (const auto& p : cache) {
        if (p.material_type.isEmpty()) continue;
        bool found = false;
        for (const auto& s : seen) if (s == p.material_type) { found = true; break; }
        if (found) continue;
        seen.push_back(p.material_type);
        if (result.length()) result += "\n";
        result += p.material_type;
    }
    return result;
}

String FilamentDB::getProductOptionsForDropdown(const String& brand, const String& type) const {
    String result;
    for (const auto& p : cache) {
        if (p.brand != brand || p.material_type != type || p.name.isEmpty()) continue;
        if (result.length()) result += "\n";
        result += p.name;
    }
    return result;
}

String FilamentDB::productColorName(const String& id, uint32_t rgb) const {
    for (const auto& p : cache) {
        if (p.id != id) continue;
        // A tag holds RGB only. When an opaque and a clear/translucent colour share it
        // (CR-PETG Blue #2125AB / Transparent Blue #2125AB80), name it as the opaque one.
        String fallback;
        bool haveFallback = false;
        for (size_t i = 0; i < p.colors.size() && i < p.color_names.size(); i++) {
            if (p.colors[i] != rgb) continue;
            const bool opaque = i >= p.color_alphas.size() || p.color_alphas[i] == 0xFF;
            if (opaque) return p.color_names[i];
            if (!haveFallback) { fallback = p.color_names[i]; haveFallback = true; }
        }
        return fallback;
    }
    return "";
}
