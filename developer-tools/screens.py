#!/usr/bin/env python3
"""Draw every page, dialog and important state of the screen, for looking at them.

    python3 developer-tools/screens.py --output screens                 # everything
    python3 developer-tools/screens.py --output screens "Heat, heating" # one, by its name
    python3 developer-tools/screens.py --list                           # names and files
    python3 developer-tools/screens.py --output screens --vision        # and red-green and gray

Needs a desktop build (out/host) and the generated assets. The bed screw pages need a second build
with -DSCREEN_BED_SCREW_ADJUST=ON -DBED_SCREW_PREVIEW=ON in out/bed; without it they are left out.
"""
import argparse
import copy
import json
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "developer-tools"), str(ROOT / "backend")]
import action_policy  # noqa: E402
import model  # noqa: E402
from demo_snapshot import available_cases, preview_case, preview_scenario  # noqa: E402

SCREENS = []


class Snap(dict):
    """A step: the printer reports these changes."""


def add(group, name, case="idle", page=None, do=(), change=None, bed=False):
    SCREENS.append(dict(group=group, name=name, case=case, page=page, do=list(do), change=change or {},
                        bed=bed))


def file_name(screen):
    words = f"{screen['group']} {screen['name']}".lower().replace("-", " ")
    return re.sub(r"[^a-z0-9]+", "-", words).strip("-") + ".png"


# ---- Changes used more than once ----
WAITING = {"status/box/cfs_ready": False, "status/box/startup_phase": "initializing"}
CFS_ERROR = {"status/box/cfs_ready": False, "status/box/startup_phase": "error",
             "status/box/startup_error": "CFS 1 did not answer"}
NOISE = ("The cable shared by the CFS and motors is full of noise, so nothing on it can be read. Turn the printer off "
         "at its power switch, wait 10 seconds, then turn it on. That can clear it when a restart does not. If it "
         "returns, turn the printer off and check the CFS, motor and belt sensor cables.")  # As the driver says it
CABLE = {"status/serial_485 serial485/line_fault": "flooded", "status/box/cfs_ready": False,
         "status/box/startup_phase": "error", "status/box/startup_error": NOISE}
HELD = {**CABLE, "status/motor_control/line_hold": True}  # The driver refuses every move
QUIET = {"status/motor_control/line_hold": True}  # The noise ended; the motors have not answered yet
PAUSED = {"status/print_stats/state": "paused", "print_stage": ""}
BUTTONS = [{"label": "Continue print", "script": "RESUME", "style": "primary"},
           {"label": "Cancel print", "script": "CANCEL_PRINT", "style": "error"}]


def prompt(title, detail, buttons=None, **more):
    return {"gcode_prompt": {"id": 8, "title": title, "detail": detail, "buttons": buttons or BUTTONS, **more}}


def notice(title, detail="", **more):
    return {"notices": [{"id": 9, "title": title, "detail": detail, "fault": False, **more}]}


GONE_WRONG = "Something appears to have gone wrong with the print. Check it before continuing."
NOT_EXTRUDING = ("Oh-oh… It looks like filament isn't extruding as expected. Check whether the nozzle or "
                 "extruder is blocked.")
RFID = {"slots/0/rfid_identified": True, "slots/0/rfid_percent": 60}
NO_LABEL = {"slots/1": {"slot": "B", "loaded": True}}
NETWORK = 'wifi_select:{"ssid":"Demo network","secured":true}'
LIVE = {"first_run/required": True, "first_run/live_fixture": True, "status/idle_timeout/state": "Ready"}
PACKAGES = {"software": {"connected": True, "automatic": True, "package_id": "set-2", "packages": [
    {"name": "Camera", "version": "2.0-r1", "installed": "1.0-r0", "notes": "Faster previews."},
    {"name": "Camera Support", "version": "2.0-r1", "installed": ""}]}}
SETUP = ["first_run:features", "first_run:experimental", "first_run:hardware"]
CALIBRATING = [*SETUP, "first_run:hardware_confirm", "confirmed", "close"]
ADVANCE = "first_run:calibration_advance"
EVENTS = {"events": [
    {"id": 40 + i, "title": title, "detail": detail, "time": 1700000000 + i * 300, "fault": fault}
    for i, (title, detail, fault) in enumerate((
        ("Preheating", "", False), ("Printer error", "Heater extruder not heating at expected rate\nSee the 'verify_heater' section in docs/Config_Reference.md\n"
         "for the parameters that control this check.", True),
        ("USB drive connected", "", False), ("Loading filament", "", False),
        ("Klipper error", "No trigger on probe after full movement", True),
        ("Waiting for the heated bed and chamber to cool to the temperatures required by the next print", "",
         False)))]}

# ---- Home ----
add("Home", "ready")
add("Home", "ready, light off", change={"status/output_pin chamber_led": {"value": 0}})
add("Home", "ready, four CFS units", "multi-cfs", "home")
add("Home", "ready, no CFS", "no-cfs", "home")
add("Home", "ready, empty CFS", "cfs-empty", "home")
add("Home", "ready, spools without a label", change=NO_LABEL)
add("Home", "CFS starting", change=WAITING)
add("Home", "CFS startup error", change=CFS_ERROR)
add("Home", "CFS offline", change={"status/k2_cfs/online": False})
add("Home", "loading filament", "cfs-loading-home")
add("Home", "homing", "homing", "home")
add("Home", "bed blocked", change={"status/bed_inspection": {"blocked": True, "reason": "Bed debris detected"}})
add("Home", "unread printer error", "cfs-load-failed", "home", ["close"])
add("Home", "update available", "software-available", "home", ["close"])
add("Home", "print starting, heating", "heating", "home")
add("Home", "printing", "printing", "home")
add("Home", "printing, no picture", "printing-no-preview", "home")
add("Home", "printing, picture being prepared", "printing-no-preview", "home",
    change={"platform/print_preview_busy": True})
