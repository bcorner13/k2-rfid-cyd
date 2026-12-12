#pragma once
/**
 * @file temp_text.h
 * @brief Filament temperatures: parse the material DB's values and format them for the screen. Pure; host-tested.
 *
 * The DB stores temperatures as strings ("250"); `is<uint16_t>()` rejects those, so every entry used to load 0.
 * 0 means unknown and is left out of the text. Only ASCII, '°' (U+00B0) and '•' (U+2022) are used: the built-in
 * Montserrat fonts have those two and no en dash or middle dot.
 * Design: docs/superpowers/specs/2026-12-11-temps-display-design.md.
 */
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ArduinoJson.h>

struct FilamentTemps {
    uint16_t nozzleMin = 0, nozzleMax = 0, nozzle = 0, bed = 0;
};

/// A number, or a string of digits, up to 999. Anything else is 0 (unknown).
inline uint16_t parseTemp(JsonVariantConst v) {
    if (v.is<int>()) {
        const int n = v.as<int>();
        return (n > 0 && n <= 999) ? (uint16_t)n : 0;
    }
    const char* s = v.as<const char*>();
    if (!s || !*s || std::strlen(s) > 3) return 0;
    unsigned n = 0;
    for (; *s; s++) {
        if (*s < '0' || *s > '9') return 0;
        n = n * 10 + (unsigned)(*s - '0');
    }
    return (uint16_t)n;
}

namespace temp_text_detail {
/// "230-260" when both ends are known and differ; otherwise one value: the nozzle temperature if known,
/// else whichever end is known (a lone max is not a setpoint: eSUN PETG-CF has high 270, nozzle 255). "" if nothing.
inline void range(const FilamentTemps& t, char* out, size_t n) {
    const uint16_t lo = t.nozzleMin, hi = t.nozzleMax;
    if (lo && hi && lo != hi) snprintf(out, n, "%u-%u", lo, hi);
    else if (t.nozzle)        snprintf(out, n, "%u", t.nozzle);
    else if (lo || hi)        snprintf(out, n, "%u", lo ? lo : hi);
    else                      out[0] = '\0';
}
/// The nozzle value is shown in brackets only when a distinct range is shown beside it.
inline bool showNozzle(const FilamentTemps& t) {
    return t.nozzle && t.nozzleMin && t.nozzleMax && t.nozzleMin != t.nozzleMax;
}
}  // namespace temp_text_detail

/// Dashboard: "Nozzle 230-260°C (250) • Bed 70°C".
inline void formatTempsLong(const FilamentTemps& t, char* out, size_t n) {
    char r[16];
    temp_text_detail::range(t, r, sizeof(r));
    char noz[40] = "";
    if (r[0]) {
        if (temp_text_detail::showNozzle(t)) snprintf(noz, sizeof(noz), "Nozzle %s°C (%u)", r, t.nozzle);
        else                                  snprintf(noz, sizeof(noz), "Nozzle %s°C", r);
    }
    if (noz[0] && t.bed) snprintf(out, n, "%s • Bed %u°C", noz, t.bed);
    else if (noz[0])     snprintf(out, n, "%s", noz);
    else if (t.bed)      snprintf(out, n, "Bed %u°C", t.bed);
    else                 snprintf(out, n, "no temps");
}

/// Library tile: "230-260° • bed 70°".
inline void formatTempsShort(const FilamentTemps& t, char* out, size_t n) {
    char r[16];
    temp_text_detail::range(t, r, sizeof(r));
    if (r[0] && t.bed) snprintf(out, n, "%s° • bed %u°", r, t.bed);
    else if (r[0])     snprintf(out, n, "%s°", r);
    else if (t.bed)    snprintf(out, n, "bed %u°", t.bed);
    else               snprintf(out, n, "no temps");
}
