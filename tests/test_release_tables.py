"""ROM-free release table generation and entry-point checks."""
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class ReleaseTableTests(unittest.TestCase):
    def test_address_only_tables_are_deterministic(self):
        with tempfile.TemporaryDirectory(prefix="fulldex-release-tables-") as tmp:
            outputs = [Path(tmp) / "first", Path(tmp) / "second"]
            for out in outputs:
                subprocess.run(
                    ["bash", str(ROOT / "tools/release/prepare_tables.sh"), str(out)],
                    cwd=ROOT, check=True, capture_output=True, text=True,
                )
            files = sorted(p.name for p in outputs[0].iterdir())
            self.assertEqual(files, sorted(p.name for p in outputs[1].iterdir()))
            self.assertIn("sources.cmake", files)
            self.assertIn("rc_portable.cpp", files)
            self.assertFalse(any(re.fullmatch(r"rc_\d+\.cpp", n) for n in files))
            for name in files:
                self.assertEqual((outputs[0] / name).read_bytes(),
                                 (outputs[1] / name).read_bytes(), name)
            sources = (outputs[0] / "sources.cmake").read_text()
            self.assertNotRegex(sources, r"rc_\d+\.cpp")

    def test_release_entry_points_reject_rom_arguments(self):
        for script, args in [
            ("tools/pc/build_all.sh", ["linux", "not-a-rom.nds"]),
            ("tools/android/build_all.sh", ["not-a-rom.nds"]),
            ("tools/android/build_all_daisytest.sh", ["not-a-rom.nds"]),
            ("tools/android/build_all_launchertest.sh", ["not-a-rom.nds"]),
            ("tools/android/build_all_reviewtest.sh", ["not-a-rom.nds"]),
        ]:
            result = subprocess.run(["bash", str(ROOT / script), *args], cwd=ROOT,
                                    capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0, script)
            self.assertIn("no ROM", result.stderr, script)


if __name__ == "__main__":
    unittest.main()