add("Home", "printing, long status", "printing-status", "home")
add("Home", "printing, longest numbers", "printing-extreme", "home")
add("Home", "printing, dark model", "dark-preview", "home")
add("Home", "printing, loading the next filament", "cfs-print-loading", "home")
add("Home", "printing, unloading filament", "cfs-print-unloading", "home")
add("Home", "paused", "printing", "home", change=PAUSED)
add("Home", "print finished", "printing", "home", change={"status/print_stats/state": "complete",
                                                           "status/virtual_sdcard/progress": 1})
add("Home", "print canceled", "printing", "home", change={"status/print_stats/state": "cancelled"})
add("Home", "print ended in an error", "printing", "home", change={"status/print_stats/state": "error"})
add("Home", "printer unavailable", "shutdown", "home")
add("Home", "printer starting", change={"status/webhooks/state": "startup"})
add("Home", "motors starting", change={"status/motor_control/motor_ready": False})

# ---- Printer ----
add("Home", "cable fault", change=HELD)
add("Home", "cable fault after a restart", change={**CABLE, "status/motor_control/motor_ready": False})
add("Home", "paused by a cable fault", "printing", "home", change={**PAUSED, **HELD})
add("Home", "paused by a cable fault, noise ended", "printing", "home", change={**PAUSED, **QUIET})
add("Printer", "Move", page="move")
add("Printer", "Move, hot nozzle", "heated", "move", change={"heaters/0/current": 220,
                                                             "status/extruder/can_extrude": True,
                                                             "status/extruder/temperature": 220})
add("Printer", "Move, moving", "moving", "move")
add("Printer", "Move, not homed", "motors-off", "move")
add("Printer", "Move, during a print", "printing", "move")
add("Printer", "Heat", page="heat")
add("Printer", "Heat, heating", "heating", "heat")
add("Printer", "Heat, no heaters", page="heat", change={"heaters": []})
add("Printer", "Fans", page="fans")
add("Printer", "Fans, during a print", "printing", "fans")
add("Printer", "Tune, no print", page="tune")
add("Printer", "Tune, printing", "printing", "tune")
add("Printer", "Tune, paused", "printing", "tune", change=PAUSED)
add("Printer", "Tune, no values yet", "printing", "tune", change={"status/gcode_move": {}})
add("Printer", "Calibrate", page="calibration")
add("Printer", "Calibrate, with bed screws", page="calibration", bed=True)
add("Printer", "Calibrate, busy", "calibrating", "calibration")
add("Printer", "Calibrate, during a print", "printing", "calibration")
add("Printer", "Bed map", "mesh")
add("Printer", "Bed map, saved map on view", "mesh", do=["mesh:preview:PLA 60C"])
add("Printer", "Bed map, with a bump", "mesh-bump")
add("Printer", "Bed map, flat bed", "mesh-flat")
add("Printer", "Bed map, none loaded", "mesh-unloaded")
add("Printer", "Bed map, none yet", "mesh-empty")
add("Printer", "Bed map, none yet, printer busy", "mesh-empty-busy")
add("Printer", "Bed map, during a print", "mesh-printing")
add("Printer", "Bed map, none yet, during a print", "mesh-empty-printing")
add("Printer", "Bed map, probing", "meshing", "mesh")
add("Printer", "Printer parts, fans", "parts-fans")
for part, words in (("heatbreak_fan", "hotend fan"), ("extruder_fan", "extruder motor fan"),
                    ("side_fan", "side fan"), ("exhaust_fan", "chamber exhaust"),
                    ("chamber_heater_fan", "chamber heater fan"),
                    ("electronics_fan", "place not known")):
    add("Printer", f"Printer parts, {words}", "parts-fans", do=[f"part:{part}"])
add("Printer", "Printer parts, stopped fan", "parts-fan-failed")
add("Printer", "Printer parts, sensors", "parts-sensors")
add("Printer", "Printer parts, bed sensor", "parts-sensors", do=["part:bed_sensor"])
add("Printer", "Printer parts, chamber sensor", "parts-sensors", do=["part:chamber_sensor"])
add("Printer", "Printer parts, filament sensor", "parts-sensors", do=["part:filament_sensor"])
add("Printer", "Printer parts, none reported", page="parts")
add("Printer", "Clean nozzle, start", page="nozzle_brush")
for step, words in (("moving", "moving"), ("heating", "heating"), ("brushing", "scrub"),
                    ("hands_clear", "hands out"), ("cleaning", "cleaning"), ("done", "finished"),
                    ("cancelled", "stopped"), ("failed", "failed")):
    # The end is only shown to someone who saw the start.
    first = [Snap({"status/nozzle_brush/stage": "cleaning"})] if step in ("done", "cancelled", "failed") else []
    add("Printer", f"Clean nozzle, {words}", f"brush-{step}", "nozzle_brush", [*first, *([Snap()] if first else [])])

# ---- Bed screws ----
B = "Bed screws"
NEXT = "screw:next"
add(B, "introduction", page="calibration", do=["screw:open"], bed=True)
add(B, "preparation", "bed-screws-prtouch-prepare", bed=True)
add(B, "preparation, Cartographer", "bed-screws-cartographer-prepare", bed=True)
add(B, "preparing", page="calibration", do=["screw:open", NEXT, NEXT], bed=True)
add(B, "measuring", "bed-screws-prtouch-survey", bed=True)
RUN = {"enabled": True, "test_runtime": True, "active": True, "session_id": "a", "revision": 2, "step_id": 2,
       "stage": 2}
