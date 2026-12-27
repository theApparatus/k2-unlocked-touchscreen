"""The new look only draws. These tests compare it with the original pages.

look_reference.json lists what can be tapped in many printer states with the
original look, and a fingerprint of every original function that src/look
replaces or adjusts. When an update from upstream changes either one, a test
here fails and names the page: look at the change, carry it over to src/look if
needed, and then record the new reference with a build of the original look:

    cmake -S build -B out/original -DSCREEN_LOOK=OFF && cmake --build out/original
    SCREEN_BINARY=out/original/k2-unlocked-screen python tests/test_look.py --record
"""
import copy
import hashlib
import json
import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests"))
sys.path.insert(0, str(ROOT / "backend"))
sys.path.insert(0, str(ROOT / "developer-tools"))
import action_policy  # noqa: E402
import screens  # noqa: E402
from demo_snapshot import available_cases, preview_case  # noqa: E402
from screen_look import BINARY, NEW_LOOK  # noqa: E402

REFERENCE = ROOT / "tests/look_reference.json"
PAGES = """home move heat fans filament edit materials colors tune calibration mesh parts nozzle_brush
files file mapping mapping_pick recordings objects settings display timers refill refill_sequence
hardware cartographer network wifi networks ethernet storage usb system machine timezone language
help restart software print_watch creality_bridge update installed history errors
printer_status""".split()
STARTUP = {"cfs_ready": False, "cfs_manual_ready": False, "startup_phase": "discovering"}
FAILED = {**STARTUP, "startup_phase": "error", "startup_error": "CFS 2 did not answer"}


def changed(case, **status):
    data = preview_case(case)
    for name, values in status.items():
        data["status"].setdefault(name, {}).update(values)
    data["availability"] = action_policy.availability(data["status"], True, [])
    return data


def states():
    """Printer states that decide what is allowed, by name."""
    result = {name: preview_case(name) for name in (
        "idle", "printing", "heating", "starting", "no-cfs", "multi-cfs", "cfs-empty",
        "cfs-loading", "homing", "shutdown", "similar-spools")}
    result["paused"] = changed("printing", print_stats={"state": "paused"})
    result["CFS starting"] = changed("idle", box=STARTUP)
    result["CFS starting, manual use allowed"] = changed(
        "idle", box={**STARTUP, "cfs_manual_ready": True})
    result["CFS error"] = changed("idle", box=FAILED)
    result["CFS error, manual use allowed"] = changed(
        "idle", box={**FAILED, "cfs_manual_ready": True})
    result["hot nozzle"] = changed(
        "idle", extruder={"temperature": 220, "target": 220, "can_extrude": True})
    result["not homed"] = changed("idle", toolhead={"homed_axes": ""})
    result["bed blocked"] = changed(
        "idle", bed_inspection={"blocked": True, "reason": "Bed debris detected"})
    result["old error"] = copy.deepcopy(result["idle"])
    result["old error"]["events"] = [{"id": 41, "title": "Printer error", "detail": "Heater",
                                      "time": 1700000000, "fault": True}]
    return result


def scenes():
    """(name, page, snapshot, actions) for every comparison."""
    for name, data in states().items():
        for page in PAGES:
            yield f"{name} / {page}", page, data, []
    empty, wrong = preview_case("cfs-empty"), preview_case("mapping")
    for filament in wrong["metadata"]["filaments"]:
        filament["type"] = "TPU"  # No spool has it, so the print must not start.
    yield "empty slot chosen", "filament", empty, ["slot:A"]
    yield "full slot chosen", "filament", preview_case("idle"), ["slot:B"]
    yield "spool holder chosen", "filament", preview_case("idle"), ["slot:E"]
    yield "second CFS unit", "filament", preview_case("multi-cfs"), ["unit:2"]
    yield "wrong material", "file", wrong, ["review_mapping"]
    yield "wrong material, picking", "file", wrong, ["review_mapping", "mapping_pick:0"]
    for name in available_cases():
        if name.startswith("bed-screws-"):
            continue  # Only in builds with that feature, which has its own tests.
        data = preview_case(name)
        preview = data.get("preview", {})
        yield f"demo {name}", preview.get("page", "home"), data, preview.get("actions", [])
    for screen in screens.SCREENS:
        page, data, actions = screens.prepare(screen)
        # What depends on the new pages themselves has its own tests.
        own = any(isinstance(step, dict) and not step.keys() <= {"snapshot", "advance_ms"} or
                  isinstance(step, str) and step.startswith(("skip_", "SHOW", "key_symbols")) for step in actions)
        if not screen["bed"] and not own:
            yield f"screen {screen['group']}: {screen['name']}", page, data, actions


