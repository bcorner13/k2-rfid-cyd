#pragma once
/**
 * @file printer_model.h
 * @brief Which material-database file the printer serves: /downloads/defData/material/<code>_material_database.json.
 *        Pure; host-tested (test_printer_model).
 *
 * Codes from Creality Print 7.3 machineList.json ("printerIntName"). The K2 Plus and K2 Pro share the CFS and tag
 * format but serve different files, so the device tries them in turn and remembers the one that answers.
 * Design: docs/superpowers/specs/2026-12-11-printer-model-detect-design.md.
 */
#include <cstddef>
#include <cstring>

struct PrinterModel { const char* code; const char* name; };
constexpr PrinterModel K2_MODELS[] = {
    {"F008", "K2 Plus"}, {"F012", "K2 Pro"}, {"F021", "K2"}, {"F016", "K2 SE"},
};
constexpr size_t K2_MODEL_COUNT = sizeof(K2_MODELS) / sizeof(K2_MODELS[0]);

/// Codes to try: the saved one first, then the other K2 codes, then "" (the generic file). Returns the count.
inline size_t modelCandidates(const char* saved, const char** out, size_t max) {
    size_t n = 0;
    auto add = [&](const char* c) { if (n < max) out[n++] = c; };
    if (saved && *saved) add(saved);
    for (size_t i = 0; i < K2_MODEL_COUNT; i++)
        if (!saved || std::strcmp(saved, K2_MODELS[i].code) != 0) add(K2_MODELS[i].code);
    add("");
    return n;
}

enum class ProbeStep { Found, TryNext, Stop };

/// 200/206: this is the file. No connection: stop, the printer isn't there. Anything else: try the next code.
inline ProbeStep probeStep(int httpCode) {
    if (httpCode == 200 || httpCode == 206) return ProbeStep::Found;
    return httpCode < 0 ? ProbeStep::Stop : ProbeStep::TryNext;
}

inline const char* modelName(const char* code) {
    if (!code || !*code) return "generic";
    for (size_t i = 0; i < K2_MODEL_COUNT; i++)
        if (std::strcmp(code, K2_MODELS[i].code) == 0) return K2_MODELS[i].name;
    return code;
}
