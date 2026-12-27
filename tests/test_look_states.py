"""States of the new look that a list of actions does not show: words, and that they can be read."""
import json
import re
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

    def accent(self, picture, box):
        """How much of a place has the highlight color, which only the main button is filled with."""
        crop = picture.crop(box)
        return sum(b > 200 and r < 130 for r, g, b in crop.getdata()) / (crop.width * crop.height)

    def test_print_looks_locked_exactly_when_the_backend_would_refuse_it(self):
        locked = set()
        for entry in screens.SCREENS:
            if entry["group"] != "Home" or entry["do"]:
                continue
            data = screens.prepare(entry)[1]
            if data["status"].get("print_stats", {}).get("state") in ("printing", "paused"):
                continue
            with self.subTest(entry["name"]):
                allowed = data["availability"]["start"]["enabled"] and data["availability"]["home_files"]["enabled"]
                bright = self.accent(screens.draw(entry, BUILDS), (630, 382, 782, 462)) > .5
                self.assertEqual(bright, allowed)
                locked |= {entry["name"]} if not allowed else set()
        self.assertLessEqual({"homing", "motors starting", "CFS starting"}, locked)

    def test_the_bright_button_never_loses_anything(self):
        losing = ("confirmed", "update_confirm", "skip_confirm", "first_run:skip_confirm")
        harmless = {"Save configuration", "Start a calibration", "Load from the spool holder", "Join an open network",
                    "Change the boot firmware", "Release after an unfinished cut", "Before calibration, mods changed"}
        checked = 0
        for entry in screens.SCREENS:
            if entry["bed"] or entry["group"] not in ("Dialogs", "During a print", "First setup"):
                continue
            picture, items = self.items(entry["case"], entry["page"], entry["do"], entry["change"])
            for item in items:
                if item["action"] not in losing or not item["enabled"]:
                    continue
                with self.subTest(entry["name"]):
                    x, y, w, h = item["rect"]
                    self.assertEqual(self.accent(picture, (x, y, x + w, y + h)) > .5, entry["name"] in harmless)
                    checked += entry["name"] not in harmless
        self.assertGreater(checked, 14)

    def test_every_spool_on_home_has_the_name_of_its_color(self):
        # Two reds that are drawn alike in gray have the same name; red and green have not.
        def names(color):
            picture, _ = self.items("idle", "home", change={"slots/1/color": color})
            return picture.crop((534, 276 + 62, 616, 276 + 86)).tobytes()
        self.assertEqual(names("E04E57"), names("E0505A"))
        self.assertNotEqual(names("E04E57"), names("4F9F73"))

    def test_the_status_in_the_left_bar_is_one_word_that_fits(self):
        from PIL import ImageFont
        font = ImageFont.truetype(str(ROOT / "assets/look/InterTight-SemiBold.ttf"), 18)
        table = dict(re.findall(r'STATUS_WORD\("([^"]+)", "([^"]+)"\)', (ROOT / "src/look/icons.def").read_text()))
        source = (ROOT / "src/ui.c").read_text()
        captions = set(re.findall(r'\{"[a-z_]+", "([A-Z][^"]*)"\}', source[source.index("activities[] ="):
                                                                        source.index("activity_spec(")]))
        captions |= set(re.findall(r'"([A-Z][^"]*)"', source[source.index("const char *caption = cable"):
                                                             source.index("lv_obj_t *control =\n")]))
        captions |= set(re.findall(r'POLICY\(\w+, (?:PROGRESS|WARNING), "([^"]+)"',
                                   (ROOT / "src/presentation_policy.def").read_text()))
        self.assertGreater(len(captions), 35)
        self.assertEqual(captions - set(table), set())
        for word in table.values():
            self.assertNotIn(" ", word)
            self.assertLessEqual(font.getlength(word), 75, word)

    def test_a_stop_has_the_title_of_what_happened(self):
        head = (170, 16, 780, 72)
        titles = {name: screens.draw(screen("Problems", name), BUILDS).crop(head).tobytes() for name in (
            "Printer stopped, motor, with a place", "Printer stopped, fan", "Restart failed", "Cable fault")}
        self.assertEqual(titles["Printer stopped, fan"], titles["Printer stopped, motor, with a place"])
        self.assertEqual(len(set(titles.values())), 3)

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
