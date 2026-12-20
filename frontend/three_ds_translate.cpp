#include "three_ds_translate.h"

#include "translate.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <limits>
#include <memory>
#include <sys/stat.h>
#include <vector>

namespace FullDex3ds {
namespace {
using File = std::unique_ptr<FILE, decltype(&fclose)>;

bool Read(const std::string& path, std::vector<uint8_t>& bytes, size_t maximum)
{
    File f(fopen(path.c_str(), "rb"), &fclose);
    if (!f || fseek(f.get(), 0, SEEK_END)) return false;
    const long n = ftell(f.get());
    if (n <= 0 || static_cast<unsigned long>(n) > maximum || fseek(f.get(), 0, SEEK_SET)) return false;
    bytes.resize(static_cast<size_t>(n));
    return fread(bytes.data(), 1, bytes.size(), f.get()) == bytes.size();
}

uint32_t Word(const std::vector<uint8_t>& data, size_t at)
{
    return uint32_t(data[at]) | uint32_t(data[at + 1]) << 8 |
           uint32_t(data[at + 2]) << 16 | uint32_t(data[at + 3]) << 24;
}
}

static bool TranslateData(const TranslationRequest& r, const std::vector<uint8_t>& code,
                          const std::vector<uint8_t>& header, std::string& error)
{
    error.clear();
    if (r.progress) r.progress->store(0);
    if (r.outputPath.empty() || !r.interfaceHash ||
        r.threads < 1 || r.threads > 8)
        return error = "Invalid translation request or missing runtime interface hash", false;
    // Preserve existing modules, even on a later translation or filesystem failure.
    struct stat st;
    if (stat(r.outputPath.c_str(), &st) == 0 || errno != ENOENT)
        return error = "Output already exists or cannot be checked", false;
    const std::string temporary = r.outputPath + ".tmp";
    if (stat(temporary.c_str(), &st) == 0 || errno != ENOENT)
        return error = "Temporary output already exists or cannot be checked", false;
    if (r.outputPath == r.codePath || r.outputPath == r.exheaderPath || r.outputPath == r.romfsPath ||
        temporary == r.codePath || temporary == r.exheaderPath || temporary == r.romfsPath)
        return error = "Output must not be an input", false;

    if (code.empty() || code.size() > 256u * 1024u * 1024u || header.size() < 0x40)
        return error = "Invalid prepared code or exheader", false;

    translator::Source s;
    s.code = code.data(); s.code_size = static_cast<uint32_t>(code.size());
    s.text = Word(header, 0x10); s.text_pages = Word(header, 0x14); s.text_size = Word(header, 0x18);
    s.ro = Word(header, 0x20); s.ro_size = Word(header, 0x28);
    s.data = Word(header, 0x30); s.data_size = Word(header, 0x38);
    const uint64_t textEnd = uint64_t(s.text) + s.text_size;
    const uint64_t roEnd = uint64_t(s.ro) + s.ro_size;
    const uint64_t dataEnd = uint64_t(s.data) + s.data_size;
    if (!s.text_size || (s.text & 3) || (s.text_size & 3) || !s.text_pages ||
        uint64_t(s.text_pages) * 4096 < s.text_size || s.text_size > code.size() ||
        textEnd > s.ro || roEnd > s.data || dataEnd > uint64_t(UINT32_MAX))
        return error = "Prepared code and exheader have invalid segment ranges", false;

    File romfs(nullptr, &fclose);
    if (!r.romfsPath.empty()) {
        romfs.reset(fopen(r.romfsPath.c_str(), "rb"));
        if (!romfs) return error = "Cannot open RomFS", false;
        s.romfs = {romfs.get(), r.romfsOffset};
    }
    translator::Options options;
    options.interface_hash = r.interfaceHash;
    options.threads = r.threads;
    options.progress = r.progress;
    translator::Report report;
    try {
        return translator::translate(s, r.outputPath, options, report, error);
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

bool TranslatePrepared(const TranslationRequest& r, std::string& error)
{
    std::vector<uint8_t> code, header;
    if (!Read(r.codePath, code, 256u * 1024u * 1024u))
        return error = "Cannot read prepared code", false;
    if (!Read(r.exheaderPath, header, 1024u * 1024u))
        return error = "Cannot read prepared exheader", false;
    return TranslateData(r, code, header, error);
}

bool TranslateCartridge(const TranslationRequest& r, const CartridgeData& data, std::string& error)
{
    if (r.romfsPath.empty() || r.romfsPath != data.sourcePath ||
        r.romfsOffset != data.romfsOffset || !data.romfsSize)
        return error = "The cartridge RomFS is missing or does not match", false;
    return TranslateData(r, data.code, data.exheader, error);
}
}
