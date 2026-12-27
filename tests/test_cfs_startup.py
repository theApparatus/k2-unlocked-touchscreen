"""What works while the CFS starts up, and after it kept an old error."""
import copy
import sys
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "backend"))

import action_policy
import test_feature_interactions
import test_native_ui
from screen_look import at
import test_service

REASON = "CFS unit 1: ODOMETER_STALLED"
WAITING = {"cfs_ready": False, "startup_phase": "initializing", "startup_error": None}
FAILED = {"cfs_ready": False, "startup_phase": "error", "startup_error": REASON}
MANUAL = dict(FAILED, cfs_manual_ready=True)
READY = {"cfs_ready": True, "cfs_manual_ready": True, "startup_phase": "ready",
         "startup_error": None}


class PolicyTests(unittest.TestCase):
    setUp = test_service.ServiceTests.setUp

    def enabled(self, box):
        self.s.merge_status({"box": box})
        available = self.s.screen_snapshot()["availability"]
        return {key for key in ("load", "unload", "release", "release_rest", "start", "resume",
                                "extrude", "rfid_refresh") if available[key]["enabled"]}

    def test_old_cfs_error_allows_only_manual_load_and_unload(self):
        self.s.wake_screen = mock.Mock()
        self.s.status["filament_switch_sensor filament_sensor"] = {"filament_detected": True}
        waits = {"load", "unload", "start", "resume", "extrude"}
        ready = self.enabled(READY)
        self.assertLessEqual(waits | {"release"}, ready)
        # Only the flag changes between these two, so a cached answer would show.
        self.assertFalse(self.enabled(dict(FAILED, cfs_manual_ready=False)) & waits)
        self.assertEqual(self.enabled(MANUAL) & waits, {"load", "unload"})
        self.assertFalse(self.enabled(dict(FAILED, cfs_manual_ready=False)) & waits)
        self.assertEqual(action_policy.reason({"action": "plr"}, dict(self.s.status, box=MANUAL),
                                              True, ()), REASON)

    def test_older_driver_without_the_flag_keeps_load_and_unload_blocked(self):
        for box, reason in ((WAITING, "Waiting for CFS"), (FAILED, REASON)):
            for action in ("load", "unload"):
                with self.subTest(phase=box["startup_phase"], action=action):
                    self.assertEqual(action_policy.reason(
                        {"action": action}, dict(self.s.status, box=box), True, ()), reason)

    def test_release_never_waits_for_the_cfs(self):
        for box in (WAITING, FAILED, MANUAL, dict(WAITING, startup_phase="discovering")):
            for action, detected in (("release", True), ("release_rest", False)):
                status = dict(copy.deepcopy(self.s.status), box=box)
                status["filament_switch_sensor filament_sensor"] = {"filament_detected": detected}
                status.setdefault("k2_cfs", {})["active_slot"] = "A"
                with self.subTest(action=action, box=box):
                    self.assertEqual(
                        action_policy.reason({"action": action}, status, True, ()), "")

    def test_fresh_status_is_checked_again_before_moving(self):
        self.state["filament_switch_sensor filament_sensor"] = {"filament_detected": True}
        with mock.patch.object(self.s, "filament_action") as move:
            self.state["box"] = dict(FAILED, cfs_manual_ready=False)
            with self.assertRaisesRegex(action_policy.ActionBusy, REASON):
                self.s.execute({"action": "unload"})
            move.assert_not_called()
            self.state["box"] = MANUAL
            self.s.execute({"action": "unload"})
            move.assert_called_once()


