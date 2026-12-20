#pragma once
#include "steamgrid_key.h"
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace SteamGrid {
struct Value {
    enum Type { Null, Bool, Number, String, Array, Object } type = Null;
    bool boolean = false;
    uint64_t number = 0;
    std::string text;
    std::vector<Value> items;
    std::vector<std::pair<std::string, Value>> fields;
    const Value* get(const char* name) const {
        for (const auto& item : fields) if (item.first == name) return &item.second;
        return nullptr;
    }
};
struct Reader {
    const char* p;
    const char* end;
    void ws() { while (p != end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) ++p; }
    bool eat(char c) { ws(); if (p == end || *p != c) return false; ++p; return true; }
    bool str(std::string& s) {
        if (!eat('"')) return false;
        while (p != end && *p != '"') {
            unsigned char c = static_cast<unsigned char>(*p++);
            if (c < 32) return false;
            if (c != '\\') { s += char(c); continue; }
            if (p == end) return false;
            c = static_cast<unsigned char>(*p++);
            if (c == '"' || c == '\\' || c == '/') s += char(c);
            else if (c == 'n') s += '\n';
            else if (c == 'r') s += '\r';
            else if (c == 't') s += '\t';
            else if (c == 'b') s += '\b';
            else if (c == 'f') s += '\f';
            else if (c == 'u') {
                if (end - p < 4) return false;
                uint32_t n = 0;
                for (int i = 0; i < 4; ++i) {
                    char h = *p++;
                    int v = h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 :
                            h >= 'A' && h <= 'F' ? h - 'A' + 10 : -1;
                    if (v < 0) return false;
                    n = (n << 4) | unsigned(v);
                }
                if (n >= 0xd800 && n <= 0xdbff) {
                    if (end - p < 6 || p[0] != '\\' || p[1] != 'u') return false;
                    p += 2;
                    uint32_t low = 0;
                    for (int i = 0; i < 4; ++i) {
                        char h = *p++;
                        int v = h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 :
                                h >= 'A' && h <= 'F' ? h - 'A' + 10 : -1;
                        if (v < 0) return false;
                        low = (low << 4) | unsigned(v);
                    }
                    if (low < 0xdc00 || low > 0xdfff) return false;
                    n = 0x10000 + ((n - 0xd800) << 10) + (low - 0xdc00);
                } else if (n >= 0xdc00 && n <= 0xdfff) return false;
                if (n < 0x80) s += char(n);
                else if (n < 0x800) { s += char(0xc0 | (n >> 6)); s += char(0x80 | (n & 63)); }
                else if (n < 0x10000) { s += char(0xe0 | (n >> 12)); s += char(0x80 | ((n >> 6) & 63)); s += char(0x80 | (n & 63)); }
                else { s += char(0xf0 | (n >> 18)); s += char(0x80 | ((n >> 12) & 63)); s += char(0x80 | ((n >> 6) & 63)); s += char(0x80 | (n & 63)); }
            } else return false;
        }
        if (p == end) return false;
        ++p; return true;
    }
    bool value(Value& v, unsigned depth = 0) {
        if (depth > 24) return false;
        ws(); if (p == end) return false;
        if (*p == '"') { v.type = Value::String; return str(v.text); }
        if (*p == '{') {
            ++p; v.type = Value::Object;
            if (eat('}')) return true;
            do {
                std::string key; Value child;
                if (!str(key) || !eat(':') || !value(child, depth + 1)) return false;
                v.fields.emplace_back(std::move(key), std::move(child));
            } while (eat(','));
            return eat('}');
        }
        if (*p == '[') {
            ++p; v.type = Value::Array;
            if (eat(']')) return true;
            do {
                Value child;
                if (!value(child, depth + 1)) return false;
                v.items.push_back(std::move(child));
            } while (eat(','));
            return eat(']');
        }
        const auto literal = [&](const char* word) {
            const size_t n = std::char_traits<char>::length(word);
            if (size_t(end - p) < n || std::string(p, n) != word) return false;
            p += n; return true;
        };
        if (*p == 't' && literal("true")) { v.type = Value::Bool; v.boolean = true; return true; }
        if (*p == 'f' && literal("false")) { v.type = Value::Bool; return true; }
        if (*p == 'n' && literal("null")) return true;
        const bool negative = *p == '-';
        if (negative && ++p == end) return false;
        if (*p < '0' || *p > '9') return false;
        bool integer = !negative, overflow = false;
        while (p != end && *p >= '0' && *p <= '9') {
            const unsigned digit = unsigned(*p++ - '0');
            if (v.number > (UINT64_MAX - digit) / 10) overflow = true;
            else if (!overflow) v.number = v.number * 10 + digit;
        }
        if (p != end && *p == '.') {
            integer = false; ++p;
            if (p == end || *p < '0' || *p > '9') return false;
            while (p != end && *p >= '0' && *p <= '9') ++p;
        }
        if (p != end && (*p == 'e' || *p == 'E')) {
            integer = false; ++p;
            if (p != end && (*p == '+' || *p == '-')) ++p;
            if (p == end || *p < '0' || *p > '9') return false;
            while (p != end && *p >= '0' && *p <= '9') ++p;
        }
        if (integer && !overflow) v.type = Value::Number;
        return true;
    }
};
inline bool Parse(const std::string& text, Value& out) {
    Reader reader{text.data(), text.data() + text.size()};
    if (!reader.value(out)) return false;
    reader.ws(); return reader.p == reader.end;
}
inline std::string Encode(const std::string& s) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : s) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') out += char(c);
        else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
    }
    return out;
}
struct Game { uint64_t id; std::string name; };
struct Image { uint64_t id; std::string url, author; uint64_t width, height; };
inline std::string SearchName(const std::string& name, bool hack) {
    if (hack || name.empty()) return name;
    std::string lower;
    for (unsigned char c : name) lower += c >= 'A' && c <= 'Z' ? char(c + ('a' - 'A')) : char(c);
    if (lower == "pokemon" || lower.rfind("pokemon ", 0) == 0 ||
        lower == "pok\xc3\xa9mon" || lower.rfind("pok\xc3\xa9mon ", 0) == 0 ||
        lower == "pok\xc3\x89mon" || lower.rfind("pok\xc3\x89mon ", 0) == 0) return name;
    return "Pokemon " + name;
}
inline bool Request(const std::string& key, const std::string& endpoint, Value& response, std::string& error) {
    if (!SteamGridKey::Valid(key)) { error = "NO VALID STEAMGRIDDB KEY"; return false; }
    Achievements::HttpCall req;
    req.url = "https://www.steamgriddb.com/api/v2/" + endpoint;
    req.headers.push_back("Authorization: Bearer " + key);
    req.followRedirects = false; req.timeout = 15; req.limit = 1024 * 1024;
    int status = 0; std::string body, network;
    if (!Achievements::HttpRequest(req, status, body, network)) { error = "STEAMGRIDDB CONNECTION FAILED"; return false; }
    if (status != 200) { error = "STEAMGRIDDB HTTP " + std::to_string(status); return false; }
    Value root;
    if (!Parse(body, root)) { error = "INVALID STEAMGRIDDB RESPONSE"; return false; }
    const Value* success = root.get("success");
    const Value* data = root.get("data");
    if (!success || success->type != Value::Bool || !success->boolean || !data || data->type != Value::Array) {
        error = "STEAMGRIDDB DID NOT RETURN A LIST"; return false;
    }
    response = *data; return true;
}
inline bool Search(const std::string& key, const std::string& query, std::vector<Game>& games, std::string& error) {
    games.clear();
    if (query.empty() || query.size() > 100) { error = "INVALID GAME NAME"; return false; }
    Value data;
    if (!Request(key, "search/autocomplete/" + Encode(query), data, error)) return false;
    for (const Value& item : data.items) {
        const Value *id = item.get("id"), *name = item.get("name");
        if (id && id->type == Value::Number && id->number && name && name->type == Value::String && !name->text.empty())
            games.push_back({id->number, name->text});
        if (games.size() == 40) break;
    }
    return true;
}
inline bool Grids(const std::string& key, uint64_t game, std::vector<Image>& images, std::string& error) {
    images.clear();
    if (!game) { error = "INVALID GAME"; return false; }
    Value data;
    if (!Request(key, "grids/game/" + std::to_string(game) + "?nsfw=false&humor=false", data, error)) return false;
    for (const Value& item : data.items) {
        const Value *id = item.get("id"), *url = item.get("url"), *author = item.get("author"),
                    *width = item.get("width"), *height = item.get("height");
        const Value* name = author ? author->get("name") : nullptr;
        if (id && id->type == Value::Number && id->number && url && url->type == Value::String &&
            (url->text.rfind("https://cdn2.steamgriddb.com/", 0) == 0 || url->text.rfind("https://cdn.steamgriddb.com/", 0) == 0))
            images.push_back({id->number, url->text, name && name->type == Value::String ? name->text : "Unknown",
                              width && width->type == Value::Number ? width->number : 0,
                              height && height->type == Value::Number ? height->number : 0});
        if (images.size() == 40) break;
    }
    return true;
}
inline bool Download(const Image& image, std::string& bytes, std::string& error) {
    if (image.url.rfind("https://cdn2.steamgriddb.com/", 0) != 0 && image.url.rfind("https://cdn.steamgriddb.com/", 0) != 0) {
        error = "UNTRUSTED IMAGE ADDRESS"; return false;
    }
    Achievements::HttpCall req; req.url = image.url; req.followRedirects = false; req.timeout = 20; req.limit = 8u << 20;
    int status = 0; std::string network;
    if (!Achievements::HttpRequest(req, status, bytes, network) || status != 200) {
        error = "COULD NOT DOWNLOAD THE IMAGE"; return false;
    }
    return true;
}
}
