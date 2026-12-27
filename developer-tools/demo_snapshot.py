#!/usr/bin/env python3
"""Write synthetic preview data without contacting a printer or starting services."""

import argparse
import json
import math
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FIXTURES = Path(__file__).resolve().parent / "fixtures"
CASES = FIXTURES / "cases"
sys.path.insert(0, str(ROOT / "backend"))
import action_policy
import firmware_updates
import model
import parts
from service import Service


def snapshot(printing=False):
    with tempfile.TemporaryDirectory(prefix="k2-unlocked-demo-") as directory:
        config = Path(directory) / "screen.cfg"
        config.write_text("[brand]\nmodel: Demo 3D printer\n[screen]\n")
        service = Service(config)
        service.connected = True
        service.boot_firmware["id"] = "unlocked"
        service.settings = {
            "extruder": {"min_temp": 0, "max_temp": 300, "min_extrude_temp": 170},
            "heater_bed": {"min_temp": 0, "max_temp": 110},
            "hark_chamber": {"max_target": 60},
            "heater_generic chamber_heater": {"min_temp": 0, "max_temp": 80},
            "stepper_x": {"position_min": 0, "position_max": 300},
            "stepper_y": {"position_min": 0, "position_max": 300},
            "stepper_z": {"position_min": 0, "position_max": 300},
            "bed_mesh": {"mesh_min": [10, 10], "mesh_max": [290, 290]},
            "gcode_macro _prepare_print_mesh": {},
            "z_tilt": {},
            "resonance_tester": {},
            "k2_belt_tension": {},
            "k2_cfs": {},
            "fan": {},
            "fan_generic auxiliary_fan": {},
            "fan_generic exhaust_fan": {},
            "heater_fan hotend_fan": {},
        }
        service.status = {
            "webhooks": {"state": "ready"},
            "motor_control": {"motor_ready": True},
            "nozzle_brush": {"stage": "idle", "result": "", "message": ""},
            "print_stats": {
                "state": "printing" if printing else "standby",
                "filename": "Demo print.gcode" if printing else "",
                "print_duration": 1800 if printing else 0,
            },
            "virtual_sdcard": {"calibrate": False, "progress": 0.4 if printing else 0},
            "toolhead": {"homed_axes": "xyz"},
            "stepper_enable": {
                "steppers": {"stepper_x": True, "stepper_y": True, "stepper_z": True}
            },
            "gcode_move": {
                "position": [150, 150, 10],
                "gcode_position": [150, 150, 10],
                "speed_factor": 1,
                "extrude_factor": 1,
                "homing_origin": [0, 0, 0],
            },
            "extruder": {"temperature": 29, "target": 0, "can_extrude": False},
            "heater_bed": {"temperature": 25, "target": 0},
            "temperature_sensor chamber_temperature": {"temperature": 24},
            "hark_chamber": {"requested": 0},
            "output_pin chamber_led": {"value": 1},
            "fan": {"speed": 0.5},
            "fan_generic auxiliary_fan": {"speed": 0.25},
            "fan_generic exhaust_fan": {"speed": 0},
            "heater_fan hotend_fan": {"speed": 0},
            "k2_cfs": {
                "fitted": True,
                "online": True,
                "active_slot": "A",
                "temperature": 24,
                "humidity": 25,
            },
            "hark_cfs_slots": {
                "map_targets": ["A", "B", "C", "D", "E"],
                "map_tools": ["T0", "T1", "T2", "T3"],
                "slots": {
                    letter: {
                        "loaded": True,
                        "type": "PLA",
                        "name": "Demo PLA",
                        "color": color,
                        "nozzle_temp": 220,
                    }
                    for letter, color in zip(
                        "ABCD", ["5035CE", "E34C55", "4F9F73", "EDCE52"]
                    )
                },
            },
        }
        service.materials = [{"name": "Demo PLA", "type": "PLA", "nozzle_temp": 220}]
        service.files = [
            {"path": path, "modified": 1700000000 - i * 3600, "size": 10000 + i * 1000}
            for i, path in enumerate(
                (
                    "Demo print.gcode",
                    "Storage tray.gcode",
                    "Cable clips.gcode",
                    "Tool stand.gcode",
                )
            )
        ]
        service.selected_file = "Demo print.gcode"
        service.metadata[service.selected_file] = {
            "estimated_time": 4500,
            "layer_count": 250,
            "filament_weight_total": 30,
            "filaments": [{"tool": 0, "type": "PLA", "colour": "5035CE"}],
            "suggested_mapping": {"0": "A"},
        }
        service.platform = {
            "timezone": "Etc/GMT+5",
            "model": "K2 Plus",
            "serial": "DEMO",
            "free": "12 GB free",
            "usb": {"mounted": True, "model": "Demo USB drive"},
            "usb_free": "8 GB free",
            "timelapse": {"enabled": True},
            "recordings": [
                {"path": name, "modified": 1795387354 - index * 3600}
                for index, name in enumerate(
                    ("Storage tray.mp4", "Cable clips.mp4", "Tool stand.mp4")
                )
            ],
            "interfaces": {"ethernet": {"link": True, "address": "192.0.2.20"}},
            "wifi": {
                "wpa_state": "COMPLETED",
                "ssid": "Demo network",
                "ip_address": "192.0.2.21",
                "rssi": "-52 dBm",
            },
        }
        service.wifi.networks = [
            ["Demo network", -52, True],
            ["Guest network", -68, False],
        ]
        return service.snapshot()


