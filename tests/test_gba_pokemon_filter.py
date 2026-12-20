from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]

class GbaPokemonFilterTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which("c++"), "C++ compiler required")
    def test_filter_restored_and_rom_headers(self):
        source = (ROOT / "gba/frontend/main.cpp").read_text()
        start = source.index("static bool LooksLikePokemon(")
        end = source.index("\nstd::vector<ListGame> Find(", start)
        function = source[start:end]
        self.assertIn(
            'if (!g.known && g.patch.empty() && g.ips.empty() && !LooksLikePokemon(g.rom)) continue;',
            source[end:])
        self.assertNotIn("[gba-diag] allowing non-Pokemon GBA", source)
        program = r'''
#include <cassert>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>
namespace Games {
const char* PatchForCode(const std::string& code) {
    return code == "BPEE" || code == "BPRE" ? "pokemon" : nullptr;
}
}
''' + function + r'''
void make(const char* file, const char* title, const char* code) {
    unsigned char h[0xB0] = {};
    memcpy(h + 0xA0, title, strlen(title));
    memcpy(h + 0xAC, code, 4);
    FILE* f = fopen(file, "wb"); assert(f); assert(fwrite(h, 1, sizeof h, f) == sizeof h); fclose(f);
}
int main(int argc, char** argv) {
    assert(argc == 2);
    std::string p = std::string(argv[1]) + "/rom.gba";
    make(p.c_str(), "WARIOLAND4", "AWRE"); assert(!LooksLikePokemon(p));
    make(p.c_str(), "POKEMON EMER", "BPEE"); assert(LooksLikePokemon(p));
    make(p.c_str(), "SOME HACK", "BPRE"); assert(LooksLikePokemon(p));
    make(p.c_str(), "PINBALL", "BPPE"); assert(LooksLikePokemon(p));
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            (tmp / "test.cpp").write_text(program)
            subprocess.run(["c++", "-std=c++17", str(tmp / "test.cpp"), "-o", str(tmp / "test")], check=True)
            subprocess.run([str(tmp / "test"), str(tmp)], check=True)
