"""Release guards for Switch 2-only on-device 3DS preparation."""
from pathlib import Path
import subprocess
import unittest

ROOT = Path(__file__).resolve().parents[1]


class Switch3dsScopeTests(unittest.TestCase):
    def test_player_build_rejects_switch1(self):
        result = subprocess.run(
            ["bash", str(ROOT / "tools/switch/build_player.sh"), "switch"],
            text=True, capture_output=True,
        )
        self.assertEqual(result.returncode, 2)
        self.assertIn("switch2", result.stderr)

    def test_switch1_package_does_not_build_3ds_player(self):
        script = (ROOT / "tools/switch/build_game.sh").read_text()
        branch = script[script.index('say "Compiling for the Switch"'):
                        script.index("\n    ;;\nsoulsilver)")]
        self.assertIn("bash tools/switch/build_player.sh switch2", branch)
        switch1 = branch[branch.index("# Restore the original Switch 1 distribution"):]
        self.assertNotIn("build_player.sh", switch1)
        self.assertNotIn("fulldex-3ds-player.nro", switch1)

    def test_cmake_refuses_switch1_translator(self):
        text = (ROOT / "CMakeLists.txt").read_text()
        self.assertIn("if(SSR_SWITCH AND NOT SSR_SWITCH2 AND SSR_3DS_TRANSLATOR)", text)
        self.assertIn('message(FATAL_ERROR "On-device 3DS preparation is only supported on Switch 2")', text)


if __name__ == "__main__":
    unittest.main()
