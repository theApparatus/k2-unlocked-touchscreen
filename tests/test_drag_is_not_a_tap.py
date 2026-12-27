"""A finger that scrolls never selects anything. Every touch here is a real pointer event."""
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

import test_native_ui
from screen_look import NEW_LOOK, ROOT, at

sys.path.insert(0, str(ROOT / "developer-tools"))
import screens  # noqa: E402
from demo_snapshot import preview_case  # noqa: E402

READS = ({"action": "files", "source": "gcodes"}, {"action": "recordings"})  # Pulling a list down reads it again.


def finger(x, y, down):
    return {"queue_touch": [max(0, min(799, round(x))), max(0, min(479, round(y))), down]}


def drag(x, y, dx, dy, steps=8, hold=0, lift=True):
    """One step is 20 ms. The finger turns around when it would leave the screen."""
    dx, dy = dx if 0 <= x + dx < 800 else -dx, dy if 0 <= y + dy < 480 else -dy
    path = [finger(x, y, True)] + ([{"advance_ms": hold}] if hold else [])
    path += [finger(x + dx * n / steps, y + dy * n / steps, True) for n in range(1, steps + 1)]
    return path + ([finger(x + dx, y + dy, False)] if lift else [])


def tap(x, y):
    return [finger(x, y, True), finger(x, y, False)]


def wobble(x, y):
    """A fingertip that rolls up to 8 pixels away from where it touched."""
    return [finger(x + a, y + b, down) for a, b, down in (
        (0, 0, True), (5, 4, True), (3, -7, True), (-6, 5, True), (-4, 3, False))]


STILL = [{"advance_ms": 20}] * 40  # Until a list that was let go stands still.
DRAGS = {"up": (0, -130), "down": (0, 130), "left": (-120, 6), "right": (120, -6), "short": (0, 20),
         "slanted": (12, 12)}


