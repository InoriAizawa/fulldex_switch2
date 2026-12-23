#pragma once
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace FullDex3ds {
// Read the decimal title ID written by PrepareCartridge. An absent, malformed,
// overflowed or ambiguous ID must not cause a prepared folder to be listed as
// a different game. No ROM or save is opened here.
inline std::string PreparedTitleId(const std::string& manifest)
{
    FILE* f = fopen(manifest.c_str(), "rb");
    if (!f) return {};
    char line[4096], hex[17];
    std::string result;
    bool seen = false, invalid = false;
    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, "title_id=", 9)) continue;
        if (seen) { invalid = true; break; }
        seen = true;
        const char* value = line + 9;
        if (*value < '0' || *value > '9') { invalid = true; break; }
        char* end = nullptr;
        errno = 0;
        const unsigned long long id = strtoull(value, &end, 10);
        if (*end == '\r') ++end;
        if (*end == '\n') ++end;
        if (errno == ERANGE || end == value || *end) {
            invalid = true;
            break;
        }
        snprintf(hex, sizeof hex, "%016llX", id);
        result = hex;
    }
    if (ferror(f)) invalid = true;
    fclose(f);
    return invalid ? std::string() : result;
}
}