add(B, "heat soak countdown", page="bed_screw", bed=True, change={"bed_screws": {
    **RUN, "message": "Bed heat soak: 1:15 remaining", "soak_remaining": 75, "prep_steps": [
        {"label": "Homing X, Y, Z", "state": "done"}, {"label": "Heat-soaking bed", "state": "current"},
        {"label": "Meshing bed", "state": "pending"}]}})
add(B, "first bed surface", page="calibration", do=["screw:open", *[NEXT] * 4], bed=True)
add(B, "turn a screw, PR Touch", "bed-screws-prtouch-adjust", bed=True)
add(B, "turn a screw, Cartographer", "bed-screws-cartographer-adjust", bed=True)
add(B, "checking", page="calibration", do=["screw:open", *[NEXT] * 7], bed=True)
add(B, "results", page="calibration", do=["screw:open", *[NEXT] * 12], bed=True)
add(B, "results, first surface", page="calibration", do=["screw:open", *[NEXT] * 12, "screw:toggle_mesh"], bed=True)
add(B, "results, mostly bed curvature", page="calibration",
    do=["screw:open", "screw:options", "screw:outcome:5", "screw:resume", *[NEXT] * 12], bed=True)
add(B, "moving to the next screw", page="bed_screw", bed=True, change={"bed_screws": {**RUN, "stage": 16}})
add(B, "canceling", page="bed_screw", bed=True, change={"bed_screws": {**RUN, "stage": 17, "message": "Cancelling"}})
SLOPE = {"mesh_min": [15, 15], "mesh_max": [335, 335],
         "probed_matrix": [[.02 * x + .01 * y for x in range(5)] for y in range(5)]}
add(B, "results, little more to gain", page="bed_screw", bed=True, change={"bed_screws": {
    **RUN, "stage": 14, "before": SLOPE, "after": SLOPE, "decision": {}}})
add(B, "results, a small trial is possible", page="bed_screw", bed=True, change={"bed_screws": {
    **RUN, "stage": 14, "before": SLOPE, "after": SLOPE, "decision": {"trial_available": True}}})
add(B, "failed", page="bed_screw", bed=True, change={"bed_screws": {
    **RUN, "stage": 15, "message": "Cartographer is unavailable. Check its setup and reopen the wizard."}})

# ---- Filament ----
F = "Filament"
add(F, "Filament", page="filament")
add(F, "Filament, spool in use", "printing", "filament", change=PAUSED)
add(F, "Filament, during a print", "printing", "filament")
add(F, "Filament, RFID and missing label", page="filament", change={**RFID, **NO_LABEL})
add(F, "Filament, reading RFID", page="filament", change={"operations": [
    {"id": 1, "action": "rfid_refresh", "slot": "B", "label": "Reading RFID", "resources": [], "interrupt": False}]})
add(F, "Filament, empty slot chosen", "cfs-empty", "filament", ["slot:B"])
add(F, "Filament, spool holder chosen", page="filament", do=["slot:E"])
add(F, "Filament, loading", "cfs-loading", "filament")
add(F, "Filament, unloading", "cfs-unloading", "filament")
add(F, "Filament, four CFS units", "multi-cfs", "filament")
add(F, "Filament, no CFS", "no-cfs", "filament")
add(F, "Filament, no CFS, saved spool", "no-cfs", "filament", change={"slots": [
    {"slot": "E", "loaded": False, "type": "PETG", "color": "1E88E5", "name": "Demo PETG"}]})
add(F, "Filament, no CFS, during a print", "no-cfs", "filament", change={"status/print_stats/state": "printing"})
add(F, "Filament, no CFS, CFS startup error", "no-cfs", "filament", change=CFS_ERROR)
add(F, "Filament, CFS starting", page="filament", change=WAITING)
add(F, "Filament, CFS startup error", page="filament", change=CFS_ERROR)
add(F, "Filament, cable fault", page="filament", change=HELD)
add(F, "Filament, no CFS, cable fault", "no-cfs", "filament", change=HELD)
add(F, "Filament, old CFS error, manual use allowed", page="filament",
    change={**CFS_ERROR, "status/box/cfs_manual_ready": True})
add(F, "Filament, CFS connection lost", page="filament", change={"status/k2_cfs/online": False})
PREFS = {"prefs/cfs_auto_refill": True, "prefs/cfs_insertion_read": True, "prefs/cfs_startup_read": False}
add(F, "CFS options", page="refill", change=PREFS)
add(F, "CFS options, Release supported", page="refill", change={**PREFS, "status/k2_cfs/release_supported": True})
add(F, "CFS options, no CFS", "no-cfs", "refill")
SAME = {f"slots/{i}": {"slot": "ABCD"[i], "loaded": True, "type": "PLA", "name": "Demo PLA",
                       "color": "5035CE" if i < 2 else "4F9F73", "nozzle_temp": 220} for i in range(4)}
add(F, "Refill order", page="refill_sequence", change={**SAME, "refill": [["A", "B"], ["C", "D"]]})
add(F, "Refill order, no matching spools", page="refill_sequence")
add(F, "Edit spool", page="filament", do=["edit_slot"])
add(F, "Edit spool, no details yet", page="filament", do=["slot:B", "edit_slot"], change=NO_LABEL)
add(F, "Edit spool, read by RFID", page="filament", do=["rfid_details"], change=RFID)
add(F, "Edit spool, locked by the print", "printing", "filament", ["rfid_details"])
MATERIALS = {"materials": [{"name": f"Demo {kind}", "type": kind, "nozzle_temp": 220} for kind in
                           ("PLA", "PLA-CF", "PETG", "PETG-CF", "ABS", "ASA", "TPU", "PA-CF", "PC")]}
