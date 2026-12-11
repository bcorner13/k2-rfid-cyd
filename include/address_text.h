#pragma once
/**
 * @file address_text.h
 * @brief Tidy the Spoolman URL / printer address typed on the device, and word connection-test results.
 *        Pure; host-tested (test_address_text).
 * Design: docs/superpowers/specs/2026-12-11-connections-settings-design.md.
 */
#include <cctype>
#include <cstdio>
#include <cstring>
#include <ArduinoJson.h>

enum class AddrError { Ok, Empty, Https, TooLong };
enum class TestOutcome { Ok, Unreachable, WrongServer };

namespace address_text_detail {
inline bool startsWithNoCase(const char* s, size_t len, const char* prefix) {
    const size_t p = std::strlen(prefix);
    if (len < p) return false;
    for (size_t i = 0; i < p; i++)
        if (std::tolower(static_cast<unsigned char>(s[i])) != prefix[i]) return false;
    return true;
}
/// Trim spaces and trailing '/'; returns the start and sets len.
inline const char* trim(const char* in, size_t& len) {
    while (*in && std::isspace(static_cast<unsigned char>(*in))) ++in;
    len = std::strlen(in);
    while (len > 0 && (std::isspace(static_cast<unsigned char>(in[len - 1])) || in[len - 1] == '/')) --len;
    return in;
}
}  // namespace address_text_detail

/// "spoolman.lan" -> "http://spoolman.lan:7912". Keeps a given scheme case and port. https is refused
/// (the client has no TLS).
inline AddrError tidySpoolmanUrl(const char* in, char* out, size_t n) {
    using namespace address_text_detail;
    size_t len;
    const char* s = trim(in, len);
    if (len == 0) return AddrError::Empty;
    if (startsWithNoCase(s, len, "https://")) return AddrError::Https;
    const bool hasScheme = startsWithNoCase(s, len, "http://");
    const size_t hostStart = hasScheme ? 7 : 0;
    size_t hostEnd = hostStart;                       // host[:port] ends at the first '/'
    while (hostEnd < len && s[hostEnd] != '/') ++hostEnd;
    bool hasPort = false;
    for (size_t i = hostStart; i < hostEnd; i++) hasPort |= s[i] == ':';
    const int w = std::snprintf(out, n, "%s%.*s%s%.*s", hasScheme ? "" : "http://",
                                static_cast<int>(hostEnd), s, hasPort ? "" : ":7912",
                                static_cast<int>(len - hostEnd), s + hostEnd);
    if (w < 0 || static_cast<size_t>(w) >= n) return AddrError::TooLong;
    return AddrError::Ok;
}

/// "http://k2plus01.lan/x" -> "k2plus01.lan". Keeps a port. Update DB adds the scheme and path itself.
inline AddrError tidyPrinterHost(const char* in, char* out, size_t n) {
    using namespace address_text_detail;
    size_t len;
    const char* s = trim(in, len);
    if (startsWithNoCase(s, len, "https://"))     { s += 8; len -= 8; }
    else if (startsWithNoCase(s, len, "http://")) { s += 7; len -= 7; }
    size_t end = 0;
    while (end < len && s[end] != '/') ++end;
    if (end == 0) return AddrError::Empty;
    const int w = std::snprintf(out, n, "%.*s", static_cast<int>(end), s);
    if (w < 0 || static_cast<size_t>(w) >= n) return AddrError::TooLong;
    return AddrError::Ok;
}

/// GET <url>/api/v1/info: Spoolman answers 200 with JSON carrying a "version" string.
inline TestOutcome classifySpoolman(int httpCode, const char* body, char* version, size_t vn) {
    if (vn) version[0] = '\0';
    if (httpCode < 0) return TestOutcome::Unreachable;
    if (httpCode != 200 || !body) return TestOutcome::WrongServer;
    JsonDocument d;
    if (deserializeJson(d, body)) return TestOutcome::WrongServer;
    const char* v = d["version"].as<const char*>();
    if (!v) return TestOutcome::WrongServer;
    std::snprintf(version, vn, "%s", v);
    return TestOutcome::Ok;
}

/// The material file Update DB downloads, asked for with a Range: 200 or 206 means it is there.
inline TestOutcome classifyPrinter(int httpCode) {
    if (httpCode < 0) return TestOutcome::Unreachable;
    return (httpCode == 200 || httpCode == 206) ? TestOutcome::Ok : TestOutcome::WrongServer;
}

inline void testResultText(bool spoolman, TestOutcome o, const char* version, char* out, size_t n) {
    switch (o) {
        case TestOutcome::Ok:
            if (spoolman) std::snprintf(out, n, "Connected - Spoolman %s", version ? version : "");
            else          std::snprintf(out, n, "Connected - material database found");
            return;
        case TestOutcome::Unreachable:
            std::snprintf(out, n, "Can't reach this address");
            return;
        case TestOutcome::WrongServer:
            std::snprintf(out, n, spoolman ? "Answered, but it isn't Spoolman"
                                           : "Reached, but no material database there");
            return;
    }
}
