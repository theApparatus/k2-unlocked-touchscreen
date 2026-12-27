"""Which look the program under test has.

The original look (SCREEN_LOOK=OFF) must pass every test exactly as upstream
wrote it. The new look must pass the same tests; at() holds the few places and
colors that differ, next to the original ones, so that no check gets lost.
"""
import os
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BINARY = Path(os.environ.get("SCREEN_BINARY", ROOT / "out/host/k2-unlocked-screen"))
CACHE = BINARY.parent / "CMakeCache.txt"
NEW_LOOK = not (CACHE.exists() and "SCREEN_LOOK:BOOL=OFF" in CACHE.read_text())


def at(original, new):
    """The original value, or the one for the new look."""
    return new if NEW_LOOK else original


def original_look(reason):
    """For checks of details that the new look does not have."""
    return unittest.skipIf(NEW_LOOK, "Original look only: " + reason)
