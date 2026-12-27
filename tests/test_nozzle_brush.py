"""Clean nozzle by hand: Klipper owns the cycle, the screen shows and answers it."""
import copy
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "backend"))

import action_policy
import test_native_ui
from screen_look import NEW_LOOK, at
import test_service
from gcode_prompts import GcodePrompts


def brush(stage, **values):
    return dict({"stage": stage, "target": 220, "remaining": 272,
                 "result": "", "message": ""}, **values)


class BackendTests(unittest.TestCase):
    setUp = test_service.ServiceTests.setUp
    run_action = test_service.ServiceTests.run_action

    def test_steps_map_to_the_klipper_command(self):
        self.run_action("nozzle_brush", step="START")
        self.mr.run_gcode.assert_called_with("NOZZLE_BRUSH ACTION=START")
        for step in ("DONE", "REHEAT", "CLEAN", "CANCEL"):
            self.run_action("nozzle_brush_control", step=step)
            self.mr.run_gcode.assert_called_with("NOZZLE_BRUSH ACTION=" + step)
        self.mr.run_gcode.reset_mock()
        for action, step in (("nozzle_brush", "CLEAN"), ("nozzle_brush_control", "START"),
                             ("nozzle_brush_control", "DONE\nG28"), ("nozzle_brush", None)):
            with self.subTest(action=action, step=step), self.assertRaises(ValueError):
                self.run_action(action, step=step)
        self.mr.run_gcode.assert_not_called()

    def test_start_is_refused_while_printing_or_paused(self):
        for state in ("printing", "paused"):
            self.state["print_stats"]["state"] = state
            with self.subTest(state=state), self.assertRaises(RuntimeError):
                self.run_action("nozzle_brush", step="START")
        self.mr.run_gcode.assert_not_called()

    def test_only_answers_light_and_restart_stay_available_during_a_cycle(self):
        for stage in ("moving", "heating", "brushing", "hands_clear", "cleaning"):
            self.s.status["nozzle_brush"] = brush(stage)
            available = self.s.snapshot()["availability"]
            with self.subTest(stage=stage):
                for key in ("home", "jog:X", "motors", "extrude", "load", "unload", "calibrate",
                            "start", "temperature:extruder", "fan:part", "save_config",
                            "nozzle_brush"):
                    self.assertFalse(available[key]["enabled"], key)
                for key in ("nozzle_brush_control", "light", "firmware_restart"):
                    self.assertTrue(available[key]["enabled"], key)
        self.s.status["nozzle_brush"] = brush("idle")
        self.assertTrue(self.s.snapshot()["availability"]["home"]["enabled"])

    def test_cancel_gets_through_while_the_start_command_is_running(self):
        start = action_policy.ACTIONS["nozzle_brush"]
        operation = {"action": "nozzle_brush", "label": start.label, "interrupt": False,
                     "resources": sorted(start.resources)}
        self.assertEqual(action_policy.reason(
            {"action": "nozzle_brush_control"}, self.s.status, True, [operation]), "")

    def test_klipper_prompt_for_web_interfaces_is_not_shown_twice(self):
        prompts = GcodePrompts()
        for line in ("begin Clean nozzle by hand", "text HOT",
                     "button Done|NOZZLE_BRUSH ACTION=DONE|primary", "show"):
            self.assertTrue(prompts.response("// action:prompt_" + line))
        self.assertIsNone(prompts.current)


