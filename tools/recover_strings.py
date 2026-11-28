# /// script
# requires-python = ">=3.12"
# dependencies = ["pefile==2024.8.26", "capstone==5.0.3"]
# ///
"""Gewinnt die englischen Texte für neue localedata-Zeilen aus einer älteren Exe zurück.

Die neuere Exe ruft an einer Stelle `push <zeile>; call <locale_getter>` auf, die ältere übergibt an der
entsprechenden Stelle noch das Literal (`push <adresse des strings>`). Beide Exes sind komplett neu
kompiliert, Adressen verschieben sich. Deshalb:

1. beide .text-Abschnitte linear disassemblieren und jeden Befehl normalisieren (Zahlen raus),
2. für jeden Getter-Aufruf in der neuen Exe den Versatz zur alten Exe per Abstimmung über
   gemeinsame 8er-Befehlsfolgen in der Umgebung bestimmen,
3. die Umgebung beider Exes per difflib ausrichten und im ausgetauschten Block der alten Exe
   das `push imm32` suchen, das auf einen String zeigt.

    uv run tools/recover_strings.py work/v1.0/StarshipTroopers.exe work/v1.1/StarshipTroopers.exe 0x401720 [--min 1002]
Ausgabe: zeile<TAB>text<TAB>neue Adresse<TAB>alte Adresse<TAB>Güte
"""
from __future__ import annotations

import difflib
import re
import struct
import sys
from collections import Counter, defaultdict

import capstone
import pefile

NUM = re.compile(r"0x[0-9a-f]+|\b\d+\b")


class Exe:
    def __init__(self, path: str):
        self.pe = pefile.PE(path)
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        text = next(s for s in self.pe.sections if s.Name.startswith(b".text"))
        self.text_va = self.base + text.VirtualAddress
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        md.skipdata = True
        self.ins = [(i.address, i.mnemonic, i.op_str, bytes(i.bytes)) for i in md.disasm(text.get_data(), self.text_va)]
        self.index = {a: k for k, (a, *_rest) in enumerate(self.ins)}
        self.tokens = [m + " " + NUM.sub("N", o) for _a, m, o, _b in self.ins]
        self.grams: dict[tuple, list[int]] = defaultdict(list)
        for k in range(len(self.tokens) - 8):
            self.grams[tuple(self.tokens[k:k + 8])].append(k)

    def string_at(self, va: int) -> str | None:
        try:
            off = self.pe.get_offset_from_rva(va - self.base)
        except Exception:
            return None
        data = self.pe.__data__
        if off is None or off >= len(data):
            return None
        end = data.find(b"\0", off, off + 512)
        if end <= off:
            return None
        raw = data[off:end]
        if not all(32 <= c < 127 for c in raw):
            return None
        return raw.decode("latin1")


def getter_calls(exe: Exe, getter: int) -> list[tuple[int, int, int]]:
    """(index des call-Befehls, index des push, zeile) für alle push imm; ...; call getter."""
    out = []
    for k, (a, m, o, b) in enumerate(exe.ins):
        if m == "call" and o == hex(getter):
            for j in range(k - 1, max(k - 6, 0), -1):
                pm, po = exe.ins[j][1], exe.ins[j][2]
                if pm == "push" and po.startswith("0x") or pm == "push" and po.isdigit():
                    v = int(po, 16) if po.startswith("0x") else int(po)
                    if v < 0x1000:
                        out.append((k, j, v))
                    break
    return out


def best_delta(old: Exe, new: Exe, k: int, radius: int = 120) -> tuple[int | None, int]:
    votes: Counter = Counter()
    for j in range(max(k - radius, 0), min(k + radius, len(new.tokens) - 8)):
        for p in old.grams.get(tuple(new.tokens[j:j + 8]), [])[:20]:
            votes[p - j] += 1
    if not votes:
        return None, 0
    d, n = votes.most_common(1)[0]
    return d, n


def recover(old: Exe, new: Exe, k: int, push_k: int, delta: int, window: int = 60):
    """push_k: Index des `push <zeile>` vor dem Getter-Aufruf k in der neuen Exe."""
    lo_n, hi_n = max(k - window, 0), min(k + 20, len(new.tokens))
    lo_o, hi_o = max(lo_n + delta - 20, 0), min(hi_n + delta + 20, len(old.tokens))
    a, b = old.tokens[lo_o:hi_o], new.tokens[lo_n:hi_n]
    sm = difflib.SequenceMatcher(None, a, b, autojunk=False)
    target = push_k - lo_n
    for op, i1, i2, j1, j2 in sm.get_opcodes():
        if not (j1 <= target < j2 or (op == "insert" and j1 <= target <= j2)):
            continue
        # gleiche Befehlsform: das gegenüberliegende push direkt prüfen, sonst den alten Block absuchen
        candidates = [i1 + (target - j1)] if op == "equal" else []
        candidates += list(range(max(i1 - 2, 0), min(i2 + 2, len(a))))
        for i in candidates:
            addr, m, o, _ = old.ins[lo_o + i]
            if m == "push" and o.startswith("0x"):
                text = old.string_at(int(o, 16))
                if text is not None:
                    return text, addr, sm.ratio()
        break
    return None, None, sm.ratio()


def main(argv: list[str]) -> None:
    sys.stdout.reconfigure(encoding="utf-8")
    old, new = Exe(argv[0]), Exe(argv[1])
    getter = int(argv[2], 16)
    minimum = int(argv[argv.index("--min") + 1]) if "--min" in argv else 1002
    for k, push_k, line in getter_calls(new, getter):
        if line < minimum:
            continue
        delta, votes = best_delta(old, new, k)
        if delta is None:
            print(f"{line}\t?\t{new.ins[k][0]:#x}\t-\tkein Anker")
            continue
        text, old_addr, ratio = recover(old, new, k, push_k, delta)
        print(f"{line}\t{text if text is not None else '?'}\t{new.ins[k][0]:#x}\t"
              f"{old_addr:#x}\t{ratio:.2f}/{votes}" if old_addr else
              f"{line}\t?\t{new.ins[k][0]:#x}\t-\t{ratio:.2f}/{votes}")


if __name__ == "__main__":
    main(sys.argv[1:])
