#pragma once
/**
 * @file select_status.h
 * @brief Status line after a brand/type pick on the dashboard. Pure; host-tested (test_select_status).
 *
 * A brand change keeps the selected type, so landing on another type is normal there (Hatchbox has only
 * PETG): that gets a neutral line saying why. A type the chosen brand doesn't make is a real miss: warning.
 */
#include <cstdio>
#include <cstring>

/// Writes the status into out; returns true when it should be shown as a warning.
inline bool selectionStatus(bool matched, bool brandChanged, const char* brand, const char* type,
                            const char* name, char* out, size_t n) {
    if (matched) {
        snprintf(out, n, "Selected %s", name);
        return false;
    }
    if (brandChanged) {
        snprintf(out, n, "Selected %s (%s has no %s)", name, brand, type);
        return false;
    }
    snprintf(out, n, "No %s %s in DB - using %s", brand, type, name);
    return true;
}
