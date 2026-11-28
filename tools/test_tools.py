# /// script
# requires-python = ">=3.12"
# dependencies = ["pefile==2024.8.26"]
# ///
"""Tests für funcdiff und locale_calls mit synthetischen Daten (keine Spieldateien nötig).

    uv run tools/test_tools.py
"""
from __future__ import annotations

import struct
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))

import funcdiff  # noqa: E402
from locale_calls import locale_calls  # noqa: E402

OLD = """=== FUNC 10001000 FUN_10001000 size=10
--- C
void FUN_10001000(void) { DAT_100d25a0 = 1; FUN_10002000(); }
=== FUNC 10001010 SPPD_Init size=20
STR hello
--- C
int SPPD_Init(int param_1) { return *(int *)(param_1 + 0x1dc8); }
=== FUNC 10001030 FUN_10001030 size=8
--- C
void FUN_10001030(void) { return; }
"""

NEW = """=== FUNC 10001000 FUN_10001000 size=10
--- C
void FUN_10001000(void) { DAT_100d2400 = 1; FUN_10002030(); }
=== FUNC 10001010 SPPD_Init size=24
STR hello
--- C
int SPPD_Init(int param_1) { return *(int *)(param_1 + 0x1dcc); }
=== FUNC 10001030 FUN_10001030 size=8
--- C
void FUN_10001030(void) { return; }
=== FUNC 10001040 FUN_10001040 size=30
--- C
int FUN_10001040(uint param_1) { if (param_1 < 5) return 1; return 0; }
"""


def kinds(old: str, new: str, loose: bool) -> list[tuple[str, str | None, str | None]]:
    with tempfile.TemporaryDirectory() as tmp:
        a, b = Path(tmp, "a.txt"), Path(tmp, "b.txt")
        a.write_text(old, encoding="utf-8")
        b.write_text(new, encoding="utf-8")
        funcdiff.LOOSE = loose
        return [(k, x and x.name, y and y.name) for k, x, y in funcdiff.compare(funcdiff.parse(str(a)), funcdiff.parse(str(b)))]


def test_funcdiff() -> None:
    strict = kinds(OLD, NEW, loose=False)
    # verschobene Adressen allein sind keine Änderung, ein verschobenes Feld-Offset schon
    assert ("same", "FUN_10001000", "FUN_10001000") in strict
    assert ("changed", "SPPD_Init", "SPPD_Init") in strict
    assert ("same", "FUN_10001030", "FUN_10001030") in strict
    assert ("added", None, "FUN_10001040") in strict
    # --loose ignoriert Zahlen, das Offset ist dann gleich
    assert ("same", "SPPD_Init", "SPPD_Init") in kinds(OLD, NEW, loose=True)
    funcdiff.LOOSE = False


def test_locale_calls() -> None:
    va, getter = 0x401000, 0x401800

    def call(at: int) -> bytes:
        return b"\xE8" + struct.pack("<i", getter - (va + at + 5))

    code = bytearray()
    code += b"\x68" + struct.pack("<I", 0x408)        # push 0x408
    code += call(len(code))                            # call getter
    code += b"\x6A\x0E"                                # push 14
    code += b"\x50"                                    # push eax
    code += call(len(code))
    code += b"\x90" * 30                               # kein push in Reichweite
    code += call(len(code))
    code += b"\x68" + struct.pack("<I", 0x408)
    code += b"\xE8" + struct.pack("<i", 0x100)         # call auf andere Funktion
    hits = locale_calls(bytes(code), va, getter)
    assert sorted(hits) == [-1, 14, 0x408], hits
    assert len(hits[0x408]) == 1


if __name__ == "__main__":
    test_funcdiff()
    test_locale_calls()
    print("ok")