@unittest.skipUnless(test_native_ui.BINARY.exists(), "Build the native application before UI tests")
class DragTests(unittest.TestCase):
    def run_screen(self, page, data, steps):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder)
            (path / "data").write_text(json.dumps(data))
            (path / "steps").write_text(json.dumps(steps))
            result = subprocess.run(
                [str(test_native_ui.BINARY), "--assets", str(test_native_ui.ASSETS), "--fixture", str(path / "data"),
                 "--page", page, "--actions", str(path / "steps"), "--record-commands", str(path / "commands"),
                 "--record-taps", str(path / "taps"), "--snapshot", str(path / "screen"),
                 "--geometry", str(path / "items")], capture_output=True, text=True, timeout=60)
            self.assertEqual(result.returncode, 0, result.stderr)
            taps, commands = ((path / name).read_text().splitlines() if (path / name).exists() else []
                              for name in ("taps", "commands"))
            return (json.loads((path / "items").read_text()), taps, [json.loads(line) for line in commands],
                    (path / "screen").read_bytes()[-800 * 480 * 3:])

    def middle(self, items, action):
        x, y, width, height = next(item["rect"] for item in items if item["action"].startswith(action))
        return x + width // 2, y + height // 2

    def test_no_drag_on_any_screen_selects_anything(self):
        drags = 0
        for entry in screens.SCREENS:
            page, data, steps = screens.prepare(entry)
            if entry["bed"] or "SHOW" in steps:
                continue
            items, taps, commands, _ = self.run_screen(page, data, steps)
            if any(item["action"].startswith(("key:", "number:")) for item in items):
                continue  # Keys have their own test.
            starts = {(x + w // 2, y + h // 2) for x, y, w, h in (item["rect"] for item in items if item["action"])}
            starts = sorted(place for place in starts if place[0] < 800 and place[1] < 480)
            path = []
            for number, place in enumerate([*starts, (450, 200), (450, 300)]):
                for name, (dx, dy) in DRAGS.items():
                    if page == "fans" and name in ("left", "right", "slanted"):
                        continue  # That is how a slider is moved.
                    path += drag(*place, dx, dy, steps=4)
                path += drag(*place, 0, -40, steps=20) if number % 2 else drag(*place, 2, -70, steps=1)
                path += [{"advance_ms": 300}]
                drags += len(DRAGS) + 1
            with self.subTest(screen=f"{entry['group']}: {entry['name']}"):
                _, more, sent, _ = self.run_screen(page, data, [*steps, *path])
                self.assertEqual(more[len(taps):], [])
                self.assertEqual([c for c in sent[len(commands):] if c not in READS], [])
        self.assertGreater(drags, 10000)

    def lists(self):
        """Pages with a list that is longer than the screen, and how its rows start."""
        mesh = preview_case("mesh")
        profiles = mesh["status"]["bed_mesh"]["profiles"]
        profile = next(iter(profiles.values()))
        mesh["status"]["bed_mesh"]["profiles"] = {**profiles, **{f"Map {n}": profile for n in range(12)}}
        files = preview_case("idle")
        files["files"] = [{**files["files"][0], "path": f"Part {n:02}.gcode"} for n in range(30)]
        idle = preview_case("idle")
        idle["materials"] = [{**idle["materials"][0], "name": f"Generic PLA {n:02}"} for n in range(30)]
        return (("mesh", mesh, "mesh:preview:"), ("files", files, "file_open:"), ("timezone", idle, "timezone_pick:"),
                ("materials", idle, "material:"))

    def rows(self, items, prefix):
        return [item for item in items if item["action"].startswith(prefix)
                and at(255, 170) < item["rect"][1] and item["rect"][1] + item["rect"][3] < at(460, 350)]

    def test_lists_scroll_and_then_a_tap_chooses_the_row_below_the_finger(self):
        for page, data, prefix in self.lists():
            items, _, _, _ = self.run_screen(page, data, [])
            row = self.rows(items, prefix)[0]
            x, y = self.middle([row], row["action"])
            up, down = [*drag(x, y, 0, -200), *STILL], [*drag(x, y, 0, 180), *STILL]
            for name, before in (("top", down), ("middle", up), ("bottom", up * 30)):
                with self.subTest(page=page, place=name):
                    # At both ends the list cannot follow the finger any more.
                    moved, taps, sent, _ = self.run_screen(page, data, before)
                    self.assertEqual(taps, [])
                    self.assertEqual([c for c in sent if c not in READS], [])
                    if name != "top":
                        self.assertNotEqual([i["action"] for i in self.rows(moved, prefix)][:1], [row["action"]])
                    chosen = self.rows(moved, prefix)[0]
                    for touch in (tap, wobble):
                        _, taps, _, _ = self.run_screen(
                            page, data, [*before, *touch(*self.middle([chosen], chosen["action"]))])
                        self.assertEqual(taps, [chosen["action"]])

    def test_a_touch_that_stops_a_moving_list_selects_nothing(self):
        moving = 0
        for page, data, prefix in self.lists():
            row = self.rows(self.run_screen(page, data, [])[0], prefix)[0]
            x, y = self.middle([row], row["action"])
            flick = [finger(x, y + 120, True), finger(x, y + 80, True), finger(x, y + 10, True), finger(x, y - 60, False)]
            first, second = (self.run_screen(page, data, [*flick, *wait])[0] for wait in ([], [{"advance_ms": 20}] * 2))
            if [i["rect"] for i in first] == [i["rect"] for i in second]:
                continue  # This list stops at once.
            moving += 1
            with self.subTest(page=page):
                self.assertEqual(self.run_screen(page, data, [*flick, *tap(x, y)])[1], [])
                self.assertEqual(len(self.run_screen(page, data, [*flick, *STILL, *tap(x, y)])[1]), 1)
        self.assertGreater(moving, 0)

    def test_the_highlight_ends_when_the_finger_drags(self):
        data = preview_case("idle")
        items, _, _, before = self.run_screen("home", data, [])
        for action in ("open_files", '{"action":"light"}'):
            x, y = self.middle(items, action)
            self.assertNotEqual(self.run_screen("home", data, [finger(x, y, True)])[3], before)
            self.assertNotEqual(self.run_screen("home", data, wobble(x, y)[:-1])[3], before)
            self.assertEqual(self.run_screen("home", data, drag(x, y, 0, -20, lift=False))[3], before)
            # Going back to the button does not make it a tap again.
            back = [*drag(x, y, 0, -20, lift=False), finger(x, y, True)]
            self.assertEqual(self.run_screen("home", data, back)[3], before)
            self.assertEqual(self.run_screen("home", data, [*back, finger(x, y, False)])[1], [])

    def test_a_finger_that_slides_onto_a_button_does_not_press_it(self):
        data = preview_case("idle")
        x, y = self.middle(self.run_screen("home", data, [])[0], "open_files")
        self.assertEqual(self.run_screen("home", data, drag(x, 200, 0, y - 200))[1], [])

    def test_dialogs(self):
        data = preview_case("idle")
        steps = ["restart:klipper"]
        x, y = self.middle(self.run_screen("restart", data, steps)[0], "confirmed")
        for path in (drag(x, y, 0, -20), drag(x, y, -20, 0), drag(20, 20, 0, 60), drag(x, y, 0, -20, 2, hold=600)):
            _, taps, commands, _ = self.run_screen("restart", data, [*steps, *path])
            self.assertEqual((taps, commands), ([], []))
        self.assertEqual(self.run_screen("restart", data, [*steps, *wobble(x, y)])[1], ["confirmed"])
        self.assertEqual(self.run_screen("restart", data, [*steps, *wobble(20, 20)])[1], ["outside"])

    def test_a_button_beside_a_moving_list_works_at_once(self):
        data = preview_case("printing")
        data["gcode_prompt"] = {"id": 8, "title": "Check the print", "detail": "Look at the first layer. " * 40,
                                "buttons": [{"label": word, "script": word} for word in ("Continue", "Stop")]}
        items, _, _, _ = self.run_screen("home", data, [])
        stop = self.middle(items, "gcode_prompt_button:1")
        flick = [finger(400, 220, True), finger(400, 200, True), finger(400, 160, True), finger(400, 120, False)]
        one, later = (self.run_screen("home", data, [*flick, *[{"advance_ms": 20}] * n])[3] for n in (0, 2))
        self.assertNotEqual(one, later)  # The text still moves when the finger comes down again.
        for touch in (tap, wobble):
            _, taps, commands, _ = self.run_screen("home", data, [*flick, *touch(*stop)])
            self.assertEqual(taps, ["gcode_prompt_button:1"])
            self.assertEqual([(c["action"], c["index"]) for c in commands], [("gcode_prompt_button", 1)])
        # A drag there is still not a tap, and neither is a touch that stops the text.
        self.assertEqual(self.run_screen("home", data, [*flick, *drag(*stop, 0, -20)])[1], [])
        self.assertEqual(self.run_screen("home", data, [*flick, *tap(400, 200)])[1], [])

    def test_the_stop_question_is_right_when_the_print_pauses_or_goes_on(self):
        printing = preview_case("printing")
        paused = screens.changed(printing, {"status/print_stats/state": "paused", "print_stage": ""})
        paused.pop("preview", None)
        words = None
        for now, then in ((printing, paused), (paused, printing)):
            for change in ([], [{"snapshot": then}]):
                items, _, _, picture = self.run_screen("home", now, ["cancel_print", *change])
                x, y, width, height = next(item["rect"] for item in items if item["action"] == "close")
                answer = [picture[(line * 800 + x) * 3:(line * 800 + x + width) * 3] for line in range(y, y + height)]
                words = words or ((x, y, width, height), answer)
                self.assertEqual(((x, y, width, height), answer), words)
            # It changes nothing, also when the state changes below the finger.
            touch = tap(x + width // 2, y + height // 2)
            items, taps, commands, _ = self.run_screen(
                "home", now, ["cancel_print", touch[0], {"snapshot": then}, touch[1]])
            self.assertEqual((taps, commands), (["close"], []))
            self.assertNotIn("confirmed", [item["action"] for item in items])

    def test_sliders_follow_the_finger_sideways_only(self):
        data = preview_case("idle")
        items, _, _, before = self.run_screen("fans", data, [])
        x, y = (500, 122) if NEW_LOOK else (400, 156)
        _, _, commands, _ = self.run_screen("fans", data, drag(x, y, 80, 5))
        self.assertEqual([c["action"] for c in commands], ["fan"])
        self.assertEqual(self.run_screen("fans", data, tap(x, y))[2][0]["action"], "fan")
        _, _, commands, after = self.run_screen("fans", data, drag(x, y, 5, 120))
        self.assertEqual(commands, [])
        self.assertEqual(after, before)
        # It stays a swipe when the finger comes back or turns sideways.
        for path in (((0, 40), (0, 0)), ((0, 40), (80, 0)), ((3, -40), (90, -5)), ((0, 40), (2, 3), (60, 0))):
            with self.subTest(path=path):
                touch = [finger(x, y, True), *(finger(x + a, y + b, True) for a, b in path),
                         finger(x + path[-1][0], y + path[-1][1], False)]
                _, _, commands, after = self.run_screen("fans", data, touch)
                self.assertEqual(commands, [])
                self.assertEqual(after, before)
        # The next touch is a new one, and a sideways move may sink a little.
        touch = [*drag(x, y, 5, 120), *drag(x, y, 80, 25)]
        self.assertEqual([c["action"] for c in self.run_screen("fans", data, touch)[2]], ["fan"])

    def test_keys_count_until_the_finger_leaves_them(self):
        data = preview_case("idle")
        steps = ['wifi_select:{"ssid":"Demo network","secured":true}']
        items = self.run_screen("networks", data, steps)[0]
        for action, slide, expected in (("key:g", (0, 20), ["key:g"]), ("key:g", (0, 110), []), ("key_done", (0, -20), [])):
            x, y = self.middle(items, action)
            path = drag(x, y - 6, *slide)
            self.assertEqual(self.run_screen("networks", data, [*steps, *path])[1], expected)


if __name__ == "__main__":
    unittest.main()