add(F, "Edit spool, CFS gone", page="filament", do=["edit_slot", Snap({"slots": []}), "route:edit"])
add(F, "Choose material", page="filament", do=["edit_slot", "route:materials"], change=MATERIALS)
add(F, "Choose material, filtered", page="filament", do=["edit_slot", "route:materials", "filter:PETG"], change=MATERIALS)
add(F, "Choose material, nothing found", page="filament", do=["edit_slot", "route:materials", "filter:TPU"])
add(F, "Choose color", page="filament", do=["edit_slot", "route:colors"])
add(F, "Choose color, one chosen", page="filament", do=["edit_slot", "route:colors", "color:FF8000", "route:colors"])

# ---- Files ----
add("Files", "Files", page="files")
add("Files", "Files, none", page="files", change={"files": []})
add("Files", "Files, refresh failed", page="files", change={"files_refresh": {"busy": False, "error": "Printer files could not be read. Check the connection."}})
PULL = [{"queue_touch": [620, 130 + 12 * i, 1]} for i in range(18)]
add("Files", "Files, pulled down", page="files", do=PULL)
add("Files", "Files, during a print", "printing", "files")
add("Files", "File chosen", page="file")
add("Files", "File chosen, being read", "file-reading", "file")
add("Files", "File chosen, no picture", "file-no-preview", "file")
add("Files", "File chosen, during a print", "printing", "file")
add("Files", "Videos", page="recordings")
add("Files", "Videos, being refreshed", page="recordings", do=[{"queue_touch": [450, 130 + 12 * i, i < 18]} for i in range(19)])
add("Files", "Videos, none", page="recordings", change={"platform/recordings": []})
CHOSEN = ["review_mapping"]
add("Files", "Print start", "mapping", "file", CHOSEN)
add("Files", "Print start, different color", "similar-spools", "file", CHOSEN)
add("Files", "Print start, different material", "mapping", "file", CHOSEN,
    change={"metadata/suggested_mapping": {"0": "2A", "1": "2B", "2": "3C"}})
add("Files", "Print start, no spool chosen", "mapping", "file", CHOSEN,
    change={"metadata/suggested_mapping": {}})
add("Files", "Print start, CFS starting", "mapping", "file", CHOSEN, change=WAITING)
add("Files", "Print start, during a print", "printing", "mapping")
add("Files", "Choose a spool", "mapping", "file", [*CHOSEN, "mapping_pick:0"])
add("Files", "Choose a spool, no close color", "similar-spools", "file", [*CHOSEN, "mapping_pick:2"])
add("Files", "Choose a spool, none known", "no-cfs", "file", [*CHOSEN, "mapping_pick:0"], change={"slots": []})

# ---- During a print ----
D = "During a print"
SKIP = ["skip_pick:2", "exclude", "skip_confirm"]
add(D, "Skip an object, list", "printing", "objects")
add(D, "Skip an object, one chosen", "printing", "objects", SKIP[:1])
add(D, "Skip an object, question", "printing", "objects", SKIP[:2])
add(D, "Skip an object, waiting", "printing", "objects", SKIP)
add(D, "Skip an object, waiting for a filament change", "printing", "objects", SKIP,
    change={"status/k2_cfs/change_pending": True})
add(D, "Skip an object, skips from its next layer", "printing", "objects",
    change={"status/exclude_object/excluded_objects": ["Part_2"], "status/exclude_object/skipped_objects": []})
add(D, "Skip an object, one skipped", "printing", "objects",
    change={"status/exclude_object/excluded_objects": ["Part_2"]})
add(D, "Skip an object, last object", "printing", "objects", ["skip_pick:3", "exclude"],
    change={"status/exclude_object/excluded_objects": ["Part_1", "Part_2"],
            "status/exclude_object/current_object": "Part_3"})
add(D, "Skip an object, refused", "printing", "objects", SKIP, change=notice(
    "Skipping objects failed", "Part_2 is still being purged. Try again after the color change."))
add(D, "Skip an object, not confirmed", "printing", "objects",
    [*SKIP, Snap({"results": [{"id": 901, "action": "exclude", "success": True}]}), {"advance_ms": 6000},
     Snap({"results": [{"id": 901, "action": "exclude", "success": True}], "status/virtual_sdcard/progress": .5})])
add(D, "Skip an object, no labels in the file", "printing", "objects", change={"status/exclude_object/objects": []})
add(D, "Skip an object, no print", page="objects")
add(D, "Print problem", "printing", "failed_print", change={**PAUSED, **prompt("Print needs attention", GONE_WRONG)})
add(D, "Filament not extruding", "printing", "no_extrusion", change={
    **PAUSED, "status/print_watch/no_extrusion_prompt_active": True,
    **prompt("Filament may not be extruding", NOT_EXTRUDING)})
add(D, "Bed blocked", page="bed_debris", change={"status/bed_inspection": {"blocked": True, "reason": "Bed debris detected"}})
add(D, "Question from the printer", "printing", "home", change=prompt(
    "Filament runout", "Load filament, then continue.",
    [{"label": word, "script": word} for word in ("Load", "Purge more", "Retry", "Resume")]))
add(D, "Question from the printer, long answers", "printing", "home", change=prompt(
    "Filament runout", "Load filament, then continue.", [{"label": word, "script": "RESUME"} for word in (
        "Load the next spool and purge until the old color is completely gone",
        "Purge more", "Retry the last filament change from the beginning", "Stop")]))
