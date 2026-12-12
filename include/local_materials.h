#pragma once
/**
 * @file local_materials.h
 * @brief Brands Creality does not catalogue (Hatchbox, ...): append them to the material DB. Pure; host-tested.
 *
 * The K2 resolves a tag's 5-char material ID against its own list, which has no Hatchbox. Creality Print stores
 * a Hatchbox preset in a CFS slot as the Generic ID (`000003` = Generic PETG, measured 2026-12-11). So a local
 * entry has its own unique `base.id` (e.g. `HB001`, for device-side lookups) and a `base.tagId` (e.g. `00003`)
 * that goes on the tag. Design: docs/superpowers/specs/2026-12-11-hatchbox-brand-design.md.
 *
 * An entry is appended only if its `id` is not already in the DB (the main DB wins) and its `tagId` is exactly
 * 5 chars and one of the main DB's ids, so an internal id can never reach a tag.
 */
#include <cstring>
#include <string>
#include <vector>
#include <ArduinoJson.h>

/// The material ID to write on a tag: the entry's tagId if it has one, else its id.
inline std::string tagMaterialId(const std::string& id, const std::string& tagId) {
    return tagId.empty() ? id : tagId;
}

struct LocalMergeStats {
    unsigned added = 0;
    unsigned skippedIdClash = 0;    // empty id, or id already in the DB
    unsigned skippedBadTagId = 0;   // tagId missing, not 5 chars, or not a main-DB id
};

/// Append the valid entries of `localJson` ({"result":{"list":[...]}}) to db.result.list.
/// Returns false, leaving db untouched, if localJson does not parse or has no result.list.
inline bool appendLocalMaterials(JsonDocument& db, const char* localJson, LocalMergeStats& st) {
    JsonDocument local;
    if (!localJson || deserializeJson(local, localJson)) return false;
    JsonArrayConst entries = local["result"]["list"];
    JsonArray list = db["result"]["list"];
    if (entries.isNull() || list.isNull()) return false;

    std::vector<std::string> mainIds;   // before any append: a tagId may only name a main-DB entry
    for (JsonObjectConst e : list) mainIds.push_back(e["base"]["id"] | "");
    std::vector<std::string> ids = mainIds;
    auto has = [](const std::vector<std::string>& v, const std::string& s) {
        for (const auto& x : v) if (x == s) return true;
        return false;
    };

    for (JsonObjectConst e : entries) {
        const std::string id = e["base"]["id"] | "";
        const std::string tagId = e["base"]["tagId"] | "";
        if (id.empty() || has(ids, id)) { st.skippedIdClash++; continue; }
        if (tagId.size() != 5 || !has(mainIds, tagId)) { st.skippedBadTagId++; continue; }
        list.add(e);
        ids.push_back(id);
        st.added++;
    }
    return true;
}
