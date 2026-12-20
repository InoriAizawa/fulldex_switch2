#include "../frontend/three_ds_browser.h"

#include <cassert>
#include <filesystem>
#include <fstream>

int main(int argc, char** argv)
{
    assert(argc == 2);
    const std::filesystem::path root(argv[1]);
    std::filesystem::create_directories(root / "folder");
    { std::ofstream(root / "game.3ds") << "fixture"; }
    { std::ofstream(root / "other.3DS") << "fixture"; }
    { std::ofstream(root / "not.3ds.txt") << "fixture"; }
    { std::ofstream(root / ".hidden.3ds") << "fixture"; }
    { std::ofstream(root / "cover.PNG") << "fixture"; }
    { std::ofstream(root / "cover.jpeg") << "fixture"; }
    std::vector<ThreeDsBrowser::Entry> entries;
    assert(ThreeDsBrowser::List(root.string(), entries));
    assert(entries.size() == 3);
    assert(entries[0].directory && entries[0].name == "folder");
    assert(entries[1].name == "game.3ds" && !entries[1].directory);
    assert(entries[2].name == "other.3DS" && !entries[2].directory);
    assert(ThreeDsBrowser::List(root.string(), entries, true));
    assert(entries.size() == 3 && entries[0].directory);
    assert(entries[1].name == "cover.PNG" && entries[2].name == "cover.jpeg");
    assert(!ThreeDsBrowser::List((root / "missing").string(), entries));
    assert(entries.empty());
}