add(D, "Question from the printer, being answered", "printing", "home", change=prompt(
    "Filament runout", "Load filament, then continue.", [{"label": "Resume", "script": "RESUME"}], busy=True))

# ---- Problems and logs ----
P = "Problems"
for case, words in (("place", "motor, with a place"), ("cutter", "motor, at the cutter"),
                    ("chute", "motor, at the chute"), ("homing", "motor, while homing"),
                    ("bed", "bed motor"), ("unknown", "motor, place not known")):
    add(P, f"Printer stopped, {words}", f"fault-{case}", "printer_status")
add(P, "Printer stopped, fan", "fan-fault", "printer_status")
add(P, "Printer unavailable", "shutdown", "printer_status")
add(P, "Printer unavailable, long message", "shutdown", "printer_status", change={
    "status/webhooks/state_message": "Heater verification failed. Inspect the heater. " * 20})
add(P, "Restart failed", "shutdown", "printer_status", change={
    "result": {"id": 3, "action": "firmware_restart", "success": False, "error": "Klipper did not answer in time"}})
add(P, "Cable fault after a restart", page="printer_status",
    change={**CABLE, "status/motor_control/motor_ready": False})
add(P, "Cable fault", page="printer_status", change=HELD)
add(P, "Cable fault during a print", "printing", "printer_status", change={**PAUSED, **HELD})
add(P, "Cable fault, noise ended", "printing", "printer_status", change={**PAUSED, **QUIET})
add(P, "Printer status, ready", page="printer_status")
add(P, "Printer status, starting", page="printer_status", change={"status/webhooks/state": "startup"})
add(P, "Printer status, expected restart", page="printer_status", change={"klipper_restarting": True})
add(P, "Status log", page="history", change=EVENTS)
add(P, "Status log, empty", page="history")
add(P, "Error log", page="errors", change=EVENTS)
add(P, "Error log, one opened", page="errors", do=["error_event:41"], change=EVENTS)
add(P, "Error log, empty", page="errors")

# ---- Settings ----
S = "Settings"
add(S, "General", page="settings")
add(S, "Display", page="display")
add(S, "Display, other highlight color", page="display", change={"prefs/accent": "#f39c12", "prefs/brightness": 50})
add(S, "Light and idle timers", page="timers")
add(S, "Language", page="language")
add(S, "Network", page="network")
add(S, "Wi-Fi", page="wifi")
add(S, "Wi-Fi, not connected", page="wifi", change={"wifi/ssid": "", "wifi/ip_address": "", "wifi/rssi": "",
                                                       "wifi/wpa_state": "DISCONNECTED"})
add(S, "Wi-Fi, connecting", "wifi-connecting", "wifi")
add(S, "Choose Wi-Fi", page="networks")
add(S, "Choose Wi-Fi, scanning", "wifi-scanning", "networks")
add(S, "Choose Wi-Fi, none found", page="networks", change={"wifi/networks": []})
add(S, "Ethernet", page="ethernet")
add(S, "Ethernet, no cable", page="ethernet", change={"platform/interfaces/ethernet": {"link": False, "address": ""}})
add(S, "Storage", page="storage")
add(S, "Storage, drive ejected", "usb-ejected", "storage")
add(S, "Storage, during a print", "printing", "storage")
add(S, "USB drive", page="usb")
add(S, "USB drive, ejected", "usb-ejected", "usb")
add(S, "USB drive, none", page="usb", change={"platform/usb": None})
add(S, "USB drive, not mounted", page="usb", change={"platform/usb": {"mounted": False, "ejected": False}})
READY = {"available": True, "enabled": True, "running": True}
add(S, "Features", page="software", change={"software_controls/ssh": READY,
    "software_controls/webui": {"available": True, "id": "fluidd"}, "software_controls/bridge": READY})
add(S, "Features, services unavailable", page="software")
add(S, "Print Watch", page="print_watch", change={
    "software_controls/bed_debris": READY, "software_controls/failed_print": {"available": True, "enabled": False},
    "software_controls/no_extrusion": READY})
add(S, "Creality Bridge", "bridge-switches")
add(S, "Creality Bridge, not registered", "bridge-register")
add(S, "Creality Bridge, registered", "bridge-registered")
add(S, "Creality Bridge, error", "bridge-registered", change={"software_controls/bridge/error": "Creality Bridge could not reach the service. Check the network and try again."})
add(S, "Creality Bridge, off", page="creality_bridge", change={"software_controls/bridge": {
    "available": True, "enabled": False, "running": False, "registration": {}}})
add(S, "Hardware", page="hardware")
add(S, "Hardware, a change to apply", page="hardware", do=["hardware_preview:dxc2"],
    change={"status/idle_timeout/state": "Ready"})
add(S, "Hardware, a change to apply, printer moving", page="hardware", do=["hardware_preview:dxc2"])
add(S, "Cartographer", "cartographer-settings")
add(S, "Cartographer, on", "cartographer-settings", change={"cartographer/enabled": True, "status/idle_timeout/state": "Ready"})
add(S, "System", page="system")
add(S, "System, saving boot firmware", page="system", change={"boot_firmware/pending": True})
add("Dialogs", "Change the boot firmware", page="system", do=["boot_select:creality"])
add(S, "Machine information", page="machine")
add(S, "Time zone", page="timezone")
add(S, "Time zone, other one chosen", page="timezone", do=["timezone_pick:Europe/Madrid"])
add(S, "Time zone, none known", page="timezone", change={"timezone_presets": []})
add(S, "Logs", page="help")
add(S, "Logs, no USB drive", page="help", change={"platform/usb": None})
add(S, "Restart", page="restart")
add(S, "Software updates", "software-current", "update", ["close"])
add(S, "Software updates, firmware available", "software-available", "update")
add(S, "Software updates, checking", "software-current", "update", ["close"], change={"software_pending": True})
add(S, "Software updates, installing", "software-current", "update", ["close"],
    change={"software/stage": "Installing packages"})
