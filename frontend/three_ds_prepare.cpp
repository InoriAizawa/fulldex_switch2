#include "three_ds_prepare.h"
#include "three_ds_rom.h"
#include "three_ds_translate.h"

#include <cstdio>
#include <exception>
#include <sys/stat.h>
#include <vector>

namespace FullDex3ds {
namespace {
bool WriteNew(const std::string& path, const void* data, size_t length) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;
    const bool wrote = fwrite(data, 1, length, f) == length && fflush(f) == 0;
    const bool closed = fclose(f) == 0;
    return wrote && closed;
}
}

bool PrepareCartridge(const PrepareRequest& r, std::string& error) {
    error.clear();
    if (r.progress) r.progress->store(0);
    if (r.romPath.empty() || r.newDirectory.empty() || !r.titleId || !r.interfaceHash ||
        r.threads < 1 || r.threads > 8 || r.romPath.find_first_of("\r\n") != std::string::npos)
        return error = "Invalid preparation request", false;
    try {
        CartridgeData data;
        if (!ReadPlainCartridge(r.romPath, r.titleId, data, error)) return false;
        // mkdir is exclusive: never reuse a folder with an earlier build or save.
        if (mkdir(r.newDirectory.c_str(), 0777))
            return error = "Cannot create a new preparation directory", false;
        if (!WriteNew(r.newDirectory + "/code.bin", data.code.data(), data.code.size()) ||
            !WriteNew(r.newDirectory + "/exheader.bin", data.exheader.data(), data.exheader.size()))
            return error = "Cannot write prepared program files", false;
        TranslationRequest t;
        t.outputPath = r.newDirectory + "/code.nxm";
        t.romfsPath = r.romPath;
        t.romfsOffset = data.romfsOffset;
        t.interfaceHash = r.interfaceHash;
        t.threads = r.threads;
        t.progress = r.progress;
        if (!TranslateCartridge(t, data, error)) return false;
        // Written last: its presence marks a complete preparation, not a playable game.
        const std::string manifest = "format=1\nrom=" + r.romPath + "\nromfs_offset=" +
            std::to_string(data.romfsOffset) + "\nromfs_size=" + std::to_string(data.romfsSize) +
            "\ntitle_id=" + std::to_string(data.titleId) + "\ninterface_hash=" +
            std::to_string(r.interfaceHash) + "\n";
        if (!WriteNew(r.newDirectory + "/prepared.txt.tmp", manifest.data(), manifest.size()) ||
            rename((r.newDirectory + "/prepared.txt.tmp").c_str(), (r.newDirectory + "/prepared.txt").c_str()))
            return error = "Cannot finish the preparation manifest", false;
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}
}
