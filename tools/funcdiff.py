# /// script
# requires-python = ">=3.12"
# ///
"""Funktionsvergleich zweier Ghidra-Exporte (tools/ghidra/ExportFunctions.java).

Beide Fassungen sind komplett neu kompiliert, Adressen verschieben sich. Deshalb wird der
Decompiler-Output normalisiert (Adressen, Auto-Namen, Stack-Offsets raus) und die Funktionsliste
in Adressreihenfolge per difflib ausgerichtet: Der Linker legt die Funktionen in Quellreihenfolge ab.

    uv run tools/funcdiff.py work/export/v1.1_D3D.txt work/export/nvidia_D3D.txt [--diff] [--loose]

--loose ersetzt zusätzlich alle Zahlen: dann bleiben nur Funktionen übrig, deren Struktur sich
geändert hat, nicht nur Konstanten oder Feld-Offsets.
"""
from __future__ import annotations

import difflib
import re
import sys
from dataclasses import dataclass, field

AUTO = re.compile(r"\b(FUN|DAT|PTR|LAB|SUB|UNK|switchD|caseD|joined_r0x|code_r0x|s_\w*?|u_\w*?)_[0-9a-fA-F]{6,8}\b")
ADDR = re.compile(r"\b0x(00[45]|10)[0-9a-f]{5}\b")
LOOSE = False
VARS = re.compile(r"\b(local|param|uVar|iVar|pcVar|piVar|puVar|bVar|cVar|sVar|fVar|dVar|lVar|in_stack|auStack|uStack|iStack|pvVar|ppcVar|extraout_\w+|in_\w+|unaff_\w+)_?[0-9a-fx]*\b")


@dataclass
class Func:
    addr: str
    name: str
    size: int
    strings: list[str] = field(default_factory=list)
    calls: list[str] = field(default_factory=list)
    code: str = ""

    @property
    def norm(self) -> str:
        body = self.code.split("{", 1)[-1]
        body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
        body = AUTO.sub(r"\1", body)
        body = ADDR.sub("ADDR", body)
        body = VARS.sub("v", body)
        if LOOSE:
            body = re.sub(r"\b(0x[0-9a-fA-F]+|\d+)\b", "N", body)
        return re.sub(r"\s+", " ", body).strip()

    @property
    def label(self) -> str:
        named = not re.match(r"(FUN|thunk_FUN)_", self.name)
        return f"{self.addr} {self.name if named else ''}".strip()


def parse(path: str) -> list[Func]:
    funcs: list[Func] = []
    in_code = False
    for line in open(path, encoding="utf-8", errors="replace"):
        line = line.rstrip("\n")
        if line.startswith("=== FUNC "):
            _, _, addr, name, size = line.split(" ", 4)
            funcs.append(Func(addr, name, int(size.split("=")[1])))
            in_code = False
        elif not funcs:
            continue
        elif in_code:
            funcs[-1].code += line + "\n"
        elif line == "--- C":
            in_code = True
        elif line.startswith("STR "):
            funcs[-1].strings.append(line[4:])
        elif line.startswith("CALL "):
            funcs[-1].calls.append(line[5:])
    return funcs


def compare(a: list[Func], b: list[Func]):
    """Liefert (art, alt, neu): 'same', 'changed', 'removed', 'added'."""
    sm = difflib.SequenceMatcher(None, [f.norm for f in a], [f.norm for f in b], autojunk=False)
    for op, i1, i2, j1, j2 in sm.get_opcodes():
        if op == "equal":
            for x, y in zip(a[i1:i2], b[j1:j2]):
                yield "same", x, y
            continue
        olds, news = a[i1:i2], b[j1:j2]
        # innerhalb eines geänderten Blocks paarweise per Ähnlichkeit zuordnen
        used = set()
        for x in olds:
            best, score = None, 0.0
            for k, y in enumerate(news):
                if k in used:
                    continue
                r = difflib.SequenceMatcher(None, x.norm, y.norm, autojunk=False).quick_ratio()
                if r > score:
                    best, score = k, r
            if best is not None and score >= 0.6:
                used.add(best)
                yield "changed", x, news[best]
            else:
                yield "removed", x, None
        for k, y in enumerate(news):
            if k not in used:
                yield "added", None, y


def main(argv: list[str]) -> None:
    global LOOSE
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    show_diff = "--diff" in argv
    LOOSE = "--loose" in argv
    paths = [p for p in argv if not p.startswith("--")]
    a, b = parse(paths[0]), parse(paths[1])
    counts: dict[str, int] = {}
    for kind, x, y in compare(a, b):
        counts[kind] = counts.get(kind, 0) + 1
        if kind == "same":
            continue
        f = x or y
        strs = "; ".join(sorted(set((x.strings if x else []) + (y.strings if y else [])))[:6])
        print(f"{kind:8} {x.label if x else '-':28} -> {y.label if y else '-':28} size {x.size if x else '-'}->{y.size if y else '-'}  [{strs}]")
        if show_diff and kind == "changed":
            for l in difflib.unified_diff(x.code.splitlines(), y.code.splitlines(), lineterm="", n=2):
                print("    " + l)
    print("Summe:", counts)


if __name__ == "__main__":
    main(sys.argv[1:])
