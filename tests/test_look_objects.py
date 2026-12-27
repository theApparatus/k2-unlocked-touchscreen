"""Skipping one object of a print, in the new look."""
import copy
import json
import subprocess
import tempfile
import unittest
from pathlib import Path

from screen_look import BINARY, NEW_LOOK, ROOT
from test_look import controls, preview_case, render


def square(x, y, width=40, depth=40):
    return [[x, y], [x + width, y], [x + width, y + depth], [x, y + depth]]


def printing(parts, skipped=(), current=None):
    data = preview_case("printing")
    data["status"]["exclude_object"] = {
        "objects": [{"name": name, "polygon": outline} for name, outline in parts],
        "excluded_objects": list(skipped), "current_object": current}
    return data


# Named so that neither the alphabet nor the order in the file gives the right numbers.
FOUR = [("D", square(60, 60)), ("B", square(160, 150)), ("C", square(160, 62)),
        ("A", square(60, 148))]
SKIPPED = {"action": "exclude", "success": True}


@unittest.skipUnless(BINARY.exists() and NEW_LOOK, "Needs a build of the new look")
class SkipObjects(unittest.TestCase):
    def commands(self, data, actions):
        """What was sent to the printer."""
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory)
            (path / "data.json").write_text(json.dumps(data))
            (path / "actions.json").write_text(json.dumps(actions))
            subprocess.run([str(BINARY), "--assets", str(ROOT / "assets/generated"), "--fixture",
                            str(path / "data.json"), "--page", "objects", "--actions",
                            str(path / "actions.json"), "--snapshot", str(path / "screen.ppm"),
                            "--record-commands", str(path / "commands.jsonl")],
                           check=True, capture_output=True, timeout=20)
            sent = path / "commands.jsonl"
            lines = sent.read_text().splitlines() if sent.exists() else []
            return [json.loads(line) for line in lines]

    def test_numbers_count_from_the_front_left(self):
        for number, name in enumerate("DCAB", 1):
            sent = self.commands(printing(FOUR),
                                 [f"skip_pick:{number}", "exclude", "skip_confirm"])
            self.assertEqual(sent, [{"action": "exclude", "names": [name], "confirm": True}])

    def test_nothing_is_sent_without_the_confirmation(self):
        for actions in (["skip_pick:1"], ["skip_pick:1", "exclude"], ["skip_confirm"],
                        ["skip_pick:1", "skip_confirm"], ["exclude", "skip_confirm"],
                        ["skip_pick:1", "exclude", "skip_cancel", "skip_confirm"]):
            with self.subTest(actions=actions):
                self.assertEqual(self.commands(printing(FOUR), actions), [])

    def test_a_double_tap_on_skip_changes_nothing(self):
        items, _ = render("objects", printing(FOUR), ["skip_pick:1"])
        x, y, width, height = next(i["rect"] for i in items if i["action"] == "exclude")
        tap = {"tap": [x + width // 2, y + height // 2]}
        self.assertEqual(self.commands(printing(FOUR), ["skip_pick:1", tap, tap]), [])
        items, _ = render("objects", printing(FOUR), ["skip_pick:1", tap])
        self.assertIn("skip_confirm", controls(items))

    def test_only_one_object_at_a_time(self):
        sent = self.commands(printing(FOUR),
                             ["skip_pick:1", "skip_pick:3", "exclude", "skip_confirm"])
        self.assertEqual(sent[0]["names"], ["A"])

    def test_a_part_inside_another_can_be_tapped(self):
        parts = [("TRAY", square(60, 60, 120, 120)), ("PEG", square(110, 110, 16, 16))]
        for place, name in (([272, 162], "PEG"), ([160, 80], "TRAY")):
            sent = self.commands(printing(parts), [{"tap": place}, "exclude", "skip_confirm"])
            self.assertEqual(sent[0]["names"], [name])

    def test_the_last_object_offers_stop_instead(self):
        data = printing(FOUR, skipped="DCA")
        found = controls(render("objects", data, ["skip_pick:4", "exclude"])[0])
        self.assertTrue(found["cancel_print"])
        self.assertNotIn("skip_confirm", found)
        # Stop still asks, as everywhere else.
        self.assertEqual(self.commands(data, ["skip_pick:4", "exclude", "cancel_print"]), [])

    def test_skipped_objects_stay_listed_but_locked(self):
        items, _ = render("objects", printing(FOUR, skipped="D"), [])
        self.assertNotIn("skip_pick:1", [i["action"] for i in items if i["enabled"]])
        self.assertIn("skip_pick:2", controls(items))
        self.assertEqual(self.commands(printing(FOUR, skipped="D"),
                                       ["skip_pick:1", "exclude", "skip_confirm"]), [])

    def test_an_accepted_object_is_pending_until_the_driver_leaves_it_out(self):
        def picture(**extra):
            data = printing(FOUR, skipped="D")
            data["status"]["exclude_object"].update(extra)
            with tempfile.TemporaryDirectory() as directory:
                path = Path(directory)
                (path / "data.json").write_text(json.dumps(data))
                subprocess.run([str(BINARY), "--assets", str(ROOT / "assets/generated"), "--fixture",
                                str(path / "data.json"), "--page", "objects", "--snapshot",
                                str(path / "screen.ppm")], check=True, capture_output=True, timeout=20)
                return (path / "screen.ppm").read_bytes()

        older, pending, done = picture(), picture(skipped_objects=[]), picture(skipped_objects=["D"])
        self.assertEqual(older, done)
        self.assertNotEqual(pending, done)

    def test_done_only_when_the_printer_lists_it(self):
        steps = ["skip_pick:1", "exclude", "skip_confirm"]
        accepted = printing(FOUR)
        accepted["results"] = [{"id": 900, **SKIPPED}]
        waiting = controls(render("objects", printing(FOUR), [*steps, {"snapshot": accepted}])[0])
        self.assertFalse(any(name.startswith("skip_pick:") for name in waiting))

        done = printing(FOUR, skipped="D")
        done["results"] = accepted["results"]
        found = controls(render("objects", printing(FOUR), [*steps, {"snapshot": done}])[0])
        self.assertIn("skip_pick:2", found)
        self.assertNotIn("close", found)

        later = copy.deepcopy(accepted)
        later["status"]["virtual_sdcard"]["progress"] = .5
        found = controls(render("objects", printing(FOUR), [
            *steps, {"snapshot": accepted}, {"advance_ms": 6000}, {"snapshot": later}])[0])
        self.assertIn("close", found)  # The notice that it was not skipped
        found = controls(render("objects", printing(FOUR), [
            *steps, {"snapshot": accepted}, {"advance_ms": 6000}, {"snapshot": later}, "close"])[0])
        self.assertIn("skip_pick:1", found)

    def test_a_refusal_unlocks_the_page_again(self):
        refused = printing(FOUR)
        refused["results"] = [{"id": 901, "action": "exclude", "success": False, "error": "No"}]
        found = controls(render("objects", printing(FOUR), [
            "skip_pick:1", "exclude", "skip_confirm", {"snapshot": refused}])[0])
        self.assertTrue(found["skip_pick:1"])

    def test_a_request_that_was_never_tried_unlocks_the_page_and_says_why(self):
        refused = printing(FOUR)
        refused["results"] = [{"id": 901, "action": "exclude", "success": False, "rejected": True,
                               "error": "Wait for the current operation to finish"}]
        steps = ["skip_pick:1", "exclude", "skip_confirm", {"snapshot": refused}]
        self.assertIn("close", controls(render("objects", printing(FOUR), steps)[0]))
        self.assertTrue(controls(render("objects", printing(FOUR), [*steps, "close"])[0])["skip_pick:1"])

    def test_many_and_odd_objects(self):
        many = [(f"PART_{i}", square(20 + i % 15 * 20, 20 + i // 15 * 20, 6, 6))
                for i in range(150)]
        odd = [("NO SHAPE", []), ("A DOT", [[50, 50]] * 4), ("clip-\u00e9 \"2\"", square(80, 80)),
               ("X" * 500, square(150, 80))]
        for parts in (many, odd):
            data = printing(parts, current=parts[0][0])
            found = controls(render("objects", data, [f"skip_pick:{len(parts)}"])[0])
            self.assertTrue(found["exclude"])
            sent = self.commands(data, ["skip_pick:3", "exclude", "skip_confirm"])
            self.assertIn(sent[0]["names"][0], [name for name, _ in parts])


if __name__ == "__main__":
    unittest.main()