@unittest.skipUnless(test_native_ui.BINARY.exists(), "Build the native application before UI tests")
class ScreenTests(unittest.TestCase):
    # Borrow the fixture and render() without running the other UI tests again.
    setUp = test_native_ui.NativeUI.setUp
    render = test_native_ui.NativeUI.render

    def with_stage(self, stage, **values):
        data = copy.deepcopy(self.data)
        data["status"]["nozzle_brush"] = brush(stage, **values)
        data["availability"] = action_policy.availability(data["status"], True, [])
        return data

    def buttons(self, *args, **kwargs):
        items, commands = self.render(*args, **kwargs)
        return {item["action"]: item for item in items
                if item["action"].startswith("brush:") or item["action"] == "back"}, commands

    def test_button_needs_driver_support(self):
        self.data["platform"]["model"] = "K2 Plus"
        self.data["settings"].update(z_tilt={}, motor_control={})
        buttons, _ = self.buttons("calibration")
        self.assertEqual(buttons, {})
        for model in ("K2 Plus", "K2 Pro"):
            data = self.with_stage("idle")
            data["platform"]["model"] = model
            items, _ = self.render("calibration", data=data)
            rects = [item["rect"] for item in items
                     if item["action"].startswith(("brush:", "calibrate:"))]
            self.assertEqual(len(rects), len({tuple(rect) for rect in rects}))
            self.assertTrue(all(y + h <= 480 for _x, y, _w, h in rects))
            self.assertIn("brush:open", [item["action"] for item in items])

    def test_opening_the_page_does_not_start_anything(self):
        buttons, commands = self.buttons("calibration", ["brush:open"], self.with_stage("idle"))
        self.assertEqual(set(buttons), {"back", "brush:START"})
        self.assertEqual(commands, [])
        _, commands = self.buttons(
            "calibration", ["brush:open", "brush:START"], self.with_stage("idle"))
        self.assertEqual(commands, [{"action": "nozzle_brush", "step": "START"}])

    def test_each_stage_offers_only_its_own_answers(self):
        for stage, steps in (("moving", ()), ("heating", ("CANCEL",)),
                             ("brushing", ("CANCEL", "REHEAT", "DONE")),
                             ("hands_clear", ("CANCEL", "CLEAN")), ("cleaning", ())):
            data = self.with_stage(stage)
            with self.subTest(stage=stage):
                buttons, _ = self.buttons("nozzle_brush", data=data)
                self.assertEqual(set(buttons), {"brush:" + step for step in steps})
                for step in steps:
                    self.assertGreaterEqual(min(buttons["brush:" + step]["rect"][2:]), 64)
                    # "Clean and park" of the new look waits for a moment.
                    wait = [{"advance_ms": 700}] if step == "CLEAN" else []
                    _, commands = self.buttons("nozzle_brush", [*wait, "brush:" + step], data)
                    self.assertEqual(
                        commands, [{"action": "nozzle_brush_control", "step": step}])

    def test_cycle_started_elsewhere_opens_the_page_and_ends_with_a_result(self):
        idle, active = self.with_stage("idle"), self.with_stage("brushing")
        buttons, _ = self.buttons("home", [{"snapshot": active}], idle)
        self.assertIn("brush:DONE", buttons)
        ended = self.with_stage("idle", result="done", message="Nozzle cleaned and parked.")
        buttons, _ = self.buttons("home", [{"snapshot": active}, {"snapshot": ended}], idle)
        self.assertEqual(set(buttons), {"back"})
        # Opening it again later starts from the beginning.
        buttons, _ = self.buttons(
            "calibration", [{"snapshot": active}, {"snapshot": ended}, "back", "brush:open"], idle)
        self.assertIn("brush:START", buttons)

    def test_sidebar_leads_back_and_countdown_updates(self):
        active = self.with_stage("brushing")
        items, _ = self.render("home", ["route:home"], active)
        self.assertIn("route:nozzle_brush", [item["action"] for item in items])
        self.render("nozzle_brush", data=active)
        before = (self.path / "screen.ppm").read_bytes()
        later = self.with_stage("brushing", remaining=100)
        self.render("nozzle_brush", [{"snapshot": later}], active)
        self.assertNotEqual((self.path / "screen.ppm").read_bytes(), before)

    def picture(self, data, actions=(), page="nozzle_brush"):
        """The pixels of the drawing, without the page's text or sidebar."""
        self.render(page, list(actions), data)
        pixels = (self.path / "screen.ppm").read_bytes()[-800 * 480 * 3:]
        return b"".join(pixels[(y * 800 + 103) * 3:(y * 800 + 383) * 3]
                        for y in range(66, 346))

    def test_brushing_moves_but_the_head_stays_still(self):
        data = self.with_stage("brushing")
        frames = [self.picture(data, [{"advance_ms": at}])
                  for at in range(200, 4000, 400)]
        self.assertGreater(len(set(frames)), 7)
        # Everything above the dashed line.
        self.assertEqual(len({frame[:280 * 137 * 3] for frame in frames}), 1)
        # It starts again after the last frame.
        self.assertNotEqual(self.picture(data, [{"advance_ms": 4000}, {"advance_ms": 400}]),
                            self.picture(data, [{"advance_ms": 4000}, {"advance_ms": 1200}]))

    def test_partial_redraws_leave_nothing_behind(self):
        data = self.with_stage("brushing")
        for steps in (9, 24, 31, 44, 58):
            with self.subTest(steps=steps):
                # Every step also advances 20 ms.
                small = self.picture(data, [{"advance_ms": 47}] * steps)
                self.assertEqual(small, self.picture(
                    data, [{"advance_ms": 67 * steps - 20}]))

    def test_other_steps_are_still_pictures(self):
        pictures = []
        for stage in ("heating", "hands_clear"):
            data = self.with_stage(stage)
            pictures.append(self.picture(data))
            self.assertEqual(self.picture(data, [{"advance_ms": 700}]), pictures[-1])
        self.assertNotEqual(*pictures)

    def test_brushing_stops_when_it_cannot_be_seen(self):
        data = self.with_stage("brushing")
        asleep = copy.deepcopy(data)
        asleep["platform"]["asleep"] = True
        self.assertEqual(self.picture(asleep, [{"advance_ms": 300}]),
                         self.picture(asleep, [{"advance_ms": 1100}]))
        self.assertNotEqual(
            self.picture(asleep, [{"advance_ms": 300}]),
            self.picture(asleep, [{"advance_ms": 300}, {"snapshot": data}, {"advance_ms": 800}]))
        # A dialog covers the page.
        dialog = ["restart:firmware"]
        self.assertEqual(self.picture(data, dialog + [{"advance_ms": 300}]),
                         self.picture(data, dialog + [{"advance_ms": 1100}]))

    def test_brushing_ends_with_the_page(self):
        data = self.with_stage("brushing")
        fault = copy.deepcopy(data)
        fault["status"]["webhooks"] = {"state": "shutdown", "state_message": "Motor fault"}
        lost = copy.deepcopy(data)
        lost["connected"] = False
        cancelled = self.with_stage("idle", result="cancelled", message="Cancelled.")
        for name, step in (("page", "route:home"), ("cancel", {"snapshot": cancelled}),
                           ("fault", {"snapshot": fault}), ("lost", {"snapshot": lost})):
            with self.subTest(name):
                brushing = self.picture(data, [{"advance_ms": 300}])
                after = self.picture(data, [{"advance_ms": 300}, step, {"advance_ms": 300}])
                self.assertNotEqual(after, brushing)
                self.assertEqual(after, self.picture(
                    data, [{"advance_ms": 300}, step, {"advance_ms": 1100}]))

    def test_the_arrow_waits_until_the_brush_has_moved_out_of_its_way(self):
        from PIL import Image

        left, top, size = at((103, 66, 280), (96, 88, 276))
        data, white = self.with_stage("brushing"), at((0xe4, 0xe6, 0xec), (0xc9, 0xce, 0xd3))
        shown = []
        for frame in (0, 5):
            self.render("nozzle_brush", [{"advance_ms": 67 * frame}] if frame else [], data)
            with Image.open(self.path / "screen.ppm") as screen:
                shown.append(sum(screen.getpixel((left + size * x // 100, top + size * 91 // 100))
                                 == white for x in range(40, 61)))
        self.assertEqual(shown[0], 0)  # The brush comes in from below, through this line.
        self.assertGreater(shown[1], 15)

    def test_buttons_answer_while_the_brush_moves(self):
        data = self.with_stage("brushing")
        for step, x in at(
                (("CANCEL", 207), ("REHEAT", 440), ("DONE", 672)),
                (("CANCEL", 498), ("REHEAT", 582), ("DONE", 708))):
            for moment in (40, 900, 1580, 2500):
                with self.subTest(step=step, at=moment):
                    _, commands = self.buttons(
                        "nozzle_brush", [{"advance_ms": moment}, {"tap": [x, 414]}], data)
                    self.assertEqual(
                        commands, [{"action": "nozzle_brush_control", "step": step}])

    @unittest.skipUnless(NEW_LOOK, "The original look keeps its places")
    def test_the_head_never_moves_by_a_tap_meant_for_the_page_before(self):
        brushing, clear = self.with_stage("brushing"), self.with_stage("hands_clear", remaining=45)
        later = self.with_stage("hands_clear", remaining=44)
        done = self.buttons("nozzle_brush", data=brushing)[0]["brush:DONE"]["rect"]
        clean = self.buttons("nozzle_brush", data=clear)[0]["brush:CLEAN"]["rect"]
        x, y = clean[0] + clean[2] // 2, clean[1] + clean[3] // 2
        tap, arrives = {"tap": [x, y]}, {"snapshot": clear}
        down, up = {"queue_touch": [x, y, True]}, {"queue_touch": [x, y, False]}
        sent = [{"action": "nozzle_brush_control", "step": "CLEAN"}]

        # The second of two fast taps on "Done", wherever the finger is on it.
        for a in (1, 4, 7):
            for b in (1, 4, 7):
                again = {"tap": [done[0] + a * done[2] // 8, done[1] + b * done[3] // 8]}
                for wait in ([], [{"advance_ms": 1000}]):
                    with self.subTest(tap=again, wait=wait):
                        _, commands = self.buttons("nozzle_brush", [again, arrives, *wait, again], brushing)
                        self.assertEqual(commands, [{"action": "nozzle_brush_control", "step": "DONE"}])
        for name, steps, expected in (
                ("as the stage changes", [arrives, tap], []),
                ("held while it changes", [down, arrives, up], []),
                ("fast double tap", [arrives, tap, tap], []),
                ("half a second later", [arrives, {"advance_ms": 500}, tap], []),
                ("slow tap", [arrives, {"advance_ms": 800}, tap], sent),
                ("early tap, then a slow one", [arrives, tap, {"advance_ms": 800}, tap], sent),
                # The countdown draws the page again and must not start the wait again.
                ("after new data", [arrives, {"advance_ms": 400}, {"snapshot": later},
                                    {"advance_ms": 400}, tap], sent),
                # A second round waits again.
                ("next round", [arrives, {"advance_ms": 800}, {"snapshot": brushing}, arrives, tap], []),
                ("back from Home", [arrives, {"advance_ms": 800}, "route:home", "route:nozzle_brush", tap], [])):
            with self.subTest(name):
                self.assertEqual(self.buttons("nozzle_brush", steps, brushing)[1], expected)

    def test_lost_printer_offers_no_answers(self):
        lost = self.with_stage("brushing")
        lost["connected"] = False
        _, commands = self.render("nozzle_brush", ["brush:DONE"], lost)
        self.assertEqual(commands, [])


if __name__ == "__main__":
    unittest.main()
