"""Named printer parts for the "Show me where" pictures.

Adding a part means adding one entry to PARTS. Give it spots only where its place
is documented: a part without spots is listed, but never marked in the picture.

A spot is a surface with a position on it from 0 to 1, as seen from the front:
  back         across from the left, down from the top
  left, right  towards the back, down from the top
  bed          in the bed, without a finer position
  head         a side of the print head ("left", "right", "back" or "front", as seen
               standing at the front of the printer), then a position on the drawing
               of that side in src/print_head.c

Sources for the spots are Creality's own pages:
  Plus  https://wiki.creality.com/en/k2-flagship-series/k2-plus/user-manual (1.2)
  Pro   https://wiki.creality.com/en/k2-flagship-series/k2-pro/user-manual (1.2)
        https://wiki.creality.com/en/k2-flagship-series/k2-pro/fan-inspection
  Head  Both manuals draw the same head. The side of each part also shows in photos:
        .../k2-plus/abnormal-sound-of-extruder-cooling-fan (motor fan, right side)
        .../k2-plus/replace-hotend-circuit-board (part cooling fan, back)
        .../k2-plus/replace-filament-break-detection (filament sensor)
Anything else says where it comes from beside its entry.
"""

# X travel identifies the model, because the names in use vary.
MODELS = {"plus": 352.5, "pro": 302.0}
# Drawn as a landmark on the back wall: its top left and bottom right corners.
CHUTE = {"plus": [["back", .316, .336], ["back", .425, .482]],
         "pro": [["back", .395, .275], ["back", .546, .443]]}


def head(side, across, down):
    """The K2 Plus and K2 Pro have the same print head."""
    return {model: [["head", side, across, down]] for model in MODELS}


# kind says how to read the status object: a fan, a temperature, or a filament switch.
PARTS = (
    {
        "id": "part_fan", "group": "fans", "object": "fan",
        "name": "Part cooling", "does": "Cools the plastic as it is printed.",
        "where": "On the back of the print head, low down, behind the beam.",
        "spots": head("back", .5, .71),
    },
    {
        "id": "heatbreak_fan", "group": "fans", "object": "heater_fan heatbreak_fan",
        "name": "Hotend fan", "does": "Keeps filament from softening above the nozzle.",
        "where": "On the left side of the print head, in the round opening of the cover.",
        "spots": head("left", .73, .62),
    },
    {
        "id": "extruder_fan", "group": "fans", "object": "controller_fan extruder_motor_fan",
        "name": "Extruder motor fan", "does": "Cools the motor that pushes the filament.",
        "where": "On the right side of the print head, near the top. The cover doesn't hide it.",
        "spots": head("right", .69, .29),
    },
    {
        "id": "side_fan", "group": "fans", "object": "fan_generic auxiliary_fan",
        "name": "Side fan", "does": "Blows extra cooling air across the print.",
        "where": {"plus": "Two fans, one on each side wall.", "pro": "On the left side wall."},
        "spots": {"plus": [["left", .4, .6], ["right", .4, .6]], "pro": [["left", .4, .6]]},
    },
    {
        "id": "exhaust_fan", "group": "fans", "object": "temperature_fan chamber_exhaust_fans",
        "name": "Chamber exhaust", "does": "Moves warm air out of the printer.",
        "where": {"plus": "Two fans in the back wall, either side of the chamber heater fan.",
                  "pro": "Two fans in the back wall: top middle, and at the left behind the filter."},
        "spots": {"plus": [["back", .21, .62], ["back", .71, .62]],
                  "pro": [["back", .52, .1], ["back", .23, .43]]},
    },
    {
        "id": "chamber_heater_fan", "group": "fans", "object": "heater_fan chamber_heater_fan",
        "section": "chamber_heater_circulation_fan chamber_heater_fan",
        "name": "Chamber heater fan", "does": "Blows warm air from the chamber heater.",
        "where": {"plus": "In the back wall, between the two exhaust fans.",
                  "pro": "Low in the back wall, at the right."},
        "spots": {"plus": [["back", .46, .62]], "pro": [["back", .79, .77]]},
    },
    {
        "id": "electronics_fan", "group": "fans", "object": "controller_fan ssr_board_fan",
        "name": "Electronics fan", "does": "Cools the electronics that power the heaters.",
        "where": "", "spots": {},
    },
    {
        "id": "nozzle_sensor", "group": "sensors", "kind": "temperature", "object": "extruder",
        "name": "Nozzle", "does": "Measures how hot the nozzle is.",
        "where": "At the bottom of the print head, just above the nozzle tip.",
        "spots": head("front", .52, .83),
    },
    {
        "id": "bed_sensor", "group": "sensors", "kind": "temperature", "object": "heater_bed",
        "name": "Bed", "does": "Measures how hot the bed is.",
        "where": "Inside the heated bed.", "spots": {"plus": [["bed"]], "pro": [["bed"]]},
    },
    {
        "id": "chamber_sensor", "group": "sensors", "kind": "temperature",
        "object": "heater_generic chamber_heater",
        "name": "Chamber air", "does": "Measures the air inside the printer.",
        # Plus: confirmed by one owner on their printer, about 32 mm right of the purge
        # chute and 25 mm below the nozzle tip. The manual draws a part there but does
        # not name it. The back wall in the drawing is about 423 mm wide.
        "where": {"plus": "On the back wall, just right of the purge chute.",
                  "pro": "On the back wall, to the right of the waste chute."},
        "spots": {"plus": [["back", .5, .418]], "pro": [["back", .61, .35]]},
    },
    {
        "id": "filament_sensor", "group": "sensors", "kind": "filament",
        "object": "filament_switch_sensor filament_sensor",
        "name": "Filament sensor", "does": "Notices when filament reaches the print head or runs out.",
        "where": "Near the top of the print head, inside the extruder, behind the cover.",
        "spots": head("front", .56, .2),
    },
)
FIELDS = {"fan": ["speed", "rpm"], "temperature": ["temperature"], "filament": ["filament_detected"]}
FEEDBACK = "fan_feedback"


