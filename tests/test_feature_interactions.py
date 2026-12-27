"""Release, nozzle brushing and fault pictures meeting on one printer."""
import copy
import json
import sys
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "backend"))

import action_policy
import test_native_ui
import test_service

WHERE = "Where: at the filament cutter (about X-8 Y200), moving toward the left."
PLACE = {"where": WHERE, "axes": ["x"], "position": [-8, 200, 20], "direction": [-1, 0, 0],
         "zone": "cutter"}
FAULT = "Stopped: the X motor could not keep up.\n" + WHERE + "\n1. Clear the cutter."


def brush(stage, **values):
    return {"stage": stage, "target": 220, "remaining": 200, "result": "", "message": "", **values}


class BackendTests(unittest.TestCase):
    setUp = test_service.ServiceTests.setUp

    def test_brushing_refuses_every_filament_action_but_stays_answerable(self):
        self.s.status.setdefault("k2_cfs", {})["release_supported"] = True
        for stage in ("moving", "heating", "brushing", "hands_clear", "cleaning"):
            self.s.status["nozzle_brush"] = brush(stage)
            available = self.s.snapshot()["availability"]
            with self.subTest(stage=stage):
                for action in ("release", "release_rest", "load", "unload", "extrude", "rfid_refresh"):
                    self.assertFalse(available[action]["enabled"], action)
                self.assertTrue(available["nozzle_brush_control"]["enabled"])

    def test_brushing_cannot_start_during_release(self):
        for action in ("release", "release_rest"):
            spec = action_policy.ACTIONS[action]
            running = [{"action": action, "label": spec.label, "interrupt": False,
                        "resources": sorted(spec.resources)}]
            with self.subTest(action=action):
                self.assertTrue(action_policy.reason(
                    {"action": "nozzle_brush", "step": "START"}, self.s.status, True, running))

    def test_the_cfs_does_not_pull_the_rest_while_brushing(self):
        self.s.notices = [{"id": 5, "release_rest": True}]
        self.s.status["filament_switch_sensor filament_sensor"] = {"filament_detected": False}
        self.s.status["nozzle_brush"] = brush("brushing")
        now = [0.0]

        def sleep(seconds):
            now[0] += seconds
            if now[0] > 60:
                self.s.status["nozzle_brush"] = brush("idle")

        with mock.patch("service.time.sleep", side_effect=sleep), \
                mock.patch("service.time.monotonic", side_effect=lambda: now[0]), \
                mock.patch.object(self.s, "submit",
                                  side_effect=[action_policy.ActionBusy("busy"), None]) as submit:
            self.s.watch_release(5)
        self.assertEqual(submit.call_count, 2)
        self.assertGreater(now[0], 64)  # Two calm seconds before each attempt.

    def test_every_page_keeps_the_status_all_features_need(self):
        for page in ("home", "filament", "nozzle_brush", "parts", "calibration"):
            self.s.visible_page = page
            with self.subTest(page=page):
                objects = self.s.subscription_objects()
                for name, field in (("nozzle_brush", "stage"), ("motor_control", "last_fault"),
                                    ("box_api", "capabilities"), ("extruder", "temperature")):
                    self.assertIn(name, objects)
                    self.assertTrue(objects[name] is None or field in objects[name], name)

    def test_older_driver_offers_none_of_the_new_actions(self):
        """Klipper answers a query for an object it doesn't have with {}."""
        status = dict(copy.deepcopy(self.state), nozzle_brush={}, box_api={
            "backend_ready": True,
            "capabilities": {"operations": ["rfid_refresh", "load", "unload"]}})
        self.s.stream_message({"id": 1, "result": {"status": status, "eventtime": 200}})
        shown = self.s.snapshot()["status"]
        self.assertFalse(shown["k2_cfs"].get("release_supported"))
        self.assertFalse(action_policy.nozzle_brush_active(self.s.status))

    def test_failed_brushing_start_is_one_error_with_all_its_lines(self):
        """Klipper reports a homing fault on the console and to the caller."""
        lines = ["// " + FAULT.replace("\n", "\n// "), "!! " + FAULT.partition("\n")[0]]

        def fail(_request):
            for line in lines:
                self.s.stream_message({"method": "notify_gcode_response", "params": [line]})
            raise RuntimeError(FAULT)
        with mock.patch.object(self.s, "execute", side_effect=fail):
            self.s.run_operation({"action": "nozzle_brush", "step": "START"}, 1)
        self.assertEqual([(item["detail"], item["fault"]) for item in self.s.notices],
                         [(FAULT, True)])