SCENARIOS = (
    "idle",
    "cfs-colours",
    "similar-spools",
    "cfs-empty",
    "idle-lit",
    "spool-inserted",
    "spool-removed",
    "file-reading",
    "file-no-preview",
    "printing-no-preview",
    "heated",
    "multi-cfs",
    "heating",
    "empty-extruder",
    "multi-cfs-loading",
    "cfs-load-failed",
    "cfs-unload-failed",
    "cfs-release-held",
    "cfs-print-loading",
    "cfs-print-unloading",
    "printing",
    "error",
    "loading",
    "homing",
    "meshing",
    "mesh",
    "mesh-empty",
    "mesh-empty-printing",
    "mesh-empty-busy",
    "moving",
    "mesh-unloaded",
    "mesh-flat",
    "mesh-printing",
    "motors-off",
    "load",
    "unload",
    "notice",
    "disconnected",
    "shutdown",
    "fault-place",
    "fault-cutter",
    "fault-chute",
    "fault-homing",
    "fault-bed",
    "fault-unknown",
    "mesh-bump",
    "parts-fans",
    "parts-fans-pro",
    "parts-fan-failed",
    "parts-sensors",
    "parts-sensors-pro",
    "fan-fault",
    "calibrating",
    "refreshing-files",
    "log-export",
    "wifi-scanning",
    "wifi-connecting",
    "usb-ejected",
    "printing-long",
    "printing-extreme",
    "printing-status",
    "dark-preview",
    "wifi-connected",
    "wifi-failed",
    "brush-moving",
    "brush-heating",
    "brush-brushing",
    "brush-hands_clear",
    "brush-cleaning",
    "brush-done",
    "brush-cancelled",
    "brush-failed",
)

