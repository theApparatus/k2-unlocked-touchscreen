#!/usr/bin/env python3
"""Fonts and icons of the new look, next to the ones build_assets.py makes.

Icons are looked up as look-NAME-SIZE.png. Every icon build_assets.py lists gets
one: from icons/ here, or else a copy of the original, so an icon that is new
upstream never goes missing. icons/ holds finished drawings, already centered
and scaled so that all of them look equally big.
"""
import shutil
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
# Sizes only the new pages use.
EXTRA = {
    "house": (30,), "lock": (22,), "brush": (32,), "warning": (34, 38, 40), "printer-unavailable": (38,),
    "move": (34,), "thermometer": (34,), "fan": (32, 34), "cfs": (28, 34), "disc-3": (34,), "gauge": (34,),
    "activity": (34,), "monitor": (34,), "wifi": (34,), "hard-drive": (34,), "puzzle": (34,), "nozzle": (18, 22, 26, 34, 36),
    "settings": (34,), "history": (34, 38), "folder-open": (34, 38), "video": (34,), "model": (34, 96),
    "nozzle-heat": (32, 38), "bed": (32, 38), "chamber": (32, 38), "layers": (24, 28), "check": (30, 38, 46),
    "play": (38,), "pause": (38,), "square": (38,), "skip-object": (38,), "lightbulb": (38,),
    "lightbulb-off": (38,), "load": (36, 38), "unload": (36, 38), "pencil": (38,), "sliders-horizontal": (38,),
    "trash-2": (38,), "back": (34, 38), "close": (30, 38), "restart": (38,), "flame": (30, 38), "cool": (36, 38),
    "droplets": (32,), "bed-mesh": (36, 38), "motor-off": (38,), "motor-on": (38,), "arrow-right": (16, 28, 30), "arrow-up": (30,),
    "arrow-down": (30,), "arrow-left": (30,), "pending": (28, 40), "chevron-down": (28,), "information": (38,),
}
# In front of a setting, and large on a page that has only a message.
ROW = """monitor pending video network wifi ip tune hard-drive usb space web eye console bridge cloud printer-3d
bed-check print-check feed-check cfs radar nozzle nozzle-heat axis-x axis-y package chip information globe log restart
warning history language serial power auto bed refresh-cw circle-arrow-up house tilt wave belt cut setup save brush
screwdriver palette gauge droplets offset rfid order question close thermometer fan disc-3 brightness sleep
mesh-center trash-2 pencil wifi-signal-0 wifi-signal-1 wifi-signal-2 wifi-signal-3 wifi-signal-4 bed-mesh lock
unlink settings lightbulb puzzle check activity model move""".split()
MESSAGE = """gauge move cfs activity hard-drive usb information warning history order bed-mesh wifi network model video
globe power unlink thermometer package settings brush disc-3 fan check""".split()
TILE = """bed-mesh wifi refresh-cw close check palette eject usb save delete back package restart history lock fan
order warning information activity eye mesh-center zoom-in setup folder-open chevron-right screwdriver""".split()
for names, size in ((ROW, 34), (MESSAGE, 72), (TILE, 38)):
    for name in names:
        EXTRA[name] = (*EXTRA.get(name, ()), size)
EXTRA["eject"], EXTRA["question"] = (38,), (28, 34)
EXTRA["shift-next"] = EXTRA["caps-lock"] = EXTRA["arrow-big-up"] = (34,)
EXTRA["book-open"], EXTRA["arrow-left-right"] = (24,), (28,)
EXTRA["pencil"] = (*EXTRA["pencil"], 28)
EXTRA["mesh-center"] = (*EXTRA["mesh-center"], 28)
for name in ("eye", "eye-off", "delete", "zoom-in", "chevron-right"):
    EXTRA[name] = (*EXTRA.get(name, ()), 30, 34)
for name in ("trash-2", "square", "motor-off", "restart", "power", "circle-arrow-up", "nozzle-heat", "bed", "chamber", "fan"):
    EXTRA[name] = (*EXTRA.get(name, ()), 28)
NAV = {"house": "house", "printer-3d": "printer-3d", "folder-open": "folder-open", "settings": "settings"}
SIZES = (12, 13, 14, 15, 16, 17, 18, 20, 22, 24, 25, 28, 30, 36)
TEXT = "0x20-0x17F,0x400-0x4FF"
SYMBOLS = "°±−←→↑↓✓⌫•…×–·—›▾"
DIGITS = "0123456789°%—:. "


