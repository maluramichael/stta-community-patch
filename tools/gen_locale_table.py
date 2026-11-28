# /// script
# requires-python = ">=3.12"
# ///
"""Erzeugt src/dinput-proxy/locale_eng_extra.h aus locale_eng_extra.txt (Zeilen 1002-1103).

    uv run tools/gen_locale_table.py
"""
from __future__ import annotations

import re
from pathlib import Path

SRC = Path(__file__).resolve().parent.parent / "src" / "dinput-proxy"
FIRST, COUNT = 1002, 102  # Zeilen 1002 bis 1103, die Nvidia-Exe erwartet 1104 Zeilen


def parse(text: str) -> dict[int, str]:
    lines: dict[int, str] = {}
    for raw in text.splitlines():
        if not raw.strip() or raw.lstrip().startswith(";"):
            continue
        m = re.fullmatch(r"line(\d+)=(.*)", raw)
        if not m:
            raise ValueError(f"ungültige Zeile: {raw!r}")
        n = int(m.group(1))
        if not FIRST <= n < FIRST + COUNT:
            raise ValueError(f"Zeile {n} außerhalb von {FIRST}..{FIRST + COUNT - 1}")
        if n in lines:
            raise ValueError(f"Zeile {n} doppelt")
        if not m.group(2).isascii():
            raise ValueError(f"Zeile {n}: nur ASCII, die Schrift des Spiels kennt keine anderen Zeichen")
        lines[n] = m.group(2)
    return lines


def c_string(s: str) -> str:
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def render(lines: dict[int, str]) -> str:
    out = ["/* Erzeugt von tools/gen_locale_table.py aus locale_eng_extra.txt, nicht von Hand ändern. */",
           f"#define LOCALE_EXTRA_FIRST {FIRST}", f"#define LOCALE_EXTRA_COUNT {COUNT}",
           "static const char *const locale_eng_extra[LOCALE_EXTRA_COUNT] = {"]
    for n in range(FIRST, FIRST + COUNT):
        out.append(f"    /* {n} */ {c_string(lines[n]) if n in lines else 'NULL'},")
    out.append("};")
    return "\n".join(out) + "\n"


if __name__ == "__main__":
    table = parse((SRC / "locale_eng_extra.txt").read_text(encoding="utf-8"))
    (SRC / "locale_eng_extra.h").write_text(render(table), encoding="utf-8", newline="\n")
    print(f"{len(table)} Zeilen -> locale_eng_extra.h")
