"""The model on Home and on a selected file: visible for any thumbnail, and never in the way."""
import copy
import io
import json
import os
import subprocess
import sys
import unittest
from pathlib import Path
from unittest import mock

from PIL import Image, ImageColor, ImageDraw

import test_native_ui
import test_service

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "developer-tools"))
sys.path.insert(0, str(ROOT / "backend"))
import storage
from demo_snapshot import preview_case
from service import PREVIEW_SIZE

CARD = (103, 19, 573, 279)
LABELS_TOP = 247
FILE_CARD = (103, 19, 455, 380)
CARD_COLOR = (0x15, 0x1A, 0x22)
PLACEHOLDER_CARD = (0x30, 0x34, 0x3C)


def luminance(color):
    parts = [v / 3294.6 if v <= 10 else ((v / 255 + 0.055) / 1.055) ** 2.4 for v in color]
    return 0.2126 * parts[0] + 0.7152 * parts[1] + 0.0722 * parts[2]


def contrast(first, second):
    low, high = sorted((luminance(first), luminance(second)))
    return (high + 0.05) / (low + 0.05)


def part(shades, size=(300, 300), box=(60, 40, 240, 260)):
    """A three-sided block, like a slicer draws one: top, left and right."""
    image = Image.new("RGBA", size)
    draw = ImageDraw.Draw(image)
    left, top, right, bottom = box
    middle, step = (left + right) // 2, (bottom - top) // 5
    draw.polygon([(left, top + step), (middle, top), (right, top + step), (middle, top + 2 * step)],
                 fill=shades[0])
    draw.polygon([(left, top + step), (middle, top + 2 * step), (middle, bottom),
                  (left, bottom - step)], fill=shades[1])
    draw.polygon([(right, top + step), (middle, top + 2 * step), (middle, bottom),
                  (right, bottom - step)], fill=shades[2])
    return image


ORANGE = part(["#ffa040", "#e07020", "#803808"])