add(S, "Software updates, not connected", page="update", change={"software": {"connected": False}})
add(S, "Installed software", "software-installed")
add(S, "Installed software, none", page="installed", change={"software_inventory": {}, "software/installed": []})

# ---- Dialogs ----
Q = "Dialogs"
add(Q, "Stop the print", "printing", "home", ["cancel_print"])
add(Q, "Stop a problem print", "printing", "failed_print", ["failed_print_cancel"],
    change={**PAUSED, **prompt("Print needs attention", GONE_WRONG)})
add(Q, "Turn the motors off", "motors-on", "move", ["motor_toggle"])
add(Q, "Start a calibration", page="calibration", do=["calibrate:tilt"])
add(Q, "Save configuration", page="calibration", do=["calibrate:save"],
    change={"status/configfile/save_config_pending": True})
add(Q, "Delete a bed map", "mesh-delete")
add(Q, "Load from the spool holder", "empty-extruder", "filament", ["slot:E", "load"])
add(Q, "Unload or Release", page="refill", do=["release"], change={**PREFS, "status/k2_cfs/release_supported": True})
add(Q, "Release after an unfinished cut", page="filament", do=["unload"], change={
    "status/k2_cfs/release_supported": True, "status/k2_cfs/cut_unfinished": True,
    "unload_failed": True})  # The service reports both together
add(Q, "Reset spool details", page="filament", do=["edit_slot", "reset_spool"])
add(Q, "Discard spool changes", page="filament", do=["edit_slot", "route:colors", "color:FF8000", "cancel_edit"])
add(Q, "Delete a file", page="files", do=['file_delete:{"action":"file","path":"part.gcode"}'])
add(Q, "Join an open network", page="networks", do=['wifi_select:{"ssid":"Guest network","secured":false}'])
add(Q, "Format USB", page="usb", do=["usb_format"])
add(Q, "Delete Creality Cloud registration", "bridge-registered", do=["bridge_delete"])
add(Q, "Restart Klipper", page="restart", do=["restart:klipper"])
add(Q, "Restart firmware", page="restart", do=["restart:firmware"])
add(Q, "Reboot", page="restart", do=["system_reboot"])
LOADED = {"status/filament_switch_sensor filament_sensor/filament_detected": True}
add(Q, "Cartographer not connected", page="hardware", do=["hardware_preview:cartographer"],
    change={"cartographer_device_connected": False})
add(Q, "Notice", "cfs-load-failed")
add(Q, "Notice, new spool", page="home", do=[Snap({"notices": [
    {"id": 1, "title": "New filament in slot 1D", "detail": "Choose the material and color.",
     "filament_slot": "D"}],
    "first_run/required": False})])
add(Q, "Notice, unload failed", "cfs-unload-failed")
add(Q, "Notice, Resume refused by the driver", "printing", "home", change={**PAUSED, **QUIET, "notices": [
    {"id": 9, "title": "Resuming failed", "fault": True,
     "detail": "The motors can't be read yet, so nothing may move. " + NOISE}]})
add(Q, "Notice, pull the filament out", "cfs-release-held")
add(Q, "Notice, Wi-Fi connected", "wifi-connected", "wifi")
add(Q, "Notice, Wi-Fi failed", "wifi-failed", "wifi")
add(Q, "Notice, value out of range", "printing", "tune",
    ["tune_input:speed", "number:9", "number:9", "number:9", "number:Set"])
add(Q, "Notice, invalid color", page="filament",
    do=["edit_slot", "route:colors", "color_hex", "key:z", "key_done"])
add(Q, "Notice, Creality Cloud registration needed", "bridge-register", do=["bridge_cloud_toggle"])
add(Q, "Notice, long", page="home", change=notice("Request failed", "\n".join(
    f"Line {i:02}: diagnostic information" for i in range(30))))
add(Q, "Printer stopped", "error", "home")
for action, page, words in (("ssh_help", "software", "SSH"), ("webui_help", "software", "WebUI"),
                            ("timelapse_help", "settings", "Time-lapse"),
                            ("foreign_object_help", "print_watch", "Foreign objects"),
                            ("failed_print_help", "print_watch", "Failed prints"),
                            ("no_extrusion_help", "print_watch", "Extrusion failures"),
                            ("boot_help", "system", "Boot firmware"), ("update_help", "update", "Automatic updates")):
    add(Q, f"Help, {words}", page=page, do=[action])
for action, words in (("bridge_help", "Creality Bridge"), ("bridge_print_help", "Creality Print"),
                      ("bridge_registration_help", "Creality Cloud")):
    add(Q, f"Help, {words}", "bridge-register", do=[action])