def _model(settings):
    travel = (settings.get("stepper_x") or {}).get("position_max")
    return next((name for name, width in MODELS.items()
                 if isinstance(travel, (int, float)) and abs(travel - width) < 5), "")


def _for_model(value, model):
    return value.get(model) if isinstance(value, dict) else value


def _list(value):
    items = value.split(",") if isinstance(value, str) else value or ()
    return [str(item).strip() for item in items]


def sections(settings):
    """The settings that catalog() depends on."""
    names = [part.get("section", part["object"]) for part in PARTS]
    return [settings.get(name) for name in (*names, FEEDBACK, "stepper_x")]


def catalog(settings):
    """The parts this printer has, for the renderer. Changes only with the settings."""
    model = _model(settings)
    feedback = settings.get(FEEDBACK) or {}
    names = dict(zip(_list(feedback.get("fan_objects")), _list(feedback.get("fan_names"))))
    result = []
    for part in PARTS:
        section = settings.get(part.get("section", part["object"]))
        if section is None:
            continue
        name = names.get(part["object"])
        spots = _for_model(part["spots"], model) or []
        result.append({
            "id": part["id"], "group": part["group"], "kind": part.get("kind", "fan"),
            "name": part["name"],
            "does": part["does"], "spots": spots,
            "where": _for_model(part["where"], model) if spots else "",
            "measured": bool(section.get("tachometer_pin")),
            # What fan_feedback says once it has confirmed that this fan stalled.
            "alerts": [f"fan_feedback: STALL on {name} for ", f"fan_feedback: {name} stalled"]
            if name else [],
        })
    if result and model in CHUTE:
        result.append({"id": "chute", "group": "", "kind": "landmark", "name": "Chute",
                       "spots": CHUTE[model]})
    return result


def subscription():
    """Status fields read only while the parts page is open."""
    return {**{part["object"]: FIELDS[part.get("kind", "fan")] for part in PARTS},
            FEEDBACK: ["stalled"]}


def _number(value):
    return value if isinstance(value, (int, float)) and not isinstance(value, bool) else None


def _reading(part, values):
    """A sensor's reading in words, or None. A sensor cannot report its own failure."""
    if part["kind"] == "temperature":
        value = _number(values.get("temperature"))
        return None if value is None else f"{value:.0f} °C"
    present = values.get("filament_detected")
    return {True: "Detected", False: "Not detected"}.get(present) if type(present) is bool else None


def states(settings, status, connected):
    """Say only what is known. Failure is the driver's verdict, never a guess here."""
    ready = connected and (status.get("webhooks") or {}).get("state") == "ready"
    stalled = (status.get(FEEDBACK) or {}).get("stalled") or ()
    result = {}
    for part in PARTS:
        section = settings.get(part.get("section", part["object"]))
        if section is None:
            continue
        values = status.get(part["object"]) or {}
        if part.get("kind", "fan") != "fan":
            words = _reading(part, values) if ready else None
            result[part["id"]] = {"state": "reading", "words": words} if words else {
                "state": "unknown"}
            continue
        speed, rpm = _number(values.get("speed")), _number(values.get("rpm"))
        item = {"state": "unknown"}
        if connected and part["object"] in stalled:
            item = {"state": "failed"}
        elif ready and speed is not None:
            item = {"state": "on" if speed > 0 else "off", "percent": round(speed * 100)}
            if speed > 0 and section.get("tachometer_pin"):
                # Not a failure yet: the fan may be spinning up, and the hotend fan's
                # reading drops out below full power.
                item["turning"] = bool(rpm)
        result[part["id"]] = item
    return result
