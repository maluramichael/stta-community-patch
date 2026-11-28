# STTA Community Patch

Inoffizieller Patch für Starship Troopers: Terran Ascendancy (Blue Tongue / Hasbro Interactive, 2000), englische Fassung.

Ziel: ein Patch, der alles enthält, was der Nvidia-Patch vom 29.10.2001 behebt, und dazu die Texte wieder anzeigt, die mit dem Nvidia-Patch fehlen (Optionsmenü, Einheitenbeschreibungen, Ladebildschirm). Zielsysteme: Windows XP (usagi, Pentium 4, GeForce 7800 GTX) und aktuelle Windows-Versionen.

## Regeln

- Keine Spieldateien im Repo: keine EXE, DLL, ISO oder Daten aus dem Spiel, auch keine gepatchten. Ausgeliefert wird ein Patcher (Byte-Patch gegen bekannte Hashes) oder eine Proxy-DLL.
- Spieldateien liegen auf vault unter `\\192.168.2.5\games\pc\Starship Troopers Terran Ascendancy (2000)\` (Mac/Linux: `/tank/games/pc/...`). Arbeitskopien und Ghidra-Projekte gehören nach `work/` (per `.gitignore` ausgeschlossen).
- Erkenntnisse kommen nach `docs/`, mit Offsets, Hashes und Belegen.

## Stand

Ausgangslage und bekannte Fakten: [docs/ausgangslage.md](docs/ausgangslage.md). Dateien und Hashes aller Stände: [docs/dateien.md](docs/dateien.md). Was Patch 1.1 und der Nvidia-Patch ändern, und warum Texte fehlen: [docs/patches.md](docs/patches.md). Analysewerkzeuge in `tools/` (Test: `uv run tools/test_tools.py`). Aufgaben: Kanboard-Board 60 (https://kanboard.malura.org/?controller=BoardViewController&action=show&project_id=60).
