"""Plain color names: complete, readable and display only."""
import copy
import ctypes
import json
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from PIL import Image, ImageFont

import test_native_ui
from screen_look import NEW_LOOK, at

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "backend"))
import model


def presets():
    source = (ROOT / "src/views.c").read_text()
    block = source.split("static const char *const colors[] = {", 1)[1].split("};", 1)[0]
    return re.findall(r'"([0-9A-F]{6})"', block)


def references():
    rows = re.findall(r'^COLOR\((\w+), "([^"]+)", 0x([0-9A-F]{6})\)$',
                      (ROOT / "src/color_names.def").read_text(), re.M)
    return [(family, name, rgb) for family, name, rgb in rows]


@unittest.skipUnless(shutil.which("cc"), "requires a host C compiler")
class ColorNames(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        library = Path(cls.tmp.name) / "color_names.so"
        subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-shared", "-fPIC",
                        str(ROOT / "src/color_names.c"), "-lm", "-o", str(library)], check=True)
        cls.lib = ctypes.CDLL(str(library))
        cls.lib.color_name.argtypes = [ctypes.c_char_p]
        cls.lib.color_name.restype = ctypes.c_char_p
        cls.lib.color_compare.argtypes = [ctypes.c_char_p, ctypes.c_char_p]

    def name(self, value):
        return self.lib.color_name(None if value is None else value.encode()).decode()

    def test_every_preset_has_its_own_name(self):
        names = [self.name(rgb) for rgb in presets()]
        self.assertEqual(len(names), 18)
        self.assertEqual(len(set(names)), 18, names)

    def test_pairs_red_green_colorblind_people_confuse_are_called_out(self):
        for wanted, actual in (("2242C7", "5035CE"), ("1E60E0", "7E57C2"), ("0A2989", "3A1050"),
                               ("F7E840", "F39C12"), ("E0B020", "F39C12"), ("4B6120", "6F4A2F"),
                               ("5C5A1E", "7A4B1E"), ("9A3324", "7A4B1E"), ("5C5A1E", "4B6120"),
                               ("0000FF", "800080")):
            self.assertEqual(self.compare(wanted, actual), "different", (wanted, actual))
            self.assertEqual(self.compare(actual, wanted), "different", (actual, wanted))
        # Two shades of one color stay quiet.
        for wanted, actual in (("0000FF", "1E88E5"), ("FFFF00", "F7E840"), ("8B4513", "7B4B2A")):
            self.assertNotEqual(self.compare(wanted, actual), "different", (wanted, actual))

    def test_references_name_themselves(self):
        rows = references()
        self.assertEqual(len({rgb for _, _, rgb in rows}), len(rows))
        for _, name, rgb in rows:
            self.assertEqual(self.name(rgb), name, rgb)

    def test_names_are_plain_for_familiar_filament_colors(self):
        for rgb, expected in (("9A3324", "Dark red"), ("5C5A1E", "Olive"), ("7A4B1E", "Brown"),
                              ("4B6120", "Dark green"), ("1E88E5", "Blue"), ("F5F5F5", "White"),
                              ("222222", "Black"), ("90CAF9", "Light blue"), ("F39C12", "Orange")):
            self.assertEqual(self.name(rgb), expected)
            self.assertEqual(self.name("#" + rgb.lower()), expected)

    def test_the_whole_color_space_has_a_name(self):
        for r in range(0, 256, 17):
            for g in range(0, 256, 17):
                for b in range(0, 256, 17):
                    self.assertTrue(self.name("%02X%02X%02X" % (r, g, b)))

    def test_missing_translucent_and_multicolor_values_have_no_name(self):
        for value in (None, "", "#", "FFF", "GG0000", "FF000080", "#FFFFFF00", "0FF0000",
                      "FF0000,0000FF", "red", " FF0000", "FF 000"):
            self.assertEqual(self.name(value), "", value)

    def compare(self, wanted, actual):
        values = [None if v is None else v.encode() for v in (wanted, actual)]
        return ("unknown", "match", "near", "different")[self.lib.color_compare(*values)]

    def test_clear_mismatches(self):
        for wanted, actual in (("FF8000", "9A3324"), ("0000FF", "4B6120"), ("FF0000", "008000"),
                               ("FFFFFF", "000000"), ("FF0000", "FF70B0"), ("7A4B1E", "4B6120"),
                               ("FF8000", "FFD700"), ("0A2989", "000000"), ("0000FF", "90CAF9")):
            self.assertEqual(self.compare(wanted, actual), "different", (wanted, actual))
            self.assertEqual(self.compare(actual, wanted), "different", (actual, wanted))

    def test_slicer_defaults_and_shades_do_not_raise_false_alarms(self):
        for wanted, actual in (("0000FF", "1E88E5"), ("00FF00", "008000"), ("00FF00", "4CAF50"),
                               ("FF0000", "9A3324"), ("00FFFF", "00A6A6"), ("808080", "C0C0C0"),
                               ("008000", "1F4D2B"), ("9E007E", "D15AA5"), ("000000", "3C3C3C"),
                               ("800080", "9E007E"), ("FFFFFF", "C0C0C0")):
            self.assertEqual(self.compare(wanted, actual), "near", (wanted, actual))

    def test_matches_share_a_name_and_are_close(self):
        for wanted, actual in (("9A3324", "9A3324"), ("FF8000", "F39C12"), ("FF0000", "E34C55"),
                               ("FFFFFF", "F5F5F5"), ("000000", "222222"), ("#FF8000", "ff8000")):
            self.assertEqual(self.compare(wanted, actual), "match", (wanted, actual))

    def test_limits_sit_between_close_measurements(self):
        # Same family: green 34.5 and light blue 48.3, either side of the limit.
        self.assertEqual(self.compare("00FF00", "008000"), "near")
        self.assertEqual(self.compare("90CAF9", "0000FF"), "different")

    def test_unknown_colors_never_warn(self):
        for value in (None, "", "FF000080", "FF0000,0000FF", "none"):
            self.assertEqual(self.compare(value, "FF0000"), "unknown")
            self.assertEqual(self.compare("FF0000", value), "unknown")

    def test_names_fit_a_picker_tile_and_a_spool_tile(self):
        for size, width in ((16, 98), (18, 119)):
            font = ImageFont.truetype(str(ROOT / "assets/LiberationSans-Regular.ttf"), size)
            for _, name, _ in references():
                self.assertLess(font.getlength(name) + 2, width, name)