def render(page, data, actions):
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory)
        (path / "data.json").write_text(json.dumps(data))
        (path / "actions.json").write_text(json.dumps(actions))
        result = subprocess.run(
            [str(BINARY), "--assets", str(ROOT / "assets/generated"), "--fixture",
             str(path / "data.json"), "--page", page, "--actions", str(path / "actions.json"),
             "--snapshot", str(path / "screen.ppm"), "--geometry", str(path / "geometry.json")],
            capture_output=True, text=True, timeout=20)
        if result.returncode:
            raise AssertionError(f"{page}: {result.stderr}")
        return json.loads((path / "geometry.json").read_text()), result.stderr


def controls(items):
    """What can be tapped, and whether it is available."""
    found = {}
    for item in items:
        if item["action"]:
            found[item["action"]] = found.get(item["action"], False) or item["enabled"]
    return found


ORIGINALS = {
    "src/ui.c": """finish_object_skip box text icon make_button row settings_item_base settings_item_toggle
        settings_item_selector settings_item_help settings_item_at settings_submenu_pair settings_choices
        ui_header footer scroll_area center_message presentation_dialog tab_row ui_file_tabs modal_frame
        modal_message number_draw number_key sync_availability navigation printer_status_view ui_render
        ui_confirm ui_control_reason""",
    "src/views.c": """colour home_cfs home_spool view_home views_refresh heat_view move_view
        filament_view draw_reel_face filament_reel filament_material_label files_view file_view
        browser_row_create browser_row_content browser_row_bind browser_row_update mapping_view
        mapping_ready display_view objects_view plate_event preview_placeholder views_render
        page_progress edit_view materials_view colors_view tune_view calibration_view mapping_pick
        refill_view refill_group refill_sequence timezone_view history_view software_inventory
        wifi_networks update_view software_overlay temperature_sheet keyboard_draw software_details review_packages
        browser_refresh_layout hardware_preview_view wifi_view views_overlay firmware_confirmation""",
    "src/print_head.c": "cover_note from_the_side",
    "src/mesh.c": "mesh_view bump_button draw_extreme",
    "src/parts.c": "parts_view group_tabs name_tag draw_landmarks",
    "features/first_run/screens.c": """feature_rows feature_view experimental_view calibration_timeline
        setup_wait calibration_failure_modal first_run_view first_run_action""",
    "features/bed_screw_adjust/ui/wizard.c": """mesh_review status_view diagram live_label
        bed_screw_wizard_view""",
    "features/cartographer-toggle/cartographer_toggle.c": "cartographer_view cartographer_screen",
    "src/status_screen.c": "status_screen_render status_screen_progress",
    "src/nozzle_brush.c": "nozzle_brush_view nozzle_brush_refresh",
}


def fingerprints():
    result = {}
    for file, names in ORIGINALS.items():
        source = (ROOT / file).read_text()
        for name in names.split():
            match = re.search(rf"^[a-z][\w \*]*\b{name}\([^;{{]*\) \{{\n.*?^\}}", source,
                              re.M | re.S)
            if not match:
                raise AssertionError(f"{file} no longer has {name}()")
            text = " ".join(match.group().split())
            result[f"{file} {name}"] = hashlib.sha256(text.encode()).hexdigest()[:16]
    return result