@unittest.skipUnless(test_native_ui.BINARY.exists(), "Build the native application before UI tests")
class ModelPicture(unittest.TestCase):
    setUp = test_native_ui.NativeUI.setUp
    render = test_native_ui.NativeUI.render

    def prepared(self, image, name="print-preview"):
        """The file the backend hands to the screen for this slicer thumbnail."""
        stream = io.BytesIO()
        image.save(stream, format="PNG")
        return storage.prepare_image(stream, self.path / "cache", name, PREVIEW_SIZE, trim=True)

    def printing(self, thumbnail=None, case="printing"):
        data = preview_case(case)
        data["platform"].pop("thumbnail", None)
        if thumbnail:
            data["platform"]["thumbnail"] = str(thumbnail)
        return data

    def screen(self, data, actions=(), page="home"):
        self.items, self.commands = self.render(page, list(actions), data)
        with Image.open(self.path / "screen.ppm") as image:
            return image.convert("RGB")

    def model(self, screen, background=CARD_COLOR, card=(*CARD[:3], LABELS_TOP + 6)):
        """Colors on the card, above the labels on Home, and the area they cover."""
        area = screen.crop((card[0] + 7, card[1] + 7, card[2] - 7, card[3] - 7))
        pixels, colors, spots = area.load(), [], []
        for y in range(area.height):
            for x in range(area.width):
                if pixels[x, y] != background:
                    colors.append(pixels[x, y])
                    spots.append((x, y))
        if not spots:
            return [], (0, 0)
        across, down = zip(*spots)
        return colors, (max(across) - min(across) + 1, max(down) - min(down) + 1)

    def assert_visible(self, image, solid=0.9):
        colors, size = self.model(self.screen(self.printing(self.prepared(image))))
        self.assertGreater(len(colors), 500)
        clear = sum(contrast(color, CARD_COLOR) >= 3 for color in colors)
        # The rest is the smoothed edge.
        self.assertGreater(clear / len(colors), solid)
        return colors, size

    def test_the_model_is_large_and_in_one_color(self):
        colors, size = self.assert_visible(ORANGE)
        self.assertGreaterEqual(size[1], 205)
        for red, green, blue in colors:
            self.assertLess(max(red, green, blue) - min(red, green, blue), 24)
        self.assertGreater(len(set(colors)), 3)  # Its sides can still be told apart.

    def test_light_dark_and_plain_models_stand_out(self):
        for name, shades in {"black": ["#161616", "#0c0c0c", "#000000"],
                             "white": ["#ffffff", "#f4f4f4", "#e0e0e0"],
                             "one shade": ["#000000"] * 3,
                             "red": ["#ff4030", "#c02010", "#701008"],
                             "green": ["#40a030", "#207010", "#104008"]}.items():
            with self.subTest(model=name):
                self.assert_visible(part(shades))

    def test_the_shape_is_never_stretched(self):
        for name, box in {"tall": (140, 5, 160, 295), "wide": (5, 130, 295, 170),
                          "normal": (60, 40, 240, 260)}.items():
            with self.subTest(model=name):
                image = part(["#ffa040", "#e07020", "#803808"], box=box)
                _, (width, height) = self.assert_visible(image)
                left, top, right, bottom = image.getchannel("A").getbbox()
                scale = min(446 / (right - left), 212 / (bottom - top))
                self.assertAlmostEqual(width, (right - left) * scale, delta=4)
                self.assertAlmostEqual(height, (bottom - top) * scale, delta=4)

    def test_a_tiny_thumbnail_and_a_solid_background_still_work(self):
        self.assert_visible(ORANGE.resize((32, 32), Image.LANCZOS), solid=0.75)  # Soft edges.
        solid = Image.new("RGBA", ORANGE.size, "white")
        solid.alpha_composite(ORANGE)
        self.assert_visible(solid)

    def test_without_a_usable_thumbnail_the_old_placeholder_stays(self):
        broken = self.path / "broken.png"
        broken.write_bytes(Path(self.prepared(ORANGE)).read_bytes()[:200])
        clear = self.path / "clear.png"
        Image.new("RGBA", PREVIEW_SIZE).save(clear)
        expected = self.screen(self.printing())
        self.assertEqual(expected.getpixel((120, 30)), PLACEHOLDER_CARD)
        self.assertGreater(len(self.model(expected, PLACEHOLDER_CARD)[0]), 500)
        for name, path in {"missing": self.path / "missing.png", "broken": broken,
                           "clear": clear}.items():
            with self.subTest(thumbnail=name):
                self.assertEqual(self.screen(self.printing(path)).tobytes(), expected.tobytes())

    def test_another_file_replaces_the_picture_and_finishing_removes_it(self):
        first = self.printing(self.prepared(ORANGE))
        other = part(["#ffa040", "#e07020", "#803808"], box=(5, 130, 295, 170))
        second = self.printing(self.prepared(other))
        gone = self.printing()
        done = copy.deepcopy(first)
        done["status"]["print_stats"]["state"] = "complete"
        for name, steps in {"changed": [second], "back again": [second, first],
                            "no thumbnail": [gone], "finished": [done],
                            "finished, then another": [done, second]}.items():
            with self.subTest(case=name):
                expected = self.screen(steps[-1])
                shown = self.screen(first, [{"snapshot": step} for step in steps])
                self.assertEqual(shown.tobytes(), expected.tobytes())

    def test_the_picture_survives_leaving_home_and_unrelated_updates(self):
        data = self.printing(self.prepared(ORANGE))
        expected = self.screen(data)
        faster = copy.deepcopy(data)
        faster["status"].setdefault("fan", {})["speed"] = 0.4
        shown = self.screen(data, ["route:files", "route:home", {"snapshot": faster},
                                   {"snapshot": data}])
        self.assertEqual(shown.crop(CARD).tobytes(), expected.crop(CARD).tobytes())

    def selected(self, thumbnail=None):
        data = preview_case("file")
        data["platform"].pop("file_thumbnail", None)
        if thumbnail:
            data["platform"]["file_thumbnail"] = str(thumbnail)
        return data

    def on_files(self, image):
        screen = self.screen(self.selected(self.prepared(image)), page="file")
        return self.model(screen, card=FILE_CARD)

    def test_a_selected_file_is_large_in_its_own_colors(self):
        colors, (width, height) = self.on_files(ORANGE)
        left, top, right, bottom = ORANGE.getchannel("A").getbbox()
        scale = min(328 / (right - left), 337 / (bottom - top))
        self.assertAlmostEqual(width, (right - left) * scale, delta=4)
        self.assertAlmostEqual(height, (bottom - top) * scale, delta=4)
        for face in ("#ffa040", "#e07020", "#803808"):
            wanted = ImageColor.getrgb(face)
            self.assertGreater(sum(max(abs(a - b) for a, b in zip(color, wanted)) < 4
                                   for color in colors), 1000, face)

    def test_a_dark_side_alone_does_not_remove_the_colors(self):
        colors, _ = self.on_files(part(["#d06a18", "#6a360c", "#301804"]))
        self.assertGreater(sum(color[0] > color[2] + 60 for color in colors), len(colors) / 2)

    def test_a_selected_file_too_dark_to_see_gets_the_tint(self):
        for name, shades in {"black": ["#161616", "#0c0c0c", "#000000"],
                             "navy": ["#101850", "#0a1040", "#060a28"]}.items():
            with self.subTest(model=name):
                colors, _ = self.on_files(part(shades))
                clear = sum(contrast(color, CARD_COLOR) >= 3 for color in colors)
                self.assertGreater(clear / len(colors), 0.93)

    def test_a_selected_file_without_a_picture_keeps_its_placeholder_and_controls(self):
        missing = self.screen(self.selected(), page="file")
        controls = [(item["action"], item["rect"]) for item in self.items if item["action"]]
        self.assertEqual(missing.getpixel((120, 40)), PLACEHOLDER_CARD)
        gone = self.screen(self.selected(self.path / "gone.png"), page="file")
        self.assertEqual(gone.tobytes(), missing.tobytes())
        shown = self.screen(self.selected(self.prepared(ORANGE)), page="file")
        self.assertEqual([(item["action"], item["rect"]) for item in self.items if item["action"]],
                         controls)
        for screen in (missing, shown):
            screen.paste(0, FILE_CARD)
        self.assertEqual(missing.tobytes(), shown.tobytes())

    def test_home_and_many_selected_files_each_keep_their_own_picture(self):
        data = self.printing(self.prepared(ORANGE))
        home = self.screen(data)
        steps = []
        for i in range(8):  # More than the screen keeps in memory.
            other = copy.deepcopy(data)
            other["platform"]["file_thumbnail"] = self.prepared(
                part(["#ffa040", "#e07020", "#803808"], box=(5, 40, 200 + 10 * i, 260)))
            steps += [{"snapshot": other}, "route:file"]
        file = self.screen(steps[-2]["snapshot"], page="file")
        self.assertEqual(self.screen(data, steps).crop(FILE_CARD).tobytes(),
                         file.crop(FILE_CARD).tobytes())
        self.assertEqual(self.screen(data, [*steps, "route:home"]).crop(CARD).tobytes(),
                         home.crop(CARD).tobytes())

    def peak_memory(self, data, steps):
        """Most memory the screen used, in KB."""
        fixture, actions = self.path / "memory.json", self.path / "memory-actions.json"
        fixture.write_text(json.dumps(data))
        actions.write_text(json.dumps(steps))
        # The screen waits to write its capture into this pipe, after the last step.
        capture = self.path / "capture"
        capture.unlink(missing_ok=True)
        os.mkfifo(capture)
        # A sanitizer build must not count the memory it holds back.
        options = os.environ.get("ASAN_OPTIONS", "") + ":quarantine_size_mb=0"
        with subprocess.Popen(
                [str(test_native_ui.BINARY), "--assets", str(test_native_ui.ASSETS), "--fixture",
                 str(fixture), "--page", "file", "--actions", str(actions), "--snapshot",
                 str(capture)], env={**os.environ, "ASAN_OPTIONS": options},
                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL) as process:
            with capture.open("rb") as stream:
                memory = Path("/proc/%d/status" % process.pid).read_text()
                stream.read()
        self.assertEqual(process.returncode, 0)
        return int(memory.split("VmHWM:")[1].split()[0])

    @unittest.skipUnless(sys.platform == "linux", "Uses Linux memory figures")
    def test_looking_at_many_files_does_not_keep_adding_memory(self):
        pictures = [self.prepared(part(["#ffa040", "#e07020", "#803808"], box=(5, 5, 260 + i, 295)))
                    for i in range(30)]

        def browse(files):
            # Leaving and returning draws each file.
            return [step for file in files
                    for step in ({"snapshot": self.selected(file)}, "route:files", "route:file")]

        few = self.peak_memory(self.selected(pictures[0]), browse(pictures[:2] * 15))
        many = self.peak_memory(self.selected(pictures[0]), browse(pictures))
        # Thirty pictures are about 11 MB; the screen keeps 1 MB of them.
        self.assertLess(many - few, 3 * 1024, (few, many))

    def states(self):
        paused = self.printing()
        paused["status"]["print_stats"]["state"] = "paused"
        stopped = self.printing()
        stopped["status"]["print_stats"]["state"] = "error"
        blocked = self.printing()
        blocked["status"]["bed_inspection"] = {"blocked": True, "reason": "Bed debris detected"}
        fault = self.printing()
        fault["status"]["webhooks"] = {"state": "shutdown", "state_message": "Lost toolhead MCU"}
        brushing = self.printing()
        brushing["status"]["nozzle_brush"] = {"stage": "brushing", "target": 220, "remaining": 200,
                                              "result": "", "message": ""}
        waiting = self.printing()
        waiting["status"]["box"] = {**waiting["status"].get("box", {}), "cfs_ready": False,
                                    "startup_error": "CFS unit 1 did not answer"}
        notice = self.printing()
        notice["notices"] = [{"id": 9, "title": "Filament ran out", "detail": "Load slot 1A.",
                              "fault": True}]
        return {"printing": self.printing(), "paused": paused, "stopped": stopped,
                "bed blocked": blocked, "fault": fault, "brushing": brushing, "CFS": waiting,
                "notice": notice, "CFS loading": self.printing(case="cfs-print-loading"),
                "CFS unloading": self.printing(case="cfs-print-unloading"),
                "long status": self.printing(case="printing-status")}

    def test_every_state_and_control_stays_where_it_was(self):
        thumbnail = self.prepared(ORANGE)
        wide = self.prepared(part(["#ffa040", "#e07020", "#803808"], box=(5, 130, 295, 170)))
        for name, data in self.states().items():
            with self.subTest(state=name):
                screens, controls = [], []
                for path in (None, thumbnail, wide):
                    if path:
                        data["platform"]["thumbnail"] = path
                    screens.append(self.screen(data))
                    controls.append([(item["action"], item["rect"]) for item in self.items
                                     if item["action"]])
                self.assertEqual(controls[1:], controls[:1] * 2)
                # The time and layer do not depend on the model behind them.
                labels = [screen.crop((CARD[0], LABELS_TOP, *CARD[2:])).tobytes()
                          for screen in screens[1:]]
                self.assertEqual(*labels)
                if name in ("fault", "notice"):  # These open over the page and dim it.
                    continue
                for screen in screens:
                    screen.paste(0, CARD)
                self.assertEqual(screens[0].tobytes(), screens[1].tobytes())


