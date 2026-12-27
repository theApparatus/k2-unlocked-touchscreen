"""States of the new look that a list of actions does not show: words, and that they can be read."""
import json
import sys
import tempfile
import unittest
from pathlib import Path

from screen_look import NEW_LOOK, ROOT

sys.path.insert(0, str(ROOT / "developer-tools"))
import screens  # noqa: E402

try:
    from PIL import Image  # noqa: F401
except ImportError:
    Image = None
BUILDS = {"host": ROOT / "out/host", "bed": ROOT / "out/bed"}


def screen(group, name):
    return next(s for s in screens.SCREENS if (s["group"], s["name"]) == (group, name))


@unittest.skipUnless(NEW_LOOK and Image and (BUILDS["host"] / "k2-unlocked-screen").exists(),
                     "Needs the new look, Pillow and a host build")
class StateTests(unittest.TestCase):
    def items(self, case, page, do=(), change=None):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "items.json"
            picture = screens.draw(dict(case=case, page=page, do=list(do), change=change or {},
                                        bed=False), BUILDS, geometry=path)
            self.assertNotIsInstance(picture, str, picture)
            return picture, json.loads(path.read_text())

    def test_every_listed_screen_can_be_drawn(self):
        names = [screens.file_name(s) for s in screens.SCREENS]
        self.assertEqual(len(names), len(set(names)))
        for entry in screens.SCREENS:
            if entry["bed"]:
                continue
            with self.subTest(entry["group"] + ": " + entry["name"]):
                picture = screens.draw(entry, BUILDS)
                self.assertNotIsInstance(picture, str, picture)
                self.assertEqual(picture.size, (800, 480))

    def differs(self, one, other, box):
        self.assertNotEqual(screens.draw(screen("Home", one), BUILDS).crop(box).tobytes(),
                            screens.draw(screen("Home", other), BUILDS).crop(box).tobytes())

    def test_home_tells_how_a_print_ended_and_what_runs(self):
        panel = (450, 14, 780, 160)
        for one, other in (("print finished", "print canceled"),
                           ("print canceled", "print ended in an error"),
                           ("ready", "homing"), ("ready", "motors starting")):
            with self.subTest(one=one, other=other):
                self.differs(one, other, panel)

    def actions(self, group, name):
        entry = screen(group, name)
        return {i["action"]: i["enabled"] for i in self.items(
            entry["case"], entry["page"], entry["do"], entry["change"])[1] if i["action"]}

    def test_a_cable_fault_is_explained_at_once(self):
        after_restart = self.actions("Home", "cable fault after a restart")
        self.assertIn("route:printer_status", after_restart)  # Not "Initializing motors" for two minutes
        for page in ("move", "filament", "calibration"):
            self.assertFalse(after_restart.get(f"route:{page}", False), page)
        for name in ("Cable fault after a restart", "Cable fault"):
            self.assertNotEqual(self.actions("Problems", name), {})
        self.assertIn("restart:firmware", self.actions("Problems", "Cable fault after a restart"))
        self.assertIn("route:printer_status", self.actions("Filament", "Filament, cable fault"))

    def test_resume_can_ask_the_driver_again_once_the_noise_ended(self):
        # The driver stops checking after ten minutes, and Resume starts it again.
        resume = json.dumps({"action": "resume"}, separators=(",", ":"))
        self.assertTrue(self.actions("Home", "paused by a cable fault, noise ended")[resume])
        # While the CFS can't be read either, it stays locked as before.
        self.assertFalse(self.actions("Home", "paused by a cable fault")[resume])

    def test_words_of_a_locked_main_button_can_be_read(self):
        for case, page, change in (("file-reading", "file", None), ("printing", "file", None)):
            picture, items = self.items(case, page, change=change)
            tile = next(i for i in items if i["action"] == "review_mapping")
            self.assertFalse(tile["enabled"])
            x, y, width, height = tile["rect"]
            area = picture.convert("L").crop((x, y, x + width, y + height))
            self.assertGreater(area.getextrema()[1], 100)


if __name__ == "__main__":
    unittest.main()