add(Q, "Nozzle temperature", page="heat", do=["temperature:extruder"])
add(Q, "Bed temperature", "heating", "heat", ["temperature:heater_bed"])
add(Q, "Chamber temperature", page="heat", do=["temperature:chamber"])
add(Q, "Spool temperature", page="filament", do=["edit_slot", "draft_temperature"])
add(Q, "Number pad, temperature", page="heat", do=["temperature:extruder", "temp_input"])
add(Q, "Number pad, position", page="move", do=["position:X"])
add(Q, "Number pad, print speed", "printing", "tune", ["tune_input:speed"])
add(Q, "Number pad, flow", "printing", "tune", ["tune_input:flow"])
add(Q, "Number pad, Z offset", "printing", "tune", ["tune_input:z_offset"])
add(Q, "Number pad, coil offset", "cartographer-settings", do=["hardware_offset:x_offset"])
add(Q, "Number pad, bed screw temperature", "bed-screws-prtouch-prepare", do=["screw:temperature:heater_bed"], bed=True)
add(Q, "Find on printer, enlarged", "fault-place", "printer_status", [{"tap": [230, 226]}])
add(Q, "Find on printer, from the bed map", "mesh-bump", do=["SHOW"])
add(Q, "Update available", "software-notification")
add(Q, "Update details", "software-release")
add(Q, "Update details, one part", "software-release", do=["update_section:1"])
add(Q, "Update question", "software-release", do=["update_install"])
BUSY = Snap({"status/print_stats/state": "printing"})
add(Q, "Update question, printer busy", "software-release", None, ["update_install", BUSY])
add(Q, "Update question, filament loaded", "software-release", do=["update_install"], change=LOADED)
add(Q, "Package updates, list", page="update", do=["update_review"], change=PACKAGES)
add(Q, "Package updates, one package", page="update", do=["update_review", "update_section:0"], change=PACKAGES)
add(Q, "Package updates, none", "software-current")

# ---- Keyboards ----
K = "Keyboards"
add(K, "Wi-Fi password, lower case", page="networks", do=[NETWORK])
add(K, "Wi-Fi password, next letter capital", page="networks", do=[NETWORK, "key:d", "key_shift"])
add(K, "Wi-Fi password, caps lock", page="networks", do=[NETWORK, "key_shift", "key_shift", "key:D"])
add(K, "Wi-Fi password, numbers", page="networks", do=[NETWORK, "key_symbols"])
add(K, "Wi-Fi password, more symbols", page="networks", do=[NETWORK, "key_symbols", "key_more"])
add(K, "Wi-Fi password, shown", page="networks", do=[NETWORK, *("key:" + c for c in "Demopass"), "key_eye"])
add(K, "Color code", page="filament", do=["edit_slot", "route:colors", "color_hex"])
add(K, "Name of a bed map", "mesh", do=["mesh:rename:Demo bed"])

# ---- First setup ----
W = "First setup"
add(W, "Welcome", page="first_run")
add(W, "Skip setup", page="first_run", do=["first_run:skip"])
add(W, "Wi-Fi", page="first_run", do=["first_run:start"])
add(W, "Wi-Fi, scanning", page="first_run", do=["first_run:start"], change={**LIVE, "wifi/networks": []})
add(W, "Wi-Fi, none found", page="first_run", do=["first_run:start", {"advance_ms": 15001}],
    change={**LIVE, "wifi/networks": []})
add(W, "Wi-Fi, password", page="first_run", do=["first_run:start", NETWORK])
add(W, "Wi-Fi, connecting", page="first_run", change=LIVE,
    do=["first_run:start", 'wifi_select:{"ssid":"Guest network","secured":false}', "confirmed"])
OFFERED = {f"software_controls/{key}": READY for key in ("ssh", "bridge", "bed_debris", "failed_print", "no_extrusion")}
OFFERED["software_controls/webui"] = {"available": True, "id": "fluidd"}
add(W, "Features", page="first_run", do=SETUP[:1], change=OFFERED)
add(W, "Features, unavailable", page="first_run", do=SETUP[:1])
add(W, "Experimental features", page="first_run", do=SETUP[:2], change=OFFERED)
add(W, "Installed mods", page="first_run", do=SETUP)
add(W, "Cartographer", page="first_run", do=[*SETUP, "first_run:cartographer"])
add(W, "Before calibration", page="first_run", do=[*SETUP, "first_run:hardware_confirm"])
add(W, "Before calibration, mods changed", page="first_run",
    do=[*SETUP, "hardware_preview:dxc2", "first_run:hardware_confirm"], change=LIVE)
add(W, "Applying settings", page="first_run", change=LIVE,
    do=[*SETUP, "hardware_preview:dxc2", "first_run:hardware_confirm", "confirmed"])
add(W, "Waiting for motors", page="first_run", do=[*SETUP, "first_run:hardware_confirm", "close"],
    change={**LIVE, "status/motor_control/motor_ready": False})
add(W, "Calibration, first step", page="first_run", do=CALIBRATING)
add(W, "Calibration, one failed", page="first_run", do=[*CALIBRATING, ADVANCE, "first_run:calibration_fail", ADVANCE])
SAVING = [*CALIBRATING, ADVANCE, "first_run:calibration_fail", *[ADVANCE] * 3]
add(W, "Saving calibration", page="first_run", do=SAVING)
add(W, "Restarting Klipper", page="first_run", do=[*SAVING, "first_run:calibration_saved"])
add(W, "Some calibrations failed", page="first_run",
    do=[*SAVING, "first_run:calibration_saved", "first_run:calibration_ready"])

# ---- Start, updates and waiting ----
G = "Whole screen"
add(G, "Touchscreen service lost", "service-lost")
add(G, "Restart page, Klipper restarting", page="restart", do=["restart:klipper", "confirmed", Snap({"status/webhooks/state": "startup"})])
add(G, "Rebooting", page="restart", do=["system_reboot", "confirmed"])
add(G, "Saving logs", "log-export")
add(G, "Updating firmware", change={"firmware_updating": True, "software/stage": "Downloading firmware", "connected": False})
add(G, "Updating packages", page="update", change={"package_updating": True, "software/stage": "Installing packages"})
add(G, "Packages updated", page="update", do=[Snap({"software": {"package_success": "job"}, "package_updating": False}),
                                               Snap({"package_updating": False})], change={"package_updating": True})