# Motor faults as the K2 Klipper driver reports them: words, then data.
CHECK_PATH = (
    "1. Look for plastic, a raised plate, or a head part hitting the door or frame.\n"
    "2. Check the belts for rubbing or fraying.\n"
)
RESTART = "3. Clear the bed, restart firmware, then home. If it returns, "
MOTOR_FAULTS = {
    "fault-place": (
        "Where: back left (about X12 Y245), moving toward the front.",
        CHECK_PATH + RESTART + "stop; share klippy.log.",
        {"axes": ["x"], "position": [12, 245, 20], "direction": [0, -1, 0]},
    ),
    "fault-cutter": (
        "Where: at the filament cutter, on the left side (about X-8 Y200), "
        "moving toward the left.",
        "1. Check the cutter lever moves freely and springs back.\n"
        "2. Clear any filament or plastic jammed in the cutter.\n"
        + RESTART + "run cutter calibration.",
        {"axes": ["x"], "position": [-8, 200, 20], "direction": [-1, 0, 0],
         "zone": "cutter"},
    ),
    "fault-chute": (
        "Where: behind the bed, near the purge chute (about X133 Y355), "
        "moving toward the front left.",
        CHECK_PATH + RESTART + "stop; share klippy.log.",
        {"axes": ["y"], "position": [133, 355, 20], "direction": [-0.77, -0.64, 0],
         "zone": "chute"},
    ),
    "fault-homing": (
        "Where: while moving toward the front.",
        CHECK_PATH + RESTART + "stop; share klippy.log.",
        {"axes": ["y"], "position": [None] * 3, "direction": [0, -1, 0]},
    ),
    "fault-bed": (
        "Where: bed at about Z120, moving down.",
        "Keep hands clear: the bed may drop.\n"
        "1. Look under the bed for anything blocking it.\n"
        "2. Clear the bed, restart firmware, then home. If it returns, "
        "stop; share klippy.log.",
        {"axes": ["z"], "position": [100, 100, 120], "direction": [0, 0, 1]},
    ),
    "fault-unknown": (
        "Where: position not known.",
        CHECK_PATH + RESTART + "stop; share klippy.log.",
        {"axes": ["x"], "position": [None] * 3, "direction": None},
    ),
}


def add_parts(data, travel=352.5, stalled=()):
    """Every fan in the shipped profiles, with example speeds."""
    measured = {"tachometer_pin": "demo"}
    fans = {
        "fan": (0.5, 5200), "heater_fan heatbreak_fan": (1, 11800),
        "controller_fan extruder_motor_fan": (1, None),
        "fan_generic auxiliary_fan": (0.25, None),
        "temperature_fan chamber_exhaust_fans": (0, None),
        "heater_fan chamber_heater_fan": (0, 0),
        "controller_fan ssr_board_fan": (0.5, None),
    }
    for name, (speed, rpm) in fans.items():
        failed = name in stalled
        data["status"][name] = {"speed": 1 if failed else speed, "rpm": 0 if failed else rpm}
        section = name.replace("heater_fan chamber", "chamber_heater_circulation_fan chamber")
        data["settings"][section] = measured if rpm is not None else {}
    data["settings"]["stepper_x"] = {"position_min": -4, "position_max": travel}
    data["settings"]["fan_feedback"] = {
        "fan_objects": "heater_fan chamber_heater_fan, heater_fan heatbreak_fan, fan",
        "fan_names": "chamber heater fan, heatbreak fan, part cooling fan",
    }
    data["status"]["fan_feedback"] = {"stalled": list(stalled)}
    data["settings"]["filament_switch_sensor filament_sensor"] = {}
    data["status"]["filament_switch_sensor filament_sensor"] = {"filament_detected": True}
    data["status"]["heater_generic chamber_heater"] = {"temperature": 31}
    data["parts"] = parts.catalog(data["settings"])
    data["part_states"] = parts.states(data["settings"], data["status"], True)


