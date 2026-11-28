# /// script
# requires-python = ">=3.10"
# dependencies = ["bsdiff4==1.4.4"]
# ///
"""Erzeugt die Byte-Deltas des Patchers und src/patcher/patch_table.h.

Ziel ist der Stand des Nvidia-Patches (Exe, D3D.dll, FONTS aus Patch 1.1). Für jede unterstützte
Ausgangsfassung (1.0 von CD, Patch 1.1) entsteht pro abweichender Datei ein Delta. Die Original-Dateien
selbst landen nie im Paket.

    uv run tools/make_patch.py --base10 D:/Games/stta/base10 --p11 work/v1.1 --nv work/nvidia --out build/package/data

--base10: eine Installation von 1.0 (CD-Datenordner plus Gruppe "Program Files", siehe docs/testaufbau.md)
--p11, --nv: die entpackten Patch-Archive
"""
import argparse
import hashlib
import struct
import sys
from pathlib import Path

import bsdiff4.core

# Dateien, die die Patches mitbringen (README und Log nicht)
TARGETS = [
    "StarshipTroopers.exe",
    "D3D.dll",
    "FONTS/Fonts_eng.b2d",
    "FONTS/Fonts_ger.b2d",
    "FONTS/Textures/font.ppm",
    "FONTS/Textures/fonts.ppm",
    "FONTS/Textures/verdana.ppm",
]
# Quelle für Dateien, die es in der Ausgangsfassung noch nicht gibt (1.0 kennt keine Fonts_<sprache>.b2d)
FALLBACK_SOURCE = {"FONTS/Fonts_eng.b2d": "fonts/font.b2d", "FONTS/Fonts_ger.b2d": "fonts/font.b2d"}
MAGIC = b"STTADLT1"


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def find(root: Path, rel: str) -> Path | None:
    """Pfad ohne Rücksicht auf Groß-/Kleinschreibung (Windows), None wenn nicht vorhanden."""
    cur = root
    for part in rel.split("/"):
        if not cur.is_dir():
            return None
        match = [p for p in cur.iterdir() if p.name.lower() == part.lower()]
        if not match:
            return None
        cur = match[0]
    return cur if cur.is_file() else None


def read_tree(root: Path, overlays: list[Path]) -> dict[str, bytes]:
    """Stand einer Installation: 1.0-Dateien, darüber die Patch-Ordner der Reihe nach."""
    tree = {}
    names = set(TARGETS) | set(FALLBACK_SOURCE.values())
    for rel in names:
        p = find(root, rel)
        if p:
            tree[rel.lower()] = p.read_bytes()
    for overlay in overlays:
        for rel in TARGETS:
            p = find(overlay, rel)
            if p:
                tree[rel.lower()] = p.read_bytes()
    return tree


def offtin(b: bytes) -> int:
    """bsdiff-Zahl: 8 Byte, Betrag little endian, Vorzeichen im obersten Bit."""
    v = int.from_bytes(b, "little")
    return -(v & ~(1 << 63)) if v >> 63 else v


def encode_delta(old: bytes, new: bytes) -> bytes:
    raw_ctrl, diff, extra = bsdiff4.core.diff(old, new)
    ctrl = [tuple(offtin(raw_ctrl[i + k * 8: i + k * 8 + 8]) for k in range(3)) for i in range(0, len(raw_ctrl), 24)]
    head = MAGIC + struct.pack("<4I", len(new), len(ctrl), len(diff), len(extra))
    body = b"".join(struct.pack("<IIi", x, y, z) for x, y, z in ctrl)
    return head + body + diff + extra


def apply_delta(old: bytes, delta: bytes) -> bytes:
    """Gegenprobe in Python, gleiche Regeln wie src/patcher/delta.h."""
    assert delta[:8] == MAGIC
    size, n, diff_len, extra_len = struct.unpack_from("<4I", delta, 8)
    pos = 24
    ctrl = [struct.unpack_from("<IIi", delta, pos + i * 12) for i in range(n)]
    diff = delta[pos + n * 12: pos + n * 12 + diff_len]
    extra = delta[pos + n * 12 + diff_len:]
    assert len(extra) == extra_len
    out = bytearray()
    old_pos = dp = ep = 0
    for x, y, z in ctrl:
        for k in range(x):
            o = old_pos + k
            out.append((diff[dp + k] + (old[o] if 0 <= o < len(old) else 0)) & 0xFF)
        dp += x
        old_pos += x
        out += extra[ep: ep + y]
        ep += y
        old_pos += z
    assert len(out) == size
    return bytes(out)


def c_wstr(rel: str) -> str:
    return 'L"' + rel.replace("/", "\\\\") + '"'


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--base10", type=Path, required=True)
    ap.add_argument("--p11", type=Path, required=True)
    ap.add_argument("--nv", type=Path, required=True)
    ap.add_argument("--out", type=Path, required=True, help="Ordner für die Deltas (Paket: data/)")
    ap.add_argument("--header", type=Path, default=Path(__file__).resolve().parent.parent / "src/patcher/patch_table.h")
    a = ap.parse_args()

    target = read_tree(a.base10, [a.p11, a.nv])
    sources = [
        ("10", "1.0 (CD)", read_tree(a.base10, [])),
        ("11", "Patch 1.1", read_tree(a.base10, [a.p11])),
        ("nv", "Nvidia patch", target),
    ]
    a.out.mkdir(parents=True, exist_ok=True)
    lines = [
        "/* Erzeugt von tools/make_patch.py, nicht von Hand ändern. */",
        "#ifndef PATCH_TABLE_H",
        "#define PATCH_TABLE_H",
        "",
        "struct patch_step { const wchar_t *dst; const wchar_t *src; const char *src_sha; const wchar_t *delta; const char *dst_sha; };",
        "struct patch_version { const wchar_t *name; const char *exe_sha; const char *d3d_sha; const struct patch_step *steps; int n_steps; };",
        "",
    ]
    versions = []
    for key, name, tree in sources:
        steps = []
        for rel in TARGETS:
            new = target[rel.lower()]
            if tree.get(rel.lower()) == new:
                continue
            src_rel = rel if rel.lower() in tree else FALLBACK_SOURCE[rel]
            old = tree[src_rel.lower()]
            delta = encode_delta(old, new)
            assert apply_delta(old, delta) == new, f"Gegenprobe fehlgeschlagen: {key} {rel}"
            delta_name = f"{key}-{Path(rel).name}.dlt"
            (a.out / delta_name).write_bytes(delta)
            steps.append((rel, src_rel, sha(old), delta_name, sha(new)))
            print(f"{name}: {rel} <- {src_rel}, Delta {len(delta)} Bytes")
        if steps:
            lines.append(f"static const struct patch_step steps_{key}[] = {{")
            for rel, src_rel, src_sha, delta_name, dst_sha in steps:
                lines.append(f'    {{ {c_wstr(rel)}, {c_wstr(src_rel)}, "{src_sha}", {c_wstr(delta_name)}, "{dst_sha}" }},')
            lines += ["};", ""]
        versions.append((name, sha(tree["starshiptroopers.exe"]), sha(tree["d3d.dll"]), f"steps_{key}" if steps else "0", len(steps)))
    lines.append("static const struct patch_version patch_versions[] = {")
    for name, exe, d3d, steps, n in versions:
        lines.append(f'    {{ L"{name}", "{exe}", "{d3d}", {steps}, {n} }},')
    lines += ["};", "", "#endif", ""]
    a.header.write_text("\n".join(lines), encoding="utf-8")
    print(f"geschrieben: {a.header}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