add(G, "Applying hardware settings", "hardware-applying")
add(G, "Hardware change failed", page="hardware",
    change={"cartographer/error": "Klipper did not come back in time", "status/webhooks/state": "error"})

SIGHT = {  # Machado, Oliveira and Fernandes 2009, applied to linear light
    "red-green-deutan": ((.367322, .860646, -.227968), (.280085, .672501, .047413), (-.011820, .042940, .968881)),
    "red-green-protan": ((.152286, 1.052583, -.204868), (.114503, .786281, .099216), (-.003882, -.048116, 1.051998)),
    "gray": ((.2126, .7152, .0722),) * 3,
}


def changed(data, change):
    data = copy.deepcopy(data)
    for path, value in change.items():
        *parents, last = path.split("/")
        place = data
        for key in parents:
            if isinstance(place, list):
                place = place[int(key)]
            else:
                if place.get(key) is None:
                    place[key] = {}
                place = place[key]
        if isinstance(place, list):
            place[int(last)] = copy.deepcopy(value)
        else:
            place[last] = copy.deepcopy(value)
    data["availability"] = action_policy.availability(
        data["status"], data.get("connected", True), data.get("operations", []))
    data["filament_activity"] = model.filament_activity(data["status"], data.get("operations", []))
    return data


def prepare(screen):
    """The page, the printer's data and the steps that lead to a screen."""
    known = screen["case"] in available_cases()
    case = (preview_case if known else preview_scenario)(screen["case"])
    preview = case.get("preview", {})
    data = changed(case, screen["change"])
    page = screen["page"] or preview.get("page", "home")
    steps = list(preview.get("actions", [])) if not screen["page"] or page == preview.get("page") else []
    return page, data, steps + [
        {"snapshot": changed(data, step)} if isinstance(step, Snap) else step for step in screen["do"]]


def draw(screen, builds, geometry=None):
    """The picture, or why there is none."""
    from PIL import Image
    binary = builds["bed" if screen["bed"] else "host"] / "k2-unlocked-screen"
    if not binary.exists():
        return f"needs {binary}"
    page, data, steps = prepare(screen)
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory)

        def run():
            (path / "data.json").write_text(json.dumps(data))
            (path / "steps.json").write_text(json.dumps(steps))
            return subprocess.run(
                [str(binary), "--assets", str(ROOT / "assets/generated"), "--fixture", str(path / "data.json"),
                 "--page", page, "--actions", str(path / "steps.json"), "--snapshot", str(path / "screen.ppm"),
                 "--geometry", str(path / "items.json")], capture_output=True, text=True, timeout=30)

        if "SHOW" in steps:  # The action holds a place that only the running screen knows.
            steps.remove("SHOW")
            run()
            steps.append(next(item["action"] for item in json.loads((path / "items.json").read_text())
                              if (item["action"] or "").startswith("show_where:")))
        result = run()
        if result.returncode:
            return f"failed: {result.stderr[-300:]}"
        if "issing" in result.stderr:
            print(screen["name"], result.stderr[-200:], file=sys.stderr)
        if geometry:
            geometry.write_text((path / "items.json").read_text())
        with Image.open(path / "screen.ppm") as image:
            return image.convert("RGB")


def seen_as(image, matrix):
    import numpy
    from PIL import Image
    light = numpy.asarray(image) / 255
    light = numpy.where(light <= .04045, light / 12.92, ((light + .055) / 1.055) ** 2.4)
    light = numpy.clip(light @ numpy.array(matrix).T, 0, 1)
    light = numpy.where(light <= .0031308, light * 12.92, 1.055 * light ** (1 / 2.4) - .055)
    return Image.fromarray((light * 255).round().astype("uint8"))


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("names", nargs="*", help="only screens whose group and name contain one of these")
    parser.add_argument("--output", type=Path, default=Path("screens"))
    parser.add_argument("--host", type=Path, default=ROOT / "out/host")
    parser.add_argument("--bed", type=Path, default=ROOT / "out/bed")
    parser.add_argument("--vision", action="store_true", help="also as seen with red-green color blindness and in gray")
    parser.add_argument("--list", action="store_true")
    options = parser.parse_args()
    files = [file_name(screen) for screen in SCREENS]
    assert len(set(files)) == len(files), sorted(f for f in files if files.count(f) > 1)
    chosen = [screen for screen in SCREENS if not options.names or any(
        name.lower() in f"{screen['group']}: {screen['name']}".lower() for name in options.names)]
    if options.list:
        for screen in chosen:
            print(f"{screen['group']}\t{screen['name']}\t{file_name(screen)}")
        return 0
    options.output.mkdir(parents=True, exist_ok=True)
    builds, missing = {"host": options.host, "bed": options.bed}, 0
    with ThreadPoolExecutor(6) as pool:
        for screen, image in zip(chosen, pool.map(lambda screen: draw(screen, builds), chosen)):
            if isinstance(image, str):
                missing += 1
                print(f"{screen['group']}: {screen['name']}: {image}", file=sys.stderr)
                continue
            image.save(options.output / file_name(screen))
            for name, matrix in SIGHT.items() if options.vision else ():
                (options.output / name).mkdir(exist_ok=True)
                seen_as(image, matrix).save(options.output / name / file_name(screen))
    print(f"{len(chosen) - missing} of {len(chosen)} drawn in {options.output}")
    return missing > 0


if __name__ == "__main__":
    sys.exit(main())
