# /// script
# requires-python = ">=3.12"
# dependencies = ["pefile==2024.8.26"]
# ///
"""PE-Vergleich mehrerer Fassungen einer Datei: Header, Sektionen, Imports, Exports, Ressourcen.

    uv run tools/pe_report.py work/v1.0/D3D.dll work/v1.1/D3D.dll work/nvidia/D3D.dll
"""
from __future__ import annotations

import datetime as dt
import hashlib
import sys
from pathlib import Path

import pefile


def summary(path: Path) -> dict:
    data = path.read_bytes()
    pe = pefile.PE(data=data)
    fh, oh = pe.FILE_HEADER, pe.OPTIONAL_HEADER
    imports = {}
    for entry in getattr(pe, "DIRECTORY_ENTRY_IMPORT", []):
        imports[entry.dll.decode().lower()] = sorted(
            (i.name.decode() if i.name else f"#{i.ordinal}") for i in entry.imports)
    exports = []
    if hasattr(pe, "DIRECTORY_ENTRY_EXPORT"):
        exports = sorted((e.name.decode() if e.name else f"#{e.ordinal}", e.address)
                         for e in pe.DIRECTORY_ENTRY_EXPORT.symbols)
    resources = []
    if hasattr(pe, "DIRECTORY_ENTRY_RESOURCE"):
        for rtype in pe.DIRECTORY_ENTRY_RESOURCE.entries:
            tname = str(rtype.name) if rtype.name else pefile.RESOURCE_TYPE.get(rtype.id, rtype.id)
            for rid in rtype.directory.entries:
                for lang in rid.directory.entries:
                    d = lang.data.struct
                    blob = pe.get_data(d.OffsetToData, d.Size)
                    resources.append((tname, rid.name and str(rid.name) or rid.id, lang.id, d.Size,
                                      hashlib.sha256(blob).hexdigest()[:12]))
    version = {}
    for fi in getattr(pe, "FileInfo", []) or []:
        for item in fi:
            for st in getattr(item, "StringTable", []):
                version.update({k.decode(): v.decode() for k, v in st.entries.items()})
    return {
        "path": str(path), "size": len(data), "sha256": hashlib.sha256(data).hexdigest(),
        "timestamp": dt.datetime.fromtimestamp(fh.TimeDateStamp, dt.UTC).strftime("%Y-%m-%d %H:%M:%S UTC"),
        "linker": f"{oh.MajorLinkerVersion}.{oh.MinorLinkerVersion}",
        "image_base": hex(oh.ImageBase), "entry": hex(oh.AddressOfEntryPoint),
        "size_of_image": hex(oh.SizeOfImage), "checksum": hex(oh.CheckSum),
        "sections": [(s.Name.rstrip(b"\0").decode(), hex(s.VirtualAddress), hex(s.Misc_VirtualSize),
                      hex(s.PointerToRawData), hex(s.SizeOfRawData), hashlib.sha256(s.get_data()).hexdigest()[:12])
                     for s in pe.sections],
        "imports": imports, "exports": exports, "resources": resources, "version": version,
    }


def report(paths: list[Path]) -> str:
    infos = [summary(p) for p in paths]
    out = []
    for i in infos:
        out.append(f"## {i['path']}")
        for key in ("size", "sha256", "timestamp", "linker", "image_base", "entry", "size_of_image", "checksum"):
            out.append(f"- {key}: {i[key]}")
        if i["version"]:
            out.append("- version: " + ", ".join(f"{k}={v}" for k, v in i["version"].items()))
        out.append("- sections (name, va, vsize, raw, rawsize, sha256[:12]):")
        out += [f"    {s}" for s in i["sections"]]
        out.append(f"- imports: {sum(len(v) for v in i['imports'].values())} in {len(i['imports'])} DLLs")
        out.append(f"- exports: {len(i['exports'])}, resources: {len(i['resources'])}")
    base = infos[0]
    for other in infos[1:]:
        out.append(f"## Unterschiede {base['path']} -> {other['path']}")
        for dll in sorted(set(base["imports"]) | set(other["imports"])):
            a, b = set(base["imports"].get(dll, [])), set(other["imports"].get(dll, []))
            if a != b:
                out.append(f"- imports {dll}: +{sorted(b - a)} -{sorted(a - b)}")
        ea, eb = {n for n, _ in base["exports"]}, {n for n, _ in other["exports"]}
        if ea != eb:
            out.append(f"- exports: +{sorted(eb - ea)} -{sorted(ea - eb)}")
        ra, rb = set(base["resources"]), set(other["resources"])
        if ra != rb:
            out.append(f"- resources: +{sorted(rb - ra, key=str)} -{sorted(ra - rb, key=str)}")
        base = other
    return "\n".join(out)


if __name__ == "__main__":
    print(report([Path(p) for p in sys.argv[1:]]))
