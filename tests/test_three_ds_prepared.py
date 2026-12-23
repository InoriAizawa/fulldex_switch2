"""ROM-free tests for identifying prepared Switch 2 3DS titles."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which("c++"), "A C++ compiler is required")
class PreparedTitleTests(unittest.TestCase):
    def test_titles_and_malformed_manifests(self):
        with tempfile.TemporaryDirectory(prefix="fulldex-prepared-") as tmp:
            exe = Path(tmp) / "prepared-test"
            subprocess.run([
                "c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                "-I" + str(ROOT / "frontend"),
                str(ROOT / "tests/test_three_ds_prepared.cpp"), "-o", str(exe),
            ], check=True)
            subprocess.run([str(exe), tmp], check=True)


if __name__ == "__main__":
    unittest.main()