class ModelSource(unittest.TestCase):
    def setUp(self):
        fixture = test_service.ServiceTests()
        fixture.setUp()
        self.addCleanup(fixture.doCleanups)
        self.service = fixture.s

    def test_a_file_sliced_again_under_its_name_gets_a_new_picture(self):
        service = self.service
        shown = []
        for color in ("red", "blue"):
            stream = io.BytesIO()
            Image.new("RGBA", (32, 32), color).save(stream, format="PNG")
            service.merge_status({"print_stats": {"state": "standby", "filename": "part.gcode"}})
            service.merge_status({"print_stats": {"state": "printing", "filename": "part.gcode"}})
            with mock.patch.object(service, "read_metadata",
                                   return_value=({"layer_count": 9}, stream.getvalue())):
                service.preload_print_preview(100)
            shown.append(service.platform["thumbnail"])
        # The screen keeps its picture by path, so a new picture needs a new path.
        self.assertNotEqual(*shown)
        self.assertTrue(Path(shown[1]).is_file())

    def test_prepared_pictures_stay_small_for_any_slicer_thumbnail(self):
        service = self.service
        for size in ((2048, 2048), (2048, 64), (64, 2048), (16, 16)):
            stream = io.BytesIO()
            Image.new("RGBA", size, "orange").save(stream, format="PNG")
            with self.subTest(size=size), mock.patch.object(
                    service, "read_metadata",
                    return_value=({"filament_type": "PLA"}, stream.getvalue())):
                service.print_file = ""
                service.merge_status({"print_stats": {"state": "printing", "filename": "a.gcode"}})
                service.preload_print_preview(100)
                service.load_preview(service.begin_preview({"action": "file", "path": "a.gcode"}))
                for key in ("thumbnail", "file_thumbnail"):
                    with Image.open(service.platform[key]) as image:
                        self.assertEqual(image.size, PREVIEW_SIZE)
        # The screen decodes one at a time, at four bytes a pixel.
        self.assertLessEqual(PREVIEW_SIZE[0] * PREVIEW_SIZE[1] * 4, 700_000)


if __name__ == "__main__":
    unittest.main()
