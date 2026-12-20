#pragma once
#include "net_http.h"
#include <cctype>
#include <cstdio>
#include <string>

namespace SteamGridKey {
inline bool Valid(const std::string& key) {
    if (key.empty() || key.size() > 128) return false;
    for (unsigned char c : key) if (!std::isalnum(c) && c != '-' && c != '_') return false;
    return true;
}
inline bool Read(const std::string& path, std::string& key) {
    key.clear();
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    char buf[130];
    const size_t n = fread(buf, 1, sizeof buf, f);
    const bool ok = !ferror(f) && feof(f);
    fclose(f);
    if (!ok) return false;
    key.assign(buf, n);
    while (!key.empty() && (key.back() == '\r' || key.back() == '\n')) key.pop_back();
    return Valid(key);
}
inline bool Save(const std::string& path, const std::string& key) {
    if (key.empty()) {
        FILE* f = fopen(path.c_str(), "rb");
        if (!f) return true;
        fclose(f);
        return remove(path.c_str()) == 0;
    }
    if (!Valid(key)) return false;
    const std::string temp = path + ".tmp";
    // Do not replace or discard a file left by a previous attempt.
    if (FILE* existing = fopen(temp.c_str(), "rb")) { fclose(existing); return false; }
    FILE* f = fopen(temp.c_str(), "wb");
    if (!f) return false;
    const bool ok = fwrite(key.data(), 1, key.size(), f) == key.size() && fflush(f) == 0;
    const bool closed = fclose(f) == 0;
    if (!ok || !closed) return false;
    const std::string backup = path + ".bak";
    // Switch SD filesystems may refuse rename over an existing target.
    if (FILE* existing = fopen(path.c_str(), "rb")) {
        fclose(existing);
        if (FILE* old = fopen(backup.c_str(), "rb")) { fclose(old); return false; }
        if (rename(path.c_str(), backup.c_str())) return false;
        if (rename(temp.c_str(), path.c_str())) {
            rename(backup.c_str(), path.c_str()); // Best effort: preserve the previous key.
            return false;
        }
        remove(backup.c_str());
        return true;
    }
    return rename(temp.c_str(), path.c_str()) == 0;
}
// Requests disable redirects so the bearer token is never forwarded to a
// different host; every platform transport honours followRedirects=false.
inline bool Verify(const std::string& key, std::string& message) {
    if (!Valid(key)) { message = "NO VALID KEY SAVED"; return false; }
    Achievements::HttpCall req;
    req.url = "https://www.steamgriddb.com/api/v2/search/autocomplete/Pokemon";
    req.headers.push_back("Authorization: Bearer " + key);
    req.followRedirects = false;
    req.timeout = 15;
    req.limit = 1024 * 1024;
    int status = 0;
    std::string body, error;
    if (!Achievements::HttpRequest(req, status, body, error)) {
        message = "COULD NOT CONNECT TO STEAMGRIDDB"; return false;
    }
    if (status == 401 || status == 403) { message = "STEAMGRIDDB REJECTED THE KEY"; return false; }
    if (status != 200) { message = "STEAMGRIDDB RETURNED HTTP " + std::to_string(status); return false; }
    const size_t k = body.find("\"success\"");
    const size_t colon = k == std::string::npos ? k : body.find(':', k + 9);
    const size_t value = colon == std::string::npos ? colon : body.find_first_not_of(" \t\r\n", colon + 1);
    if (value == std::string::npos || body.compare(value, 4, "true")) {
        message = "STEAMGRIDDB RESPONSE COULD NOT BE VERIFIED"; return false;
    }
    message = "STEAMGRIDDB KEY VERIFIED";
    return true;
}
}