# Locked in the new look because the backend would refuse the request anyway.
REFUSED = {"hardware_preview:apply"}
ONLY_HERE = {  # Scene: what it adds. The boot firmware is asked about first.
    "screen Dialogs: Change the boot firmware": {"close", "confirmed", "boot_select:unlocked", "boot_select:creality"},
    "screen Dialogs: Notice, new spool": {"notice_ack:1"},  # Later
    "screen First setup: Before calibration": {"first_run:chamber_back"},
    "screen First setup: Wi-Fi": {"first_run:start"},  # Scan again
    "screen First setup: Wi-Fi, password": {"first_run:start"},
    "screen First setup: Wi-Fi, none found": {"first_run:start"},
    "screen Printer: Heat, heating": {'{"action":"heaters_off"}'},  # Locked by the backend's rule
    "screen Dialogs: Bed temperature": {'{"action":"heaters_off"}'},
}
WITHOUT = {  # Scene: what it leaves out
    "screen Dialogs: Change the boot firmware": {"route:history"},  # Nothing is being saved yet.
    # Setup has its own Back, Cancel and Done, and no other pages to go to.
    "screen First setup: Cartographer": {"route:home", "route:move", "route:files", "route:settings"},
    # The backend refuses a spool without a material and color.
    "no-cfs / edit": {"save_slot"},
    "cfs-empty / edit": {"save_slot"},
    "screen Filament: Edit spool, no details yet": {"save_slot"},
}


def allowed(name, page, printing, missing, extra):
    """The intended differences. Everything else is a mistake."""
    extra -= ONLY_HERE.get(name, set())
    missing -= WITHOUT.get(name, set())
    if page == "mesh":  # Load and Delete belong to the map on view; see the test below.
        missing = {action for action in missing if not action.startswith(("mesh:load:", "mesh:delete:"))}
    if page == "heat" and printing:
        extra -= {'{"action":"heaters_off"}'}
    if page in ("file", "files"):
        # The list and the open file share one page. Delete belongs to the open file.
        deletes = {action for action in missing | extra if action.startswith("file_delete:")}
        missing -= deletes
        extra -= deletes
    if page in ("materials", "colors", "printer_status"):  # The header leads back.
        missing -= {"route:edit"}
        extra -= {"back"}
    if page == "filament":  # Without a CFS, the spool holder's card stays a card while locked.
        extra -= {"slot:E"}
    if page == "objects":  # A numbered list, and a picture that always fits, instead of zooming.
        extra = {action for action in extra if not action.startswith("skip_pick:")}
        missing -= {"zoom:in", "zoom:out", "zoom:fit"}
    if page == "file":
        extra = {action for action in extra
                 if not action.startswith(("file_open:", "route:recordings", "route:files"))}
        missing -= {"back"}
        if printing:  # The page stays, with Print unavailable, instead of "Back to print".
            extra -= {"calibrate_before", "review_mapping"}
            missing -= {"route:home"}
    return missing, extra


