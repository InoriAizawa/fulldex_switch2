#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "launcher.h"
#include <cassert>
#include <filesystem>

int main(int argc, char** argv)
{
    assert(argc == 3);
    namespace fs = std::filesystem;
    const fs::path folder = argv[1], art = argv[2];
    fs::create_directories(folder / "saves");
    fs::create_directories(folder / "icons");
    std::vector<unsigned char> image;
    std::vector<uint32_t> expected;
    assert(Launcher::ReadFile((art / "emerald.jpg").string(), image));
    assert(Launcher::LoadArt(image.data(), image.size(), expected));
    for (const char* name : {"firered.jpg", "leafgreen.jpg", "ruby.jpg", "sapphire.jpg"})
    {
        std::vector<uint32_t> decoded;
        assert(Launcher::ReadFile((art / name).string(), image));
        assert(Launcher::LoadArt(image.data(), image.size(), decoded));
        assert(decoded.size() == expected.size());
    }
    Launcher::Game game;
    game.platform = Launcher::GBA;
    game.rom = (folder / "test.gba").string();
    game.folder = (folder / "saves").string();
    game.code = "BPEE";
    game.art = expected;
    // A generic image in the shared saves folder must not replace the GBA cover.
    fs::copy_file(art / "firered.jpg", folder / "saves/icon.jpg");
    Launcher::FindArt(game, folder.string());
    assert(game.art == expected);
    // A cover next to the ROM is a deliberate user override.
    fs::copy_file(art / "ruby.jpg", folder / "test.jpg");
    Launcher::FindArt(game, folder.string());
    assert(Launcher::ReadFile((art / "ruby.jpg").string(), image));
    assert(Launcher::LoadArt(image.data(), image.size(), expected));
    assert(game.art == expected);
    // A cover named for the game code has priority over a ROM-side cover.
    fs::copy_file(art / "sapphire.jpg", folder / "icons/BPEE.jpg");
    Launcher::FindArt(game, folder.string());
    assert(Launcher::ReadFile((art / "sapphire.jpg").string(), image));
    assert(Launcher::LoadArt(image.data(), image.size(), expected));
    assert(game.art == expected);
}
