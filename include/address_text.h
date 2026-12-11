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

enum class AddrError { Ok, Empty, Https, TooLong, BadChars };
enum class TestOutcome { Ok, Unreachable, WrongServer };

namespace address_text_detail {
inline bool startsWithNoCase(const char* s, size_t len, const char* prefix) {
    const size_t p = std::strlen(prefix);
    if (len < p) return false;
    for (size_t i = 0; i < p; i++)
        if (std::tolower(static_cast<unsigned char>(s[i])) != prefix[i]) return false;
    return true;
}
inline bool endsWithNoCase(const char* s, size_t len, const char* suffix) {
    const size_t p = std::strlen(suffix);
    return len >= p && startsWithNoCase(s + len - p, p, suffix);
}
struct Parsed { const char* s; size_t len; bool https; };
/// Trim spaces, drop an http:// or https:// scheme (any case), then trailing '/'.
inline Parsed parse(const char* in) {
    while (*in && std::isspace(static_cast<unsigned char>(*in))) ++in;
    size_t len = std::strlen(in);
    while (len > 0 && std::isspace(static_cast<unsigned char>(in[len - 1]))) --len;
    Parsed p{in, len, false};
    if (startsWithNoCase(p.s, p.len, "https://"))     { p.s += 8; p.len -= 8; p.https = true; }
    else if (startsWithNoCase(p.s, p.len, "http://")) { p.s += 7; p.len -= 7; }
    while (p.len > 0 && p.s[p.len - 1] == '/') --p.len;
    return p;
}
/// host[:port]: letters, digits, '.', '-'; port 1-5 digits. Anything else (spaces, '?', '<', ...) is refused:
/// encoding it would only produce a different, still-wrong name.
inline bool validHostPort(const char* s, size_t len) {
    size_t i = 0;
    for (; i < len && s[i] != ':'; i++) {
        const char c = s[i];
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != '.' && c != '-') return false;
    }
    if (i == 0) return false;
    if (i == len) return true;
    const size_t digits = len - i - 1;
    if (digits == 0 || digits > 5) return false;
    for (size_t j = i + 1; j < len; j++)
        if (!std::isdigit(static_cast<unsigned char>(s[j]))) return false;
    return true;
}
/// Percent-encode a path: unreserved characters and '/' stay, the rest become %XX.
inline bool encodePath(const char* s, size_t len, char* out, size_t n) {
    static const char kHexDigits[] = "0123456789ABCDEF";
    size_t o = 0;
    for (size_t i = 0; i < len; i++) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        const bool keep = std::isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~' || c == '/';
        if (o + (keep ? 1 : 3) >= n) return false;
        if (keep) out[o++] = static_cast<char>(c);
        else { out[o++] = '%'; out[o++] = kHexDigits[c >> 4]; out[o++] = kHexDigits[c & 15]; }
    }
    out[o] = '\0';
    return true;
}
}  // namespace address_text_detail

/// "spoolman.lan" -> "http://spoolman.lan:7912". The scheme is always written lower-case (HTTPClient
/// compares it case-sensitively); a given port is kept; a pasted "/api/v1" is dropped (the client adds it).
/// https is refused: the client has no TLS.
inline AddrError tidySpoolmanUrl(const char* in, char* out, size_t n) {
    using namespace address_text_detail;
    Parsed p = parse(in);
    if (p.https) return AddrError::Https;
    if (endsWithNoCase(p.s, p.len, "/api/v1")) p.len -= 7;
    while (p.len > 0 && p.s[p.len - 1] == '/') --p.len;
    if (p.len == 0) return AddrError::Empty;
    size_t hostEnd = 0;                               // host[:port] ends at the first '/'
    while (hostEnd < p.len && p.s[hostEnd] != '/') ++hostEnd;
    if (!validHostPort(p.s, hostEnd)) return AddrError::BadChars;
    bool hasPort = false;
    for (size_t i = 0; i < hostEnd; i++) hasPort |= p.s[i] == ':';
    char path[96];
    if (!encodePath(p.s + hostEnd, p.len - hostEnd, path, sizeof(path))) return AddrError::TooLong;
    const int w = std::snprintf(out, n, "http://%.*s%s%s", static_cast<int>(hostEnd), p.s,
                                hasPort ? "" : ":7912", path);
    if (w < 0 || static_cast<size_t>(w) >= n) return AddrError::TooLong;
    return AddrError::Ok;
}

/// "http://K2Plus.lan/x" -> "K2Plus.lan". Keeps a port. Update DB adds the scheme and path itself.
inline AddrError tidyPrinterHost(const char* in, char* out, size_t n) {
    using namespace address_text_detail;
    Parsed p = parse(in);
    size_t end = 0;
    while (end < p.len && p.s[end] != '/') ++end;
    if (end == 0) return AddrError::Empty;
    if (!validHostPort(p.s, end)) return AddrError::BadChars;
    const int w = std::snprintf(out, n, "%.*s", static_cast<int>(end), p.s);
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
            else if (version && *version) std::snprintf(out, n, "Connected - material database found (%s)", version);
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