@unittest.skipUnless(BINARY.exists(), "Build the native application before UI tests")
class Look(unittest.TestCase):
    maxDiff = None

    @classmethod
    def setUpClass(cls):
        cls.reference = json.loads(REFERENCE.read_text())

    def test_every_page_offers_the_same_actions_with_the_same_locks(self):
        for name, page, data, actions in scenes():
            with self.subTest(scene=name):
                before = self.reference["controls"][name]
                items, errors = render(page, data, actions)
                after = controls(items)
                self.assertNotIn("Missing icon", errors)
                missing, extra = set(before) - set(after), set(after) - set(before)
                if NEW_LOOK:
                    state = data["status"].get("print_stats", {}).get("state")
                    shown = page
                    if page == "files" and any(isinstance(step, str)
                                               and step.startswith("file_open:") for step in actions):
                        shown = "file"
                    if "route:materials" in actions:
                        shown = "materials"
                    if "mesh" in (page, data.get("preview", {}).get("page")):
                        shown = "mesh"
                    missing, extra = allowed(name, shown, state in ("printing", "paused"), missing, extra)
                self.assertEqual((sorted(missing), sorted(extra)), ([], []))
                in_setup = "first_run:cartographer" in actions  # It only keeps the choice.
                for action in REFUSED & set(before) & set(after) if NEW_LOOK and not in_setup else ():
                    refused = not data["availability"]["hardware_apply"]["enabled"]
                    self.assertEqual(after[action], not refused)
                    before = {**before, action: not refused}
                self.assertEqual({key: after[key] for key in after if key in before},
                                 {key: before[key] for key in after if key in before})

    @unittest.skipUnless(NEW_LOOK, "For the new look")
    def test_every_bed_map_can_be_loaded_and_deleted(self):
        data = preview_case("mesh")
        profiles, loaded = data["status"]["bed_mesh"]["profiles"], data["status"]["bed_mesh"]["profile_name"]
        self.assertGreater(len(profiles), 2)
        for name in profiles:
            found = controls(render("mesh", data, [f"mesh:preview:{name}"])[0])
            self.assertTrue(found[f"mesh:delete:{name}"])
            self.assertEqual(found.get(f"mesh:load:{name}", False), name != loaded)

    @unittest.skipUnless(NEW_LOOK, "For the new look")
    def test_a_double_tap_never_answers_a_question(self):
        """The second tap at the same place must miss the answer, whatever the question is."""
        steps = {"cancel_print", "failed_print_cancel", "motor_toggle", "usb_format", "bridge_delete", "reset_spool",
                 "cancel_edit", "restart:klipper", "restart:firmware", "system_reboot", "update_install", "exclude",
                 "first_run:skip", "calibrate:tilt", "calibrate:save", "load", "release", "unload",
                 "boot_select:creality", "mesh:delete:Demo bed", "file_delete"}
        answers = ("confirmed", "update_confirm", "skip_confirm", "first_run:skip_confirm")
        seen = set()
        # Some lists start with a step that is not on the page: reach these questions by touch.
        reached = [dict(name=page + " " + do[-1], case=case, page=page, do=do, change={}, bed=False)
                   for case, page, do in (
                       ("mesh", "mesh", ["mesh:delete:Demo bed"]), ("mesh", "mesh", ["mesh:rename:Demo bed", "key_done"]),
                       ("idle", "file", ['file_delete:{"action":"file","path":"Demo print.gcode"}']),
                       ("idle", "recordings",
                        ['file_delete:{"action":"delete_recording","path":"Storage tray.mp4"}']))]
        for screen in [*screens.SCREENS, *reached]:
            page, data, actions = screens.prepare(screen)
            step = actions[-1] if actions else None
            if screen["bed"] or screen["name"] == "Update question, filament loaded" or not isinstance(step, str):
                continue
            if step not in steps and not any(item["action"] in answers for item in render(page, data, actions)[0]):
                continue  # Not a question
            with self.subTest(screen=screen["name"]):
                before = {item["action"]: item["rect"] for item in render(page, data, actions[:-1])[0]}
                if step not in before:
                    continue
                left, top, width, height = before[step]
                for tap in ((left + a * width // 8, top + b * height // 8) for a in (1, 4, 7) for b in (1, 4, 7)):
                    items, _ = render(page, data, [*actions[:-1], {"tap": tap}])
                    chosen = [item["rect"] for item in items if item["action"] in answers
                              or step == "exclude" and item["action"] == "cancel_print"]
                    self.assertEqual(len(chosen), 1, tap)
                    x, y, w, h = chosen[0]
                    self.assertFalse(x - 8 <= tap[0] < x + w + 8 and y - 8 <= tap[1] < y + h + 8, (tap, chosen))
                seen.add(step.split(":{")[0])
        self.assertEqual((steps | {"key_done"}) - seen, set())  # The last one renames a bed map

    def test_replaced_originals_have_not_changed(self):
        now = fingerprints()
        stale = sorted(name for name in now if now[name] != self.reference["originals"].get(name))
        self.assertEqual(stale, [], "Changed upstream; see the top of this file")

    @unittest.skipUnless(NEW_LOOK, "For the new look")
    def test_the_list_stays_where_it_was_when_a_file_is_opened(self):
        data = states()["idle"]
        data["files"] = [{"path": f"part-{i:02}.gcode"} for i in range(40)]
        drag = [{"queue_touch": [600, y, True]} for y in range(430, 129, -20)]
        scroll = [*drag, {"queue_touch": [600, 130, False]}, *[{"advance_ms": 20}] * 40]  # Until the list stands still

        def rows(items):
            return {item["action"]: item["rect"] for item in items
                    if item["action"].startswith("file_open:") and 90 <= item["rect"][1] <= 380}

        before = rows(render("files", data, scroll)[0])
        self.assertNotIn("part-00.gcode", str(before))
        chosen, (x, y, width, height) = list(before.items())[1]
        items, _ = render("files", data, [*scroll, {"tap": [x + width // 2, y + height // 2]}])
        self.assertTrue(any(item["action"].startswith("file_delete:") for item in items))
        self.assertEqual(rows(items), before)

    @unittest.skipUnless(NEW_LOOK, "For the new look")
    def test_an_old_place_in_the_list_does_not_come_back_with_a_file(self):
        data = states()["idle"]
        data["files"] = [{"path": f"part-{i:02}.gcode"} for i in range(40)]

        def drag(start, end):
            step = 20 if end > start else -20
            return [*[{"queue_touch": [600, y, True]} for y in range(start, end, step)],
                    {"queue_touch": [600, end, False]}, *[{"advance_ms": 20}] * 40]  # Until the list stands still

        down, up = drag(430, 130), drag(130, 430)
        opened = [*down, 'file_open:part-10.gcode', "route:home", "route:files", *up, *up, *up]
        top = {item["action"]: item["rect"] for item in render("files", data, opened)[0]
               if item["action"].startswith("file_open:")}
        action = next(name for name in top if "part-00" in name)
        x, y, width, height = top[action]
        self.assertGreater(y, 80)
        after = {item["action"]: item["rect"] for item in render(
            "files", data, [*opened, {"tap": [x + width // 2, y + height // 2]}])[0]}
        self.assertIn(action, after)
        self.assertIn(after[action][1], range(80, 200))  # Below a refresh row or not

    @unittest.skipUnless(NEW_LOOK, "For the new look")
    def test_controls_are_large_apart_and_on_the_screen(self):
        def visible(items):
            return [item for item in items if item["action"] and item["rect"][1] < 470]

        for name in ("idle", "printing", "paused", "multi-cfs", "no-cfs", "CFS error"):
            data = states()[name]
            for page in ("home", "move", "heat", "filament", "files", "file", "mapping"):
                with self.subTest(state=name, page=page):
                    items = visible(render(page, data, [])[0])
                    boxes = [(item["action"], *item["rect"]) for item in items]
                    for action, x, y, width, height in boxes:
                        self.assertGreaterEqual(min(width, height), 52, action)
                        self.assertGreaterEqual(x, 0, action)
                        self.assertLessEqual(x + width, 800, action)
                    for i, (first, x, y, width, height) in enumerate(boxes):
                        for second, x2, y2, width2, height2 in boxes[i + 1:]:
                            inside = (x <= x2 and y <= y2 and x2 + width2 <= x + width + 4
                                      and y2 + height2 <= y + height + 4)
                            apart = (x + width <= x2 or x2 + width2 <= x
                                     or y + height <= y2 or y2 + height2 <= y)
                            self.assertTrue(apart or inside, (first, second))

    @unittest.skipUnless(NEW_LOOK, "For the new look")
    def test_every_control_is_9_mm_for_a_finger(self):
        small = {}
        for name, page, data, actions in scenes():
            for item in render(page, data, actions)[0]:
                x, y, width, height = item.get("touch", (0, 0, 0, 0))
                left, top, w, h = item["rect"]
                # Scrolled half out of view: less can be touched than there is.
                cut = top + h > 474 or top < 0 or left < 0 or left + w > 800 or height < h
                if item["enabled"] and width and not cut and min(width, height) < 76:
                    small.setdefault(re.sub(r"[:{].*", "", item["action"]), (name, width, height))
        self.assertEqual(small, {})


if __name__ == "__main__":
    if sys.argv[1:] == ["--record"]:
        if NEW_LOOK:
            sys.exit("Record with a build of the original look; see the top of this file")
        # One line per scene, so that a change shows up as a change of that scene.
        lines = [json.dumps(name) + ": " + json.dumps(controls(render(page, data, actions)[0]),
                                                      sort_keys=True)
                 for name, page, data, actions in scenes()]
        REFERENCE.write_text('{"originals": ' + json.dumps(fingerprints(), indent=1)
                             + ',\n"controls": {\n' + ",\n".join(lines) + "\n}}\n")
    else:
        unittest.main()
