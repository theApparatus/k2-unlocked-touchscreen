"""Shift on the keyboard: off, the next letter only, and locked."""
import copy
import json
import os
import socket
import struct
import subprocess
import time
import unittest
from pathlib import Path

from PIL import Image

import test_native_ui
from screen_look import NEW_LOOK, at
from test_mesh_bump_labels import preview_case

WIFI = 'wifi_select:{"ssid":"Demo network","secured":true}'
SHIFT = {"tap": at([192, 372], [66, 327])}


def finger(*letters):
    """Taps on the letter keys, at the middle of each key."""
    rows = ("qwertyuiop", "asdfghjkl", "zxcvbnm")
    taps = []
    for letter in letters:
        row = next(i for i, keys in enumerate(rows) if letter in keys)
        left = (800 - len(rows[row]) * 78 + 6) // 2
        taps.append({"tap": [left + rows[row].index(letter) * 78 + 36, 143 + row * 92]})
    return taps


@unittest.skipUnless(test_native_ui.BINARY.exists(), "Build the native application before UI tests")
class KeyboardShift(unittest.TestCase):
    setUp = test_native_ui.NativeUI.setUp
    render = test_native_ui.NativeUI.render

    def keyboard(self, *steps, page="networks", first=WIFI, data=None):
        items, self.commands = self.render(page, [first, *steps], data)
        self.keys = {item["action"]: item for item in items if item["action"].startswith("key")}
        return "key:Q" in self.keys

    def shift_key(self, *steps):
        self.keyboard(*steps)
        x, y, width, height = self.keys["key_shift"]["rect"]
        with Image.open(self.path / "screen.ppm") as image:
            return image.convert("L").crop((x, y, x + width, y + height))

    def password(self, *steps):
        self.keyboard(*steps, "key_done")
        return next(c["password"] for c in self.commands if c["action"] == "wifi_join")

    def test_one_tap_is_for_the_next_letter_only(self):
        self.assertFalse(self.keyboard())
        self.assertTrue(self.keyboard(SHIFT))
        self.assertFalse(self.keyboard(SHIFT, "key:A"))

    def test_a_double_tap_locks_until_the_next_tap(self):
        self.assertTrue(self.keyboard(SHIFT, SHIFT))
        self.assertTrue(self.keyboard(SHIFT, SHIFT, "key:A", "key:B", "key:C"))
        self.assertFalse(self.keyboard(SHIFT, SHIFT, SHIFT))
        self.assertFalse(self.keyboard(SHIFT, SHIFT, "key:A", SHIFT))

    def typed(self, *steps):
        """The password after real touches, with pauses in seconds, in a running screen."""
        name, touch = str(self.path / "screen.sock"), self.path / "touch.fifo"
        for old in (Path(name), touch):
            old.unlink(missing_ok=True)
        os.mkfifo(touch)
        fd = os.open(touch, os.O_RDWR | os.O_NONBLOCK)
        self.addCleanup(os.close, fd)
        server = socket.socket(socket.AF_UNIX)
        self.addCleanup(server.close)
        server.bind(name)
        server.listen(1)
        server.settimeout(5)
        process = subprocess.Popen(
            [str(test_native_ui.BINARY), "--headless", "--socket", name, "--page", "networks",
             "--assets", str(test_native_ui.ASSETS), "--input", str(touch), "--rotate", "0",
             "--touch-max-x", "800", "--touch-max-y", "480"],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.addCleanup(process.wait)
        self.addCleanup(process.terminate)
        connection, _ = server.accept()
        self.addCleanup(connection.close)
        connection.settimeout(5)
        reader = connection.makefile("rb")
        self.addCleanup(reader.close)
        data = copy.deepcopy(self.data)
        data["wifi"].update(networks=[["Demo network", -45, True]], busy=False)
        connection.sendall(json.dumps(data).encode() + b"\n")
        time.sleep(0.5)

        def send(*events):
            os.write(fd, b"".join(struct.pack("@llHHi", 0, 0, *event) for event in events))

        for step in steps:
            if isinstance(step, float):
                time.sleep(step)
                continue
            x, y = step["tap"]
            send((3, 0, x), (3, 1, y), (1, 330, 1), (0, 0, 0))
            time.sleep(0.05)
            send((1, 330, 0), (0, 0, 0))
            time.sleep(0.05)
        while True:
            request = json.loads(reader.readline())
            if request.get("action") == "wifi_join":
                return request["password"]

    @unittest.skipUnless(NEW_LOOK, "The keys are elsewhere in the original look")
    def test_only_a_fast_second_tap_locks(self):
        network, done = {"tap": [300, 130]}, {"tap": [700, 419]}
        word = finger(*"password")
        for steps, password in (
                ((SHIFT, SHIFT), "PASSWORD"), ((SHIFT, 0.15, SHIFT), "PASSWORD"),
                ((SHIFT, 0.5, SHIFT), "password"), ((SHIFT, 1.0, SHIFT), "password"),
                ((SHIFT, 0.5, SHIFT, 0.5, SHIFT), "Password")):
            with self.subTest(steps=steps):
                self.assertEqual(self.typed(network, 0.3, *steps, *word, 0.1, done), password)

    def test_the_lock_stays_through_numbers_and_symbols(self):
        more = at([], ["key_more", "key_more"])
        self.assertTrue(self.keyboard(SHIFT, SHIFT, "key_symbols", "key:1", *more, "key_symbols"))
        self.assertTrue(self.keyboard(SHIFT, SHIFT, "key_symbols", "key_symbols", "key:A", "key:B"))

    def test_closing_the_keyboard_resets_it(self):
        self.assertFalse(self.keyboard(SHIFT, SHIFT, "close", WIFI))
        self.assertFalse(self.keyboard(SHIFT, "close", WIFI))

    def test_the_states_differ_in_shape_and_brightness(self):
        off, once, locked = (self.shift_key(*steps) for steps in ([], [SHIFT], [SHIFT, SHIFT]))
        self.assertEqual(len({off.tobytes(), once.tobytes(), locked.tobytes()}), 3)
        if NEW_LOOK:
            middle = lambda key: key.getpixel((12, 43))
            self.assertGreater(middle(locked) - middle(once), 120)  # A bright key.
            frame = lambda key: key.getpixel((1, 43))
            self.assertGreater(frame(once) - frame(off), 120)  # A bright outline.
            # Below the arrow, only the lock has a bar.
            bar = lambda key: key.crop((44, 40, 64, 62)).point(lambda v: 255 * (abs(v - middle(key)) > 90))
            shapes = [bar(key).tobytes() for key in (off, once, locked)]
            self.assertEqual(len(set(shapes)), 3)

    def test_every_keyboard_has_it(self):
        mesh = preview_case("mesh")
        self.assertTrue(self.keyboard(SHIFT, SHIFT, page="mesh", first="mesh:rename:Demo bed", data=mesh))
        setup = copy.deepcopy(self.data)
        setup["first_run"].update(required=True, live_fixture=True)
        self.assertTrue(self.keyboard(WIFI, SHIFT, SHIFT, page="first_run", first="first_run:start",
                                      data=setup))

    @unittest.skipUnless(NEW_LOOK, "The keys are elsewhere in the original look")
    def test_mixed_case_passwords_by_touch(self):
        self.assertEqual(self.password(SHIFT, *finger(*"demopass")), "Demopass")
        self.assertEqual(self.password(SHIFT, SHIFT, *finger(*"demo"), SHIFT, *finger(*"pass")),
                         "DEMOpass")
        symbols = {"tap": [87, 419]}
        self.assertEqual(self.password(*finger(*"ab"), SHIFT, SHIFT, *finger(*"cd"), symbols,
                                       {"tap": [49, 143]}, {"tap": [127, 235]}, symbols,
                                       *finger(*"ef"), SHIFT, *finger("g"), SHIFT, *finger(*"hi")),
                         "abCD1#EFgHi")

    def test_mixed_case_password_by_action(self):
        self.assertEqual(self.password("key_shift", "key:D", "key:e", "key_shift", "key_shift", "key:M",
                                       "key:O", "key_shift", "key:x", "key_symbols", "key:7", "key:!",
                                       "key_symbols", "key:y"), "DeMOx7!y")


if __name__ == "__main__":
    unittest.main()
