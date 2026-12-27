"""The screen is a device, so it never talks like a person.

src/look/words.def changes upstream's wording as it is shown. These tests check
every text in the sources after that change, and that the table is up to date.
"""
import ast
import re
import unittest
from pathlib import Path

from screen_look import ROOT

WORDS = ROOT / "src/look/words.def"
LITERAL = r'"(?:[^"\\\n]|\\.)*"(?:\s*"(?:[^"\\\n]|\\.)*")*'
PERSONAL = re.compile(
    r"\b(i|i'm|i'll|me|my|mine|we|we're|we'll|us|our|let's|your(?! hands?\b| own\b)|please|sorry|welcome|hello|hi"
    r"|thanks|thank you|oh|oops|show me|tell me|want to|all set|come back|don't worry)\b", re.I)
# Not shown on the screen, or not words: G-code parameters, units, format codes.
NOT_WORDS = re.compile(r"%i\b|\bI/O\b|^[A-Z_]+ .*=|^Usage: ")


def joined(source):
    """One C literal or several next to each other, as the text they make."""
    text = "".join(part[1:-1] for part in re.findall(r'"(?:[^"\\\n]|\\.)*"', source))
    return text.replace("\\n", "\n").replace('\\"', '"').replace("\\\\", "\\")


def table():
    source = re.sub(r"/\*.*?\*/", "", WORDS.read_text(), flags=re.S)
    found = re.findall(rf"(SAY|SAY_PART)\(\s*({LITERAL})\s*,\s*({LITERAL})\s*\)", source)
    return [(kind == "SAY_PART", joined(old), joined(new)) for kind, old, new in found]


def c_texts():
    for folder in ("src", "features"):
        for path in sorted((ROOT / folder).rglob("*")):
            if path.suffix not in (".c", ".h", ".def") or path == WORDS or "tests" in path.parts:
                continue
            source = re.sub(r"/\*.*?\*/", "", path.read_text(), flags=re.S)
            source = re.sub(r"(?m)^\s*#.*$", "", source)
            for match in re.finditer(LITERAL, source):
                yield path.relative_to(ROOT), joined(match.group())


def python_texts():
    for folder in ("backend", "features"):
        for path in sorted((ROOT / folder).rglob("*.py")):
            if "tests" in path.parts:
                continue
            tree = ast.parse(path.read_text())
            notes = {id(node.value) for node in ast.walk(tree)
                     if isinstance(node, ast.Expr) and isinstance(node.value, ast.Constant)}
            for node in ast.walk(tree):
                if (isinstance(node, ast.Constant) and isinstance(node.value, str)
                        and id(node) not in notes):
                    yield path.relative_to(ROOT), node.value


def shown(text, words):
    """As look_words() does it: a whole text, or else the first part that matches."""
    for part, old, new in words:
        if not part and text == old:
            return new
        if part and old in text:
            return text.replace(old, new, 1)
    return text


class Words(unittest.TestCase):
    def test_no_text_talks_like_a_person(self):
        words = table()
        self.assertGreater(len(words), 40)
        texts = [*c_texts(), *python_texts()]
        self.assertGreater(len(texts), 2000)
        wrong = [f"{path}: {text}" for path, text in texts
                 if " " in text and not NOT_WORDS.search(text)
                 and PERSONAL.search(shown(text, words))]
        self.assertEqual(wrong, [], "Reword it in src/look/words.def")

    def test_every_replaced_text_still_exists(self):
        texts = [text for _, text in [*c_texts(), *python_texts()]]
        for part, old, _ in table():
            with self.subTest(text=old):
                self.assertTrue(any(old in text if part else old == text for text in texts),
                                "Upstream reworded it: check the new text and update the table")

    def test_replacements_keep_placeholders_and_links(self):
        for _, old, new in table():
            for pattern in (r"%[.0-9]*[a-z]", r"https?://\S+", r"k2unlocked\.org"):
                self.assertEqual(re.findall(pattern, old), re.findall(pattern, new), old)


if __name__ == "__main__":
    unittest.main()