@unittest.skipUnless(test_native_ui.BINARY.exists(), "Build the native application before UI tests")
class ScreenTests(unittest.TestCase):
    setUp = test_native_ui.NativeUI.setUp
    render = test_native_ui.NativeUI.render

    def printer(self, **changes):
        data = copy.deepcopy(self.data)
        data["settings"].update({
            "stepper_x": {"position_min": -4, "position_max": 302},
            "stepper_y": {"position_min": -6.5, "position_max": 302},
            "extended_zone_transform": {"standard_y_max": 302}})
        data["status"]["k2_cfs"]["release_supported"] = True
        data["status"]["nozzle_brush"] = brush(changes.get("stage", "idle"))
        if changes.get("stopped"):
            data["status"]["webhooks"] = {"state": "shutdown", "state_message": FAULT}
            data["status"]["motor_control"] = {"motor_ready": False, "last_fault": PLACE}
        elif changes.get("restarted"):
            data["status"]["motor_control"] = {"motor_ready": True, "last_fault": PLACE}
        if changes.get("notice"):
            data["notices"] = [dict({"id": 1, "detail": "Klippy has shut down", "fault": True},
                                    **changes["notice"])]
        data["availability"] = action_policy.availability(data["status"], True, [])
        return data

    def shown(self, *args, **kwargs):
        items, commands = self.render(*args, **kwargs)
        return {item["action"] for item in items}, commands

    def assert_alert(self, actions):
        """The motor fault alert is in front, with its picture and restart."""
        self.assertIn("restart:firmware", actions)
        self.assertEqual([json.loads(a.partition(":")[2])["zone"] for a in actions
                          if a.startswith("show_where:")], ["cutter"])
        self.assertFalse([a for a in actions if a.startswith(("notice_", "brush:")) or
                          a in ("release", "confirmed")], actions)

    def test_motor_fault_takes_over_from_release_and_brushing(self):
        stopped = self.printer(stopped=True)
        for page, before, steps in (
                ("filament", self.printer(), []),
                ("filament", self.printer(), ["release"]),
                ("nozzle_brush", self.printer(), []),
                ("nozzle_brush", self.printer(stage="moving"), []),
                ("nozzle_brush", self.printer(stage="brushing"), []),
                ("home", self.printer(stage="cleaning"), [])):
            with self.subTest(page=page, steps=steps, stage=before["status"]["nozzle_brush"]):
                actions, commands = self.shown(page, [*steps, {"snapshot": stopped}], before)
                self.assert_alert(actions)
                self.assertEqual(commands, [])

    def test_motor_fault_takes_over_even_before_brushing_reports_its_end(self):
        late = self.printer(stopped=True, stage="brushing")
        actions, _ = self.shown("nozzle_brush", [{"snapshot": late}], self.printer(stage="brushing"))
        self.assert_alert(actions)

    def test_failed_unload_popup_never_covers_a_motor_fault(self):
        failed = {"title": "Unloading filament failed"}
        idle, stopped = self.printer(), self.printer(stopped=True)
        popup = self.printer(notice=failed)
        both = self.printer(stopped=True, notice=failed)
        for name, steps in {"together": [both], "failure first": [popup, both],
                            "fault first": [stopped, both]}.items():
            with self.subTest(order=name):
                actions, _ = self.shown("filament", [{"snapshot": s} for s in steps], idle)
                self.assert_alert(actions)
        # Nor does it come back once the printer has restarted.
        after = self.printer(restarted=True, notice=failed)
        actions, _ = self.shown("filament", [{"snapshot": s} for s in (both, after)], idle)
        self.assertFalse([a for a in actions if a.startswith("notice_")])

    def test_pull_by_hand_message_gives_way_to_a_fault_and_to_brushing(self):
        message = {"title": "Pull the filament out", "detail": "Still held.\n1. Pull it out.",
                   "fault": False, "release_rest": True}
        popup = self.printer(notice=message)
        actions, _ = self.shown("filament", [{"snapshot": popup}], self.printer())
        self.assertIn("release_rest", actions)
        stopped = self.printer(stopped=True, notice=message)
        actions, _ = self.shown("filament", [{"snapshot": popup}, {"snapshot": stopped}],
                                self.printer())
        self.assertNotIn("release_rest", actions)
        self.assert_alert(actions)
        brushing = self.printer(stage="brushing", notice=message)
        actions, commands = self.shown("filament", [{"snapshot": popup}, {"snapshot": brushing}],
                                       self.printer())
        self.assertIn("brush:DONE", actions)
        self.assertNotIn("release_rest", actions)
        self.assertEqual(commands, [])

    def test_failed_unload_popup_gives_way_to_brushing_started_elsewhere(self):
        popup = self.printer(notice={"title": "Unloading filament failed"})
        actions, _ = self.shown("filament", [{"snapshot": popup}], self.printer())
        self.assertIn("notice_release:1", actions)
        brushing = self.printer(stage="brushing")
        actions, _ = self.shown("filament", [{"snapshot": popup}, {"snapshot": brushing}],
                                self.printer())
        self.assertIn("brush:DONE", actions)
        self.assertNotIn("notice_release:1", actions)

    def test_older_driver_keeps_the_old_buttons(self):
        data = self.printer()
        data["status"]["nozzle_brush"] = {}  # Klipper's answer for a missing object
        data["status"]["k2_cfs"]["release_supported"] = False
        self.assertNotIn("brush:open", self.shown("calibration", data=data)[0])
        for page in ("filament", "refill", "hardware"):
            self.assertNotIn("release", self.shown(page, data=data)[0])

    def test_calibrate_page_has_room_for_every_button(self):
        for model in ("K2 Plus", "K2 Pro"):
            data = self.printer()
            data["platform"]["model"] = model
            data["settings"].update(z_tilt={}, motor_control={}, bed_mesh={})
            items, _ = self.render("calibration", data=data)
            rects = [item["rect"] for item in items if item["rect"][0] >= 90 and
                     item["action"] not in ("back",)]
            self.assertIn("brush:open", [item["action"] for item in items])
            for i, (x, y, w, h) in enumerate(rects):
                with self.subTest(model=model, item=items[i]["action"]):
                    self.assertTrue(x + w <= 800 and y + h <= 480)
                    for x2, y2, w2, h2 in rects[:i]:
                        self.assertTrue(x + w <= x2 or x2 + w2 <= x or y + h <= y2 or y2 + h2 <= y)


if __name__ == "__main__":
    unittest.main()