def preview_scenario(name="idle", printing=False):
    data = snapshot(printing or name in ("printing", "heating", "mesh-printing", "mesh-empty-printing"))
    # Synthetic 9-by-9 surface: a small tilt, central rise and shallow valley.
    points = [
        [
            round(
                0.05 * x
                + 0.035 * y
                + 0.10 * math.sin(math.pi * x) * math.cos(math.pi * y / 2),
                3,
            )
            for x in (-1 + c / 4 for c in range(9))
        ]
        for y in (-1 + r / 4 for r in range(9))
    ]
    if name == "mesh-flat":
        points = [[0.025] * 9 for _ in range(9)]
    elif name == "mesh-bump":
        points[0][0] = 0.9
    data["status"]["bed_mesh"] = {
        "profile_name": "Demo bed",
        "mesh_min": [10, 10],
        "mesh_max": [290, 290],
        "probed_matrix": points,
        "mesh_matrix": points,
    }
    data["status"]["bed_mesh"]["profiles"] = {
        title: {
            "points": [
                [round(value + offset + (
                    0 if title == "Demo bed" else
                    .045 * ((c - 4) / 4) ** 2 - .03 * ((r - 4) / 4)
                    if title == "PLA 60C" else
                    .09 * math.cos(math.pi * (c - 4) / 4) * math.cos(math.pi * (r - 4) / 4)
                ), 3) for c, value in enumerate(row)]
                for r, row in enumerate(points)
            ],
            "mesh_params": {
                "min_x": 10,
                "max_x": 290,
                "min_y": 10,
                "max_y": 290,
                "x_count": 9,
                "y_count": 9,
            },
        }
        for title, offset in (("Demo bed", 0), ("PLA 60C", -0.02), ("PETG 80C", 0.035))
    }
    if name in ("mesh-empty", "mesh-unloaded", "mesh-empty-printing", "mesh-empty-busy"):
        data["status"]["bed_mesh"].update(
            profile_name="", probed_matrix=[], mesh_matrix=[]
        )
        if name.startswith("mesh-empty"):
            data["status"]["bed_mesh"]["profiles"] = {}
    if name == "moving":
        data["motion"] = {"current": [100, 150, 10], "target": [300, 250, 10], "moving": [True, True, False]}
    if name == "mesh-empty-busy":
        data["operations"] = [{"action": "calibrate", "kind": "z_tilt", "label": "Z tilt",
                               "resources": sorted(action_policy.describe({"action": "calibrate"}).resources)}]
    if name == "motors-off":
        data["status"]["stepper_enable"]["steppers"] = {
            "stepper_x": False,
            "stepper_y": False,
            "stepper_z": False,
        }
        data["status"]["toolhead"]["homed_axes"] = ""
    data["platform"].update(
        estimated_time=4500,
        printer_image=str(FIXTURES / "assets/demo-printer-combo.png"),
        printer_spools=True,
        thumbnail=str(ROOT / "developer-tools/fixtures/assets/demo-part.png"),
        file_thumbnail=str(ROOT / "developer-tools/fixtures/assets/demo-part.png"),
        recording_thumbnails={"Storage tray.mp4": str(FIXTURES / "assets/demo-part.png")},
        file_thumbnails={
            row["path"]: str(ROOT / "developer-tools/fixtures/assets/demo-part.png")
            for row in data["files"][:3]
        },
    )
    data["status"]["exclude_object"] = {
        "objects": [
            {
                "name": "Part_" + str(i + 1),
                "center": [x + 25, 150],
                "polygon": [[x, 75], [x + 50, 75], [x + 50, 225], [x, 225]],
            }
            for i, x in enumerate((40, 125, 210))
        ],
        "excluded_objects": [],
        "current_object": "Part_1",
    }
    if name in ("printing", "heating"):
        data["status"]["filament_switch_sensor filament_sensor"] = {
            "filament_detected": True
        }
        data["status"]["print_stats"]["info"] = {
            "current_layer": 100,
            "total_layer": 250,
        }
        data["print_stage"] = "Heating" if name == "heating" else "Printing"
        for heater, current in zip(data["heaters"], (180, 45, 35)):
            target = {"extruder": 210, "heater_bed": 60, "chamber": 55}[heater["key"]]
            current = current if name == "heating" else target
            heater.update(current=current, target=target)
            if heater["key"] != "chamber":
                data["status"][heater["key"]].update(temperature=current, target=target)
        data["status"]["hark_chamber"]["requested"] = 55
        data["status"]["extruder"]["can_extrude"] = True
        if name == "heating":
            data["status"]["print_stats"].update(
                print_duration=0, info={"current_layer": 0, "total_layer": 250}
            )
            data["status"]["virtual_sdcard"]["progress"] = 0
        data["availability"] = action_policy.availability(data["status"], True, [])
    operations = {
        "loading": ("file", "Reading the selected print file…"),
        "homing": ("home", "Homing X, Y and Z…"),
        "meshing": ("calibrate", "Measuring the bed mesh…"),
        "load": ("load", "Loading selected filament from CFS…"),
        "unload": ("unload", "Returning filament to CFS…"),
    }
    if name in ("multi-cfs-loading", "cfs-load-failed"):
        data = preview_scenario("multi-cfs" if name == "multi-cfs-loading" else "idle")
        target = "2B" if name == "multi-cfs-loading" else "B"
        if name == "multi-cfs-loading":
            data["operation"] = {
                "id": 1,
                "action": "load",
                "slot": target,
                "label": "Loading filament",
                "detail": "Loading selected filament from CFS…",
            }
        else:
            data["notices"] = [
                {
                    "id": 1,
                    "title": "Loading filament failed",
                    "detail": "Demo CFS load failed. Check the filament path and retry.",
                    "fault": True,
                }
            ]
    if name == "cfs-unload-failed":
        data = preview_scenario("idle")
        data["status"]["k2_cfs"]["release_supported"] = data["unload_failed"] = True
        data["notices"] = [
            {
                "id": 1,
                "title": "Unloading filament failed",
                "detail": "Demo CFS unload failed. The CFS couldn't pull the filament back.",
                "fault": True,
            }
        ]
    if name == "cfs-release-held":
        data = preview_scenario("cfs-unload-failed")
        data["notices"] = [
            {
                "id": 1,
                "title": "Pull the filament out",
                "detail": "The printhead sensor still sees filament.\n"
                "1. While it is hot, pull the filament out at the printhead.\n"
                "2. The CFS then pulls the rest back by itself. If not, tap Pull the rest.",
                "fault": False,
                "release_rest": True,
            }
        ]
    if name in ("cfs-print-loading", "cfs-print-unloading"):
        data = preview_scenario("printing")
        action = "load" if name == "cfs-print-loading" else "unload"
        data["status"]["k2_cfs"]["filament_activity"] = {
            "action": action,
            "slot": "B" if action == "load" else "A",
        }
        data["status"]["k2_cfs"]["active_slot"] = None if action == "load" else "A"
        data["status"]["filament_switch_sensor filament_sensor"] = {
            "filament_detected": action == "unload"
        }
        data["print_stage"] = "Changing filament"
    if name == "empty-extruder":
        data["status"]["k2_cfs"]["active_slot"] = None
        data["status"]["filament_switch_sensor filament_sensor"] = {
            "filament_detected": False
        }
        for record in data["slots"]:
            if record["slot"] == "E":
                record["loaded"] = False
        data["availability"] = action_policy.availability(data["status"], True, [])
    if name == "heated":
        for key, temperature in (
            ("extruder", 220),
            ("heater_bed", 60),
            ("chamber", 45),
        ):
            for heater in data["heaters"]:
                if heater["key"] == key:
                    heater.update(current=temperature, target=temperature)
            if key != "chamber":
                data["status"][key].update(temperature=temperature, target=temperature)
        data["status"]["extruder"]["can_extrude"] = True
        data["status"]["hark_chamber"]["requested"] = 45
    if name == "multi-cfs":
        data = preview_scenario("heated", printing)
        palette = (
            ("5035CE", "E34C55", "4F9F73", "EDCE52"),
            ("1E88E5", "F5F5F5", "F39C12", "222222"),
            ("D15AA5", "00A6A6", "8D6E63", "ABB2BC"),
            ("FF7043", "7E57C2", "66BB6A", "90CAF9"),
        )
        records = []
        for unit, (kind, temperature) in enumerate(
            (("PLA", 220), ("PETG", 250), ("ASA", 260), ("ABS", 260)), 1
        ):
            for letter, color in zip("ABCD", palette[unit - 1]):
                records.append(
                    {
                        "slot": str(unit) + letter,
                        "loaded": True,
                        "type": kind,
                        "name": "Demo " + kind,
                        "color": color,
                        "nozzle_temp": temperature,
                    }
                )
        data["slots"] = records
        data["cfs_units"] = 4
        data["status"]["k2_cfs"]["active_slot"] = "1B"
        data["status"]["filament_switch_sensor filament_sensor"] = {
            "filament_detected": True
        }
        data["status"]["hark_cfs_slots"].update(
            slots={
                r["slot"]: {k: v for k, v in r.items() if k != "slot"} for r in records
            },
            map_targets=[r["slot"] for r in records] + ["E"],
            map_tools=["T" + str(i) for i in range(16)],
        )
        data["materials"] = [
            {"name": "Demo " + kind, "type": kind, "nozzle_temp": temperature}
            for kind, temperature in (
                ("PLA", 220),
                ("PETG", 250),
                ("ASA", 260),
                ("ABS", 260),
            )
        ]
        data["metadata"]["filaments"] = [
            {"tool": i, "type": kind, "colour": palette[i][i]}
            for i, kind in enumerate(("PLA", "PETG", "ASA"))
        ]
        data["metadata"]["suggested_mapping"] = {"0": "1A", "1": "2B", "2": "3C"}
        data["availability"] = action_policy.availability(data["status"], True, [])
    if name in ("printing-long", "printing-extreme", "printing-status", "dark-preview"):
        data = preview_scenario("printing")
        elapsed = 35999940 if name == "printing-extreme" else 8100
        data["status"]["print_stats"]["print_duration"] = elapsed
        data["status"]["virtual_sdcard"]["progress"] = 0.5
        data["platform"]["estimated_time"] = 2 * elapsed
        if name == "dark-preview":
            image = str(ROOT / "developer-tools/fixtures/assets/demo-part-dark.png")
            data["platform"].update(thumbnail=image, file_thumbnail=image)
    if name == "printing-extreme":
        data["status"]["print_stats"]["info"] = {
            "current_layer": 999999,
            "total_layer": 999999,
        }
    if name == "printing-status":
        data["print_stage"] = (
            "Preparing the printer: waiting for the bed temperature to stabilize before the next operation begins"
        )
    if name in ("spool-inserted", "spool-removed"):
        inserted = name == "spool-inserted"
        data["status"]["hark_cfs_slots"]["slots"]["D"] = {"loaded": inserted}
        for record in data["slots"]:
            if record["slot"] == "D":
                record.clear()
                record.update(slot="D", loaded=inserted)
        if inserted:
            data["notices"] = [
                {
                    "id": 1,
                    "title": "New filament in slot 1D",
                    "detail": "Choose the material and colour.",
                    "fault": False,
                    "filament_slot": "D",
                }
            ]
    if name == "idle-lit":
        data["status"]["output_pin chamber_led"] = {"value": 1}
    if name in ("file-reading", "file-no-preview"):
        data["platform"].pop("file_thumbnail", None)
        data["file_read"] = {"busy": name == "file-reading", "path": data["file"]}
        if name == "file-reading":
            data["metadata"] = {}
    if name == "printing-no-preview":
        data = preview_scenario("printing")
        data["platform"].pop("thumbnail", None)
    if name.startswith("brush-"):
        step = name.removeprefix("brush-")
        temperature, remaining, message = {
            "heating": (123, 160, ""),
            "brushing": (205, 272, ""),
            "hands_clear": (148, 45, "Brushing done."),
            "done": (110, None, "Nozzle cleaned and parked."),
            "cancelled": (190, None, "Nozzle brushing cancelled."),
            "failed": (80, None, "The nozzle didn't heat up in time."),
        }.get(step, (30, None, ""))
        ended = step in ("done", "cancelled", "failed")
        data["status"]["nozzle_brush"] = {
            "stage": "idle" if ended else step, "target": 220, "remaining": remaining,
            "result": step if ended else "", "message": message,
        }
        data["status"]["extruder"].update(
            temperature=temperature, target=220 if step == "heating" else 0)
        data["availability"] = action_policy.availability(data["status"], True, [])
    if name == "log-export":
        data["operations"] = [{"id": 1, "action": "export", "label": "Saving logs", "resources": ["storage"]}]
    if name == "refreshing-files":
        data["files_refresh"] = {"busy": True, "error": ""}
    if name == "calibrating":
        data["operation"] = {
            "id": 1,
            "action": "calibrate",
            "kind": "tilt",
            "label": "Calibrating",
            "detail": "Adjusting bed tilt…",
        }
    if name in ("wifi-scanning", "wifi-connecting"):
        data["platform"]["wifi"].update(
            busy=True,
            message="Scanning"
            if name == "wifi-scanning"
            else "Connecting to Demo network",
        )
        if name == "wifi-connecting":
            data["operation"] = {
                "id": 1,
                "action": "wifi_join",
                "ssid": "Demo network",
                "label": "Connecting Wi-Fi",
                "detail": "Connecting to Demo network",
            }
    if name == "usb-ejected":
        data["platform"]["usb"].update(mounted=False, ejected=True)
    if name in operations:
        action, detail = operations[name]
        data["operation"] = {
            "id": 1,
            "action": action,
            "label": action_policy.describe({"action": action}).label,
            "detail": detail,
        }
    elif name == "error":
        data["error"] = (
            "No trigger on probe after full movement. Check the nozzle and bed before retrying"
        )
        data["status"]["webhooks"]["state"] = "ready"
    elif name in MOTOR_FAULTS:
        where, steps, place = MOTOR_FAULTS[name]
        message = "Stopped: the %s motor could not keep up.\n%s\n%s" % (
            place["axes"][0].upper(), where, steps)
        data["status"]["webhooks"].update(state="shutdown", state_message=message)
        data["status"]["motor_control"]["last_fault"] = dict(place, where=where)
        data["settings"].update({
            "stepper_x": {"position_min": -4, "position_max": 352.5},
            "stepper_y": {"position_min": -6.2, "position_max": 352},
            "extended_zone_transform": {"standard_y_max": 352},
            "box": {"cut_pos_y": 200, "wastebin_pos_x": 133},
        })
    elif name.startswith(("parts-fans", "parts-sensors")):
        add_parts(data, 302 if name.endswith("-pro") else 352.5)
    elif name == "parts-fan-failed":
        add_parts(data, stalled=("heater_fan heatbreak_fan",))
    elif name == "fan-fault":
        add_parts(data, stalled=("heater_fan chamber_heater_fan",))
        data["status"]["webhooks"].update(state="shutdown", state_message=(
            "fan_feedback: chamber heater fan stalled \u2014 chamber heater emergency stop"))
    elif name == "shutdown":
        data["status"]["webhooks"].update(
            state="shutdown", state_message="Lost communication with the toolhead MCU"
        )
        data["error"] = "Lost communication with the toolhead MCU"
    elif name == "notice":
        data["notices"] = [
            {
                "id": 1,
                "title": "USB drive ejected",
                "detail": "You can remove the USB drive.",
                "fault": False,
            }
        ]
    elif name in ("wifi-connected", "wifi-failed"):
        data["notices"] = [
            {
                "id": 1,
                "title": "Wi-Fi connected"
                if name == "wifi-connected"
                else "Wi-Fi connection failed",
                "detail": "Connected to Demo network (192.0.2.21)"
                if name == "wifi-connected"
                else "Could not join the network. Check the password and try again.",
                "fault": name == "wifi-failed",
                "timed": name == "wifi-connected",
            }
        ]
    elif name == "disconnected":
        data["connected"] = False
    data["wifi"].update(data["platform"]["wifi"])
    if name in ("load", "unload"):
        data["operation"]["slot"] = (
            "B" if name == "load" else data["status"]["k2_cfs"].get("active_slot", "A")
        )
    if name == "meshing":
        data["operation"]["kind"] = "mesh"
    if data.get("operation"):
        operation = data["operation"]
        operation["resources"] = sorted(
            action_policy.describe({"action": operation["action"]}).resources
        )
        operation["interrupt"] = False
        data["operations"] = [operation]
        data["availability"] = action_policy.availability(
            data["status"], data["connected"], data["operations"]
        )
    data["availability"] = action_policy.availability(
        data["status"], data["connected"], data.get("operations", [])
    )
    if name == "similar-spools":
        for slot, colour in zip("ABCD", ("9A3324", "5C5A1E", "7A4B1E", "4B6120")):
            data["status"]["hark_cfs_slots"]["slots"][slot]["color"] = colour
            next(record for record in data["slots"] if record["slot"] == slot)["color"] = colour
        data["status"]["filament_switch_sensor filament_sensor"] = {"filament_detected": True}
        data["metadata"]["filaments"] = [
            {"tool": tool, "type": "PLA", "colour": colour}
            for tool, colour in enumerate(("9A3324", "4B6120", "FF8000"))
        ]
        data["metadata"]["suggested_mapping"] = model.suggest_mapping(
            data["metadata"]["filaments"], data["status"]
        )
    if name in ("cfs-colours", "cfs-empty"):
        for slot, colour in zip(data["slots"], ("00FFFF", "000000", "FFFFFF", "FF6A00")):
            slot["color"] = colour
            if name == "cfs-empty":
                slot["loaded"] = False
        if name == "cfs-empty":
            data["status"]["k2_cfs"]["active_slot"] = None
            data["status"]["filament_switch_sensor filament_sensor"] = {"filament_detected": False}
    data["filament_activity"] = model.filament_activity(
        data["status"], data.get("operations", [])
    )
    return data