class NamesAreDisplayOnly(unittest.TestCase):
    """Matching keeps using RGB values: names, even equal ones, change nothing."""

    def status(self, colors):
        return {"k2_cfs": {"fitted": True, "online": True, "active_slot": ""},
                "hark_cfs_slots": {"slots": {
                    slot: {"loaded": True, "type": "PLA", "color": color}
                    for slot, color in zip("ABCD", colors)}}}

    def test_suggestions_still_use_the_nearest_rgb_value(self):
        status = self.status(("9A3324", "5C5A1E", "7A4B1E", "4B6120"))
        files = [{"tool": i, "type": "PLA", "colour": color}
                 for i, color in enumerate(("9A3324", "4B6120", "FF8000", "0000FF"))]
        before = copy.deepcopy((status, files))
        self.assertEqual(model.suggest_mapping(files, status),
                         {"0": "A", "1": "D", "2": "A", "3": "D"})
        self.assertEqual((status, files), before)

    def test_refill_needs_equal_rgb_values_not_equal_names(self):
        # 8B4513 and 7A4B1E are both shown as Brown.
        self.assertEqual(model.refill_groups(self.status(("8B4513", "7A4B1E", "8B4513", "FFFFFF"))),
                         [["A", "C"]])


@unittest.skipUnless(test_native_ui.BINARY.exists(), "Build the native application before UI tests")
class NamedFilamentScreens(unittest.TestCase):
    setUp = test_native_ui.NativeUI.setUp
    render = test_native_ui.NativeUI.render

    def screen(self):
        return Image.open(self.path / "screen.ppm").convert("RGB")

    def differs(self, first, second, area):
        return first.crop(area).tobytes() != second.crop(area).tobytes()

    def test_picker_marks_only_the_selected_color(self):
        steps = ["edit_slot", "route:colors", "color:FF8000", "route:colors"]
        items, _ = self.render("filament", steps)
        image = self.screen()
        for item in items:
            if item["action"].startswith("color:"):
                x, y, w, _ = item["rect"]
                # The light disc around the check, left of the mark itself.
                marked = image.getpixel(at((x + 69, y + 19), (x + w // 2 - 9, y + 30))) == at((240, 243, 247), (255, 255, 255))
                expected = item["action"] == "color:FF8000"
                if item["action"] != "color:FFFFFF":
                    self.assertEqual(marked, expected, item["action"])

    def test_saved_color_is_the_code_never_the_name(self):
        steps = ["edit_slot", "route:colors", "color:C12E1F", "save_slot"]
        _, commands = self.render("filament", steps)
        self.assertEqual(commands[-1]["record"]["color"], "C12E1F")
        self.assertNotIn("Dark red", json.dumps(commands))

    def test_spool_tile_and_choice_show_a_name_for_a_known_color_only(self):
        named = copy.deepcopy(self.data)
        for slot in named["slots"]:
            slot["color"] = "9A3324"
        self.render("filament", data=named)
        first = self.screen()
        for slot in named["slots"]:
            slot["color"] = "7A4B1E"
        self.render("filament", data=named)
        # Text below the reel in slot A, away from the colored reel itself.
        self.assertTrue(self.differs(first, self.screen(), (106, 208, 224, 232)))
        for broken in ("", "FF000080", "FF0000,0000FF"):
            for slot in named["slots"]:
                slot["color"] = broken
            items, commands = self.render("filament", data=named)
            self.assertTrue(any(i["action"] == "slot:A" for i in items))
            self.assertEqual(commands, [])

    def test_wide_material_and_color_names_stay_inside_their_tile(self):
        data = copy.deepcopy(self.data)
        for slot in data["slots"]:
            slot.update(color="A8CC20", type="PAHT-CF REINFORCED", rfid_identified=True)
        self.render("filament", data=data)
        image = self.screen()
        for gap in at(((227, 90, 235, 326), (360, 90, 368, 326), (493, 90, 501, 326)),
                      ((225, 90, 235, 362), (366, 90, 376, 362), (507, 90, 517, 362))):
            self.assertEqual(len(image.crop(gap).getcolors()), 1)
        # A long material stays on one line, clear of the nozzle marker below it.
        if NEW_LOOK:  # The material under the color name, and only shading below it.
            below = image.crop((526, 284, 640, 298)).convert("L").getextrema()
            self.assertLess(below[1] - below[0], 12)
        else:
            self.assertEqual(len(image.crop((372, 256, 489, 262)).getcolors()), 1)

    def print_start(self, wanted, actual):
        data = copy.deepcopy(self.data)
        data["metadata"]["filaments"] = [{"tool": 0, "type": "PLA", "colour": wanted}]
        for slot in data["slots"]:
            slot["color"] = actual
        _, commands = self.render("file", ["review_mapping", "start_print"], data=data)
        self.assertEqual(commands, [{"action": "start", "path": "part.gcode",
                                     "mapping": {"0": "D"}, "calibrate": False}])
        self.render("file", ["review_mapping"], data=data)
        image = self.screen()
        # An amber header, or a bright frame around the spool.
        amber = image.getpixel(at((600, 25), (600, 89))) == at((230, 167, 94), (255, 255, 255))
        mark = image.crop(at((405, 55, 440, 90), (400, 110, 432, 150)))
        return amber, mark.tobytes()

    def test_clear_color_mismatch_warns_and_still_starts(self):
        warned, warning = self.print_start("FF8000", "9A3324")
        self.assertTrue(warned)
        matched, check = self.print_start("9A3324", "9A3324")
        near, arrow = self.print_start("0000FF", "1E88E5")
        self.assertFalse(matched or near)
        self.assertEqual(len({warning, check, arrow}), 3)

    def test_missing_print_color_is_quiet_and_still_starts(self):
        near = self.print_start("0000FF", "1E88E5")
        for wanted in ("", "FF000080", "FF0000;0000FF"):
            self.assertEqual(self.print_start(wanted, "9A3324"), near)

    def test_choices_say_when_no_loaded_spool_is_close(self):
        def note(wanted, colors):
            data = copy.deepcopy(self.data)
            data["metadata"]["filaments"][0]["colour"] = wanted
            for slot, color in zip((s for s in data["slots"] if s["slot"] != "E"), colors):
                slot["color"] = color
            self.render("file", ["review_mapping", "mapping_pick:0"], data=data)
            return len(self.screen().crop(at((165, 62, 560, 84), (100, 380, 600, 460))).getcolors(10000)) > at(1, 60)

        dark = ("9A3324", "5C5A1E", "7A4B1E", "4B6120")
        self.assertTrue(note("FF8000", dark))
        self.assertFalse(note("9A3324", dark))
        self.assertFalse(note("", dark))

    def test_home_letters_stay_readable_and_follow_live_colors(self):
        data = copy.deepcopy(self.data)
        for slot in data["slots"]:
            slot["color"] = "FFFFFF"
        # Slot B's dot, inside its border.
        # The new look shows the spool in use, with its letter always on a dark hub.
        dot = at((591 + 56 + 32 + 5, 289 + 26 + 5, 591 + 56 + 32 + 23, 289 + 26 + 23),
                 (498, 310, 518, 330))
        strip = at((591, 289, 781, 369), (460, 276, 788, 364))
        self.render("home", data=data)
        light = self.screen().crop(dot)
        self.assertIn(at((0, 0, 0), (255, 255, 255)), [rgb for _, rgb in light.getcolors(1000)])
        dark = copy.deepcopy(data)
        for slot in dark["slots"]:
            slot["color"] = "0A2989"
        self.render("home", [{"snapshot": dark}], data)
        patched = self.screen()
        self.assertIn(at((255, 255, 255), (255, 255, 255)), [rgb for _, rgb in patched.crop(dot).getcolors(1000)])
        self.render("home", data=dark)
        self.assertEqual(patched.crop(strip).tobytes(),
                         self.screen().crop(strip).tobytes())

    def test_empty_slots_keep_their_letter(self):
        data = copy.deepcopy(self.data)
        for slot in data["slots"]:
            if slot["slot"] == "B":
                slot.update(loaded=False, color="")
        self.render("home", data=data)
        self.assertGreater(len(self.screen().crop(at((684, 320, 702, 338), (578, 312, 596, 328))).getcolors(1000)), 1)

    def test_highlight_colors_are_named_and_the_choice_is_marked(self):
        colors = ("#3d8bfd", "#d9434a", "#f39c12", "#27ae60", "#8e44ad", "#d9dfe8")
        for index, chosen in enumerate(colors):
            data = copy.deepcopy(self.data)
            data["prefs"]["accent"] = chosen
            items, _ = self.render("display", data=data)
            image = self.screen()
            samples = [i["rect"] for i in items if "accent" in i["action"]]
            self.assertEqual(len(samples), 6)
            for position, (x, y, w, h) in enumerate(samples):
                self.assertGreater(len(image.crop((x, y + h + 6, x + w, y + h + 28)).getcolors(1000)), 1)
                if colors[position] != "#d9dfe8":
                    disc = image.getpixel(at((x + w - 28, y + 19), (x + w // 2 - 9, y + 36)))
                    self.assertEqual(disc == at((240, 243, 247), (255, 255, 255)), position == index)


if __name__ == "__main__":
    unittest.main()
