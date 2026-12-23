#include "three_ds_prepared.h"
#include <cassert>
#include <cstdio>
#include <string>

int main(int argc, char** argv)
{
    assert(argc == 2);
    const std::string path = std::string(argv[1]) + "/prepared.txt";
    const auto write = [&](const std::string& contents) {
        FILE* f = fopen(path.c_str(), "wb");
        assert(f && fwrite(contents.data(), 1, contents.size(), f) == contents.size());
        assert(fclose(f) == 0);
    };
    const char* ids[] = {"0004000000055D00", "0004000000055E00", "000400000011C400",
                         "000400000011C500", "00040000001B5000", "00040000001B5100"};
    for (const char* id : ids) {
        const auto decimal = std::to_string(strtoull(id, nullptr, 16));
        write("format=1\nrom=private.3ds\ntitle_id=" + decimal + "\n");
        assert(FullDex3ds::PreparedTitleId(path) == id);
    }
    for (const char* bad : {"format=1\n", "title_id=-1\n", "title_id=+1\n",
                            "title_id=18446744073709551616\n", "title_id=5junk\n",
                            "title_id=5\nsuffix=ok\ntitle_id=6\n"}) {
        write(bad);
        assert(FullDex3ds::PreparedTitleId(path).empty());
    }
    write("title_id=42\r\n");
    assert(FullDex3ds::PreparedTitleId(path) == "000000000000002A");
}