@unittest.skipUnless(test_native_ui.BINARY.exists(), "Build the native application before UI tests")
class ScreenTests(unittest.TestCase):
    setUp = test_native_ui.NativeUI.setUp
    render = test_native_ui.NativeUI.render

    def printer(self, box, **changes):
        data = test_feature_interactions.ScreenTests.printer(self, **changes)
        data["status"]["box"] = dict(box)
        data["status"]["k2_cfs"]["active_slot"] = "D"
        data["availability"] = action_policy.availability(data["status"], True, [])
        return data

    def shown(self, page, box, steps=(), **changes):
        items, commands = self.render(page, list(steps), self.printer(box, **changes))
        return {item["action"]: item["enabled"] for item in items}, commands

    def crop(self, area):
        from PIL import Image
        with Image.open(self.path / "screen.ppm") as screen:
            return screen.convert("RGB").crop(area)

    def test_filament_page_offers_what_the_driver_allows(self):
        for box, allowed in ((WAITING, False), (FAILED, False), (MANUAL, True)):
            with self.subTest(box=box):
                actions, _ = self.shown("filament", box)
                self.assertEqual((actions["load"], actions["unload"]), (allowed, allowed))
                self.assertNotIn("edit_slot", actions)
                for action in ("load", "unload"):
                    _, commands = self.shown("filament", box, ["slot:A", action])
                    self.assertEqual([c["action"] for c in commands], [action] * allowed)

    def test_release_is_reachable_from_the_filament_page(self):
        for box in (WAITING, FAILED, MANUAL):
            with self.subTest(box=box):
                self.assertTrue(self.shown("filament", box)[0].get("route:refill"))
                _, commands = self.shown("filament", box, ["route:refill", "release", "confirmed"])
                self.assertEqual(commands, [{"action": "release", "confirm": True}])

    def test_unload_after_an_unfinished_cut_still_opens_release(self):
        data = self.printer(MANUAL)
        data["status"]["k2_cfs"]["cut_unfinished"] = True
        _, commands = self.render("filament", ["unload", "confirmed"], data)
        self.assertEqual(commands, [{"action": "release", "confirm": True}])

    def test_long_cfs_error_stays_clear_of_the_buttons(self):
        long = dict(FAILED, startup_error="CFS discovery failed: " + "unit 1 did not answer, " * 20)
        self.shown("filament", long)
        self.assertGreater(len(self.crop(at((95, 336, 760, 394), (100, 380, 276, 464))).getcolors(10000)), 1)
        self.assertEqual(len(self.crop(at((95, 394, 760, 397), (95, 366, 788, 374))).getcolors(10000)), 1)

    def test_color_names_stay_on_the_spools(self):
        for box in (WAITING, FAILED):
            areas = []
            for color in ("9A3324", "7A4B1E"):
                data = self.printer(box)
                for slot in data["slots"]:
                    slot["color"] = color
                self.render("filament", data=data)
                areas.append(self.crop((106, 208, 224, 232)).tobytes())
            with self.subTest(phase=box["startup_phase"]):
                self.assertNotEqual(*areas)

    def test_color_check_shows_but_the_print_waits(self):
        marks = []
        for actual in ("9A3324", "FF8000"):
            data = self.printer(WAITING)
            data["metadata"]["filaments"] = [{"tool": 0, "type": "PLA", "colour": "FF8000"}]
            for slot in data["slots"]:
                slot["color"] = actual
            items, commands = self.render("file", ["review_mapping", "start_print"], data)
            self.assertEqual(commands, [])
            self.assertFalse(next(i["enabled"] for i in items if i["action"] == "start_print"))
            marks.append(self.crop(at((405, 55, 440, 90), (400, 110, 450, 150))).tobytes())
        self.assertNotEqual(*marks)

    def test_brushing_keeps_its_page_and_sidebar(self):
        for box in (WAITING, FAILED):
            with self.subTest(phase=box["startup_phase"]):
                actions, commands = self.shown("nozzle_brush", box, ["brush:DONE"],
                                               stage="brushing")
                self.assertEqual(commands, [{"action": "nozzle_brush_control", "step": "DONE"}])
                actions, _ = self.shown("home", box, ["route:home"], stage="brushing")
                self.assertIn("route:nozzle_brush", actions)
                self.assertNotIn("route:filament", actions)

    def test_motor_fault_alert_and_picture_come_first(self):
        for box in (WAITING, FAILED):
            with self.subTest(phase=box["startup_phase"]):
                stopped = self.printer(box, stopped=True)
                items, _ = self.render("home", [{"snapshot": stopped}], self.printer(box))
                actions = {item["action"] for item in items}
                self.assertIn("restart:firmware", actions)
                self.assertTrue([a for a in actions if a.startswith("show_where:")])

    def test_filament_work_replaces_the_cfs_error_in_the_sidebar(self):
        def sidebar(action):
            data = self.printer(MANUAL)
            if action:
                data["operations"] = [{"id": 1, "action": action, "resources": []}]
            items, _ = self.render("home", data=data)
            return any(item["action"] == "route:filament" for item in items)

        self.assertTrue(sidebar(None))
        self.assertTrue(sidebar("home"))
        for action in ("load", "unload", "release", "release_rest"):
            with self.subTest(action=action):
                self.assertFalse(sidebar(action))


if __name__ == "__main__":
    unittest.main()