def available_cases():
    return sorted(path.stem for path in CASES.glob("*.json"))


def preview_case(name):
    """Materialize a portable UI case using the current snapshot schema."""
    if name not in available_cases():
        raise ValueError("Unknown preview case: " + name)
    recipe = json.loads((CASES / (name + ".json")).read_text())
    if recipe["scenario"] not in SCENARIOS:
        raise ValueError("Unknown scenario in case " + name)
    data = preview_scenario(recipe["scenario"])
    image = (FIXTURES / recipe["printer_image"]).resolve()
    if not image.is_relative_to(FIXTURES.resolve()) or not image.is_file():
        raise ValueError("Case artwork must be a bundled fixture asset")
    data["platform"]["printer_image"] = str(image)
    if recipe.get("model"):
        data["model"] = recipe["model"]
    if recipe.get("cfs") is False:
        data["status"]["k2_cfs"].update(fitted=False, active_slot=None)
        data["status"]["filament_switch_sensor filament_sensor"] = {
            "filament_detected": False
        }
        data["status"]["hark_cfs_slots"].update(
            slots={}, map_targets=["E"], map_tools=["T0"]
        )
        data["slots"] = []
        data["platform"]["printer_spools"] = False
        data["cfs_units"] = 0
        data["metadata"]["suggested_mapping"] = {}
        data["availability"] = action_policy.availability(
            data["status"], data["connected"], []
        )
    if "software" in recipe:
        data["software"] = recipe["software"]
        data["software"].update(firmware_updates.release_notes(
            data["software"].get("fixture_notes", "")))
        data["first_run"]["required"] = False
    if "software_controls" in recipe:
        data["software_controls"] = recipe["software_controls"]
    if "cartographer" in recipe:
        data["cartographer"] = recipe["cartographer"]
    for option in ("dxc2", "micro_swiss"):
        if option in recipe:
            data[option] = recipe[option]
    if "hardware_draft" in recipe:
        data["hardware_draft"] = recipe["hardware_draft"]
        data["hardware_preview"] = True
    if recipe.get("hardware_progress"):
        data["hardware_preview"] = True
        data["hardware_progress"] = True
    data["preview"] = {
        "case": name,
        "description": recipe["description"],
        "page": recipe.get("page", "home"),
        "actions": recipe.get("actions", []),
    }
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, nargs="?")
    choice = parser.add_mutually_exclusive_group()
    choice.add_argument("--scenario", choices=SCENARIOS)
    choice.add_argument("--case", choices=available_cases())
    parser.add_argument(
        "--printing", action="store_true", help="Mark a raw scenario as printing"
    )
    parser.add_argument(
        "--list", action="store_true", help="List bundled preview cases"
    )
    args = parser.parse_args()
    if args.list:
        for name in available_cases():
            recipe = json.loads((CASES / (name + ".json")).read_text())
            print(name + " — " + recipe["description"])
        return
    if args.output is None:
        parser.error("an output path is required unless --list is used")
    if args.case and args.printing:
        parser.error("--printing applies to --scenario, not --case")
    data = (
        preview_case(args.case)
        if args.case
        else preview_scenario(args.scenario or "idle", args.printing)
    )
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(data, indent=2) + "\n")
    print(args.output.resolve())


if __name__ == "__main__":
    main()
