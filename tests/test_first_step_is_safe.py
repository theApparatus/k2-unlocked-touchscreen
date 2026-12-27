"""Answers that stay reachable, maps that stay the same, and faults that say to look first."""
import copy
import sys
import unittest

import test_native_ui
from screen_look import NEW_LOOK, ROOT

sys.path[:0] = [str(ROOT / "backend"), str(ROOT / "developer-tools")]
import screens  # noqa: E402
import service  # noqa: E402

WORDS = "Continue with the slower profile and check the first layer again before going on"
LONG = [WORDS[:78] + f" {n}" for n in range(1, 5)]


def center(rect):
    return [rect[0] + rect[2] // 2, rect[1] + rect[3] // 2]


@unittest.skipUnless(test_native_ui.BINARY.exists(), "Build the native application before UI tests")
class SafeTests(unittest.TestCase):
    setUp = test_native_ui.NativeUI.setUp
    render = test_native_ui.NativeUI.render

    def question(self, labels, detail="Check the printer."):
        data = copy.deepcopy(self.data)
        data["gcode_prompt"] = {"id": 8, "title": "Printer action required", "detail": detail, "buttons": [
            {"label": label, "script": f"ANSWER_{n}", "style": ""} for n, label in enumerate(labels)]}
        return data

    def test_every_answer_of_a_printer_question_can_be_tapped(self):
        self.assertEqual({len(label) for label in LONG}, {80})
        for labels in (LONG, ["W" * 80] * 4, [LONG[0], "Retry", "Stop", "Cancel"], ["Retry", "Stop", "Cancel", LONG[0]],
                       LONG[:3], LONG[:2], LONG[:1], ["Retry", "Skip this layer", "Stop", "Cancel"], ["OK"],
                       ["Yes", "No"]):
            for detail in ("Check the printer.", "Check the printer. " * 50):
                data = self.question(labels, detail)
                items, _ = self.render(data=data)
                answers = [item for item in items if item["action"].startswith("gcode_prompt_button:")]
                with self.subTest(labels=labels, detail=len(detail)):
                    self.assertEqual([item["action"] for item in answers],
                                     [f"gcode_prompt_button:{n}" for n in range(len(labels))])
                    for item in answers:
                        x, y, width, height = item["rect"]
                        self.assertGreaterEqual(min(width, height), 56)
                        self.assertTrue(x >= 0 and y >= 0 and x + width <= 800 and y + height <= 480, item)
                        if NEW_LOOK:
                            self.assertGreaterEqual(min(item["touch"][2:]), 76, item)
                    for n, item in enumerate(answers):
                        for other in answers[:n]:
                            (x, y, w, h), (a, b, c, d) = item["rect"], other["rect"]
                            self.assertTrue(x >= a + c or a >= x + w or y >= b + d or b >= y + h, (item, other))
                        _, commands = self.render(data=data, actions=[{"tap": center(item["rect"])}])
                        self.assertEqual([(c["action"], c["index"]) for c in commands],
                                         [("gcode_prompt_button", n)])

    def test_a_held_bed_map_button_keeps_its_map_when_the_list_changes(self):
        data = copy.deepcopy(self.data)
        points = [[0.0, 0.1, 0.0], [0.1, 0.3, 0.1], [0.0, 0.1, 0.0]]
        profile = {"points": points, "mesh_params": {"min_x": 5, "max_x": 345, "min_y": 5, "max_y": 345,
                                                     "x_count": 3, "y_count": 3}}
        data["status"]["bed_mesh"] = {"mesh_min": [5, 5], "mesh_max": [345, 345], "profile_name": "Glass",
                                      "probed_matrix": points, "mesh_matrix": points,
                                      "profiles": {name: profile for name in ("Glass", "Smooth", "Textured")}}

        def without(name):
            later = copy.deepcopy(data)
            del later["status"]["bed_mesh"]["profiles"][name]
            return {"snapshot": later}

        first = ["mesh:preview:Smooth"]
        places = {item["action"]: item["rect"] for item in self.render("mesh", first, data)[0]}
        for operation in ("load", "delete", "rename", "preview"):
            spot = center(places[f"mesh:{operation}:Smooth"])
            down, up = ({"queue_touch": [*spot, pressed]} for pressed in (True, False))
            answer = {"delete": ["confirmed"], "rename": ["key_done", "confirmed"]}.get(operation, [])
            with self.subTest(operation=operation, gone="another map"):
                items, commands = self.render("mesh", [*first, down, without("Glass"), up, *answer], data)
                self.assertEqual([(c["operation"], c["name"]) for c in commands],
                                 [] if operation == "preview" else [(operation, "Smooth")])
            with self.subTest(operation=operation, gone="this map"):
                items, commands = self.render("mesh", [*first, down, without("Smooth"), up], data)
                self.assertEqual(commands, [])
                self.assertEqual([i["action"] for i in items if i["action"] in ("close", "confirmed", "key_done")],
                                 ["close"])  # Only the message that it is gone.

    @unittest.skipUnless(NEW_LOOK, "The original look keeps its buttons")
    def test_restarting_is_not_the_main_button_before_a_check(self):
        def bright(message):
            data = copy.deepcopy(self.data)
            data["status"]["webhooks"] = {"state": "shutdown", "state_message": message}
            items, _ = self.render("printer_status", data=data)
            x, y, _w, _h = next(item["rect"] for item in items if item["action"] == "restart:firmware")
            pixels = (self.path / "screen.ppm").read_bytes()[-800 * 480 * 3:]
            return sum(pixels[((y + 14) * 800 + x + 20) * 3:][:3]) > 300

        self.assertTrue(bright("Timer too close"))
        for message in ("fan_feedback: chamber heater fan stalled — chamber heater emergency stop",
                        "Heater extruder not heating at expected rate\nSee the 'verify_heater' section",
                        "MCU 'mcu' shutdown: ADC out of range\nPrinter is shutdown"):
            self.assertFalse(bright(message), message)


    @unittest.skipUnless(NEW_LOOK, "The original look keeps its texts")
    def test_a_failed_restart_does_not_hide_what_to_check_first(self):
        def parts(message, error=None):
            data = copy.deepcopy(self.data)
            data["status"]["webhooks"] = {"state": "shutdown", "state_message": message}
            if error:
                data["result"] = {"action": "firmware_restart", "success": False, "error": error}
            items, _ = self.render("printer_status", data=data)
            pixels = (self.path / "screen.ppm").read_bytes()[-800 * 480 * 3:]
            title, words, buttons = (b"".join(pixels[(y * 800 + left) * 3:(y * 800 + 788) * 3] for y in range(*rows))
                                     for left, rows in ((96, (12, 76)), (384, (88, 200)), (448, (376, 468))))
            everything = b"".join(pixels[(y * 800 + 384) * 3:(y * 800 + 788) * 3] for y in range(88, 364))
            self.assertIn("restart:firmware", [item["action"] for item in items])
            return title, words, buttons, everything

        for message in ("fan_feedback: chamber heater fan stalled — chamber heater emergency stop",
                        "Heater extruder not heating at expected rate", "MCU shutdown: ADC out of range"):
            for error in ("Request timed out", "Klipper did not answer. " * 40):
                with self.subTest(message=message, error=error[:20]):
                    before, after = parts(message), parts(message, error)
                    self.assertEqual(after[0], before[0])  # The name of the fault.
                    self.assertEqual(after[2], before[2])  # No bright button.
                    self.assertNotEqual(after[3], before[3])  # The restart error is added.
        # The steps stand at the same place, not below the error.
        self.assertEqual(parts("Heater extruder not heating at expected rate", "Request timed out")[1],
                         parts("Heater extruder not heating at expected rate", "Other reason")[1])
        # Any other stop still says that the restart failed.
        before, after = parts("Timer too close"), parts("Timer too close", "Request timed out")
        self.assertNotEqual(after[0], before[0])
        self.assertEqual(after[2], before[2])


class PullTests(unittest.TestCase):
    def test_the_steps_say_what_is_hot_and_where_to_hold(self):
        # Word for word what the driver reports.
        report = ("The printhead sensor still sees filament.\n"
                  "1. While it is hot, pull the filament out at the printhead."
                  " The last cut didn't finish, so it may be broken.\n"
                  "2. Then use Unload. The CFS pulls the rest back.\n3. Load again once the sensors are clear.")
        lines = service.safe_pull(report, True).split("\n")
        self.assertEqual(lines[0], "The printhead sensor still sees filament."
                                   " The last cut didn't finish, so it may be broken.")
        self.assertIn("nozzle is hot: don't touch it", lines[1])
        self.assertEqual([line[:2] for line in lines[2:]], ["1.", "2.", "3.", "4."])
        self.assertIn("above the printhead", lines[3])
        self.assertIn("by itself", lines[4])
        # Without a CFS at the other end nothing is pulled back.
        lines = service.safe_pull(report.replace("2. Then use Unload. The CFS pulls the rest back.\n3.", "2."),
                                  False).split("\n")
        self.assertEqual([line[:2] for line in lines[2:]], ["1.", "2.", "3.", "4."])
        self.assertNotIn("Pull the rest", "".join(lines))
        self.assertIn("Load again", lines[-1])

    def test_other_reports_stay_as_they_are(self):
        report = "The CFS still sees filament.\n1. Try Unload again.\n2. Check the CFS and the tube for a jam."
        self.assertEqual(service.safe_pull(report, False), report)
        self.assertEqual(service.safe_pull("Clear.", False), "Clear.")


if __name__ == "__main__":
    unittest.main()
