# /// script
# requires-python = ">=3.12"
# dependencies = ["pefile==2024.8.26"]
# ///
"""Findet alle Aufrufe des Locale-Getters mit konstantem Index ('push imm; call getter').

Sucht roh über die Bytes des .text-Abschnitts, erfasst also auch Code, den Ghidra nicht als
Funktion erkannt hat. Getter: 0x401720 (1.0, 1.1), 0x401730 (Nvidia).

    uv run tools/locale_calls.py work/nvidia/StarshipTroopers.exe 0x401730 [--sites]
"""
from __future__ import annotations

import struct
import sys

import pefile


def locale_calls(code: bytes, code_va: int, getter: int, lookback: int = 24) -> dict[int, list[int]]:
    """Index -> Adressen der call-Befehle. Index -1: kein push davor gefunden (berechneter Index)."""
    hits: dict[int, list[int]] = {}
    for i in range(len(code) - 4):
        if code[i] != 0xE8:
            continue
        if code_va + i + 5 + struct.unpack_from("<i", code, i + 1)[0] != getter:
            continue
        index = -1
        for back in range(2, lookback):
            j = i - back
            if j < 0:
                break
            if back >= 5 and code[j] == 0x68:  # push imm32
                value = struct.unpack_from("<I", code, j + 1)[0]
                if value < 0x1000:
                    index = value
                    break
            if code[j] == 0x6A:  # push imm8
                index = code[j + 1]
                break
        hits.setdefault(index, []).append(code_va + i)
    return hits


def main(argv: list[str]) -> None:
    path, getter = argv[0], int(argv[1], 16)
    pe = pefile.PE(path)
    text = next(s for s in pe.sections if s.Name.startswith(b".text"))
    hits = locale_calls(text.get_data(), pe.OPTIONAL_HEADER.ImageBase + text.VirtualAddress, getter)
    for index in sorted(hits):
        sites = " ".join(hex(a) for a in hits[index]) if "--sites" in argv else ""
        print(f"{index}\t{len(hits[index])}\t{sites}".rstrip())


if __name__ == "__main__":
    main(sys.argv[1:])