def font(tool, face, size, name, out, *glyphs):
    subprocess.run(["node", str(tool), "--size", str(size), "--bpp", "4", "--format", "lvgl", "--no-compress",
                    "--font", str(HERE / f"InterTight-{face}.ttf"), *glyphs, "--lv-font-name", name,
                    "-o", str(out / f"{name}.c")], check=True)


WINDOW = (48, 38, 200, 92)


def printer(out):
    """The drawing of the printer, with and without a CFS, and one mask for each spool. The masks are cut
    to the window of the CFS, because empty pixels cost drawing time too. page_code.h knows where it is."""
    from PIL import Image

    for drawing in sorted((HERE / "printer").glob("*.svg")):
        subprocess.run(["rsvg-convert", "-w", "267", "-h", "400", str(drawing),
                        "-o", str(out / f"{drawing.stem}.png")], check=True)
        if "spool" in drawing.stem:
            path = out / f"{drawing.stem}.png"
            with Image.open(path) as image:
                mask = image.convert("RGBA")
            left, top, right, bottom = mask.getchannel("A").getbbox()
            if left < WINDOW[0] or top < WINDOW[1] or right > WINDOW[2] or bottom > WINDOW[3]:
                raise SystemExit(f"{path.name} reaches out of the window of the CFS")
            mask.crop(WINDOW).save(path)


def gray_pictures(out):
    """Drawings of the printer without their blue and orange. What was a bright warning color
    becomes white, so that it still stands out."""
    from PIL import Image

    for source in sorted([*out.glob("status-*.png"), *out.glob("package-delivery-*.png")]):
        image = Image.open(source).convert("RGBA")
        pixels = []
        for red, green, blue, alpha in image.getdata():
            strong = max(red, green, blue) - min(red, green, blue) > 90 and max(red, green, blue) > 150
            level = (105 if "package" in source.name else 241) if strong else round(.299 * red + .587 * green + .114 * blue)
            pixels.append((level, min(255, level + 2), min(255, level + 4), alpha))
        image.putdata(pixels)
        image.save(out / f"look-{source.name}")


def reel_spokes(out, size):
    """Like the smaller ones build_assets.py draws."""
    import math
    from PIL import Image, ImageDraw

    scale, center, rim = 4, (size - 1) // 2 + 0.5, size // 2 - 1
    outer, inner = rim - 5, rim * 55 // 100 - 2
    spokes = Image.new("RGBA", (size * scale, size * scale))
    draw = ImageDraw.Draw(spokes)
    for angle in (30, 150, 270):
        corners = ((inner, -5), (outer, -6), (outer, 6), (inner, 5))
        draw.polygon([((center + radius * math.cos(math.radians(angle + turn))) * scale,
                       (center + radius * math.sin(math.radians(angle + turn))) * scale)
                      for radius, turn in corners], fill="#1d2023")
    spokes.resize((size, size), Image.Resampling.LANCZOS).save(out / f"reel-spokes-{size}.png")


def build(dependencies, inventory, out):
    """inventory is build_assets.py's own list of icons and sizes."""
    fonts = out / "look"
    shutil.rmtree(fonts, ignore_errors=True)
    fonts.mkdir()
    for old in out.glob("look-*.png"):
        old.unlink()
    tool = dependencies / "node_modules/lv_font_conv/lv_font_conv.js"
    for size in SIZES:
        font(tool, "Medium" if size < 17 else "SemiBold", size, f"font_ui_{size}", fonts, "--range", TEXT,
             "--symbols", SYMBOLS)
    font(tool, "SemiBold", 28, "font_heading_28", fonts, "--range", TEXT, "--symbols", SYMBOLS)
    font(tool, "SemiBold", 60, "font_look_60", fonts, "--range", "0x20-0x7E", "--symbols", "°—…")
    font(tool, "SemiBold", 84, "font_look_84", fonts, "--symbols", DIGITS)
    wanted = {name: set(sizes) for name, sizes in inventory.items()}
    for name, sizes in EXTRA.items():
        if sizes:
            wanted.setdefault(name, set()).update(sizes)
    for name, sizes in sorted(wanted.items()):
        drawing = HERE / "icons" / f"{name}.svg"
        for size in sorted(sizes):
            target = out / f"look-{name}-{size}.png"
            if drawing.exists():
                subprocess.run(["rsvg-convert", "-w", str(size), "-h", str(size), str(drawing), "-o", str(target)],
                               check=True)
            else:
                shutil.copy2(out / f"{name}-{size}.png", target)
    for name in NAV:
        subprocess.run(["rsvg-convert", "-w", "38", "-h", "38", str(HERE / "icons" / f"{name}.svg"),
                        "-o", str(out / f"look-nav-{name}-38.png")], check=True)
    printer(out)
    gray_pictures(out)
    reel_spokes(out, 92)
