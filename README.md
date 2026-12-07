# STTA Community Patch

<!-- links:start -->
[![Support me on Ko-fi](https://malura.de/assets/badge/kofi.svg)](https://malura.de/go/kofi?ref=stta-community-patch)
[![Check out my page](https://malura.de/assets/badge/malura.svg)](https://malura.de/go/site?ref=stta-community-patch)
[![Join the Discord](https://malura.de/assets/badge/discord.svg)](https://malura.de/go/discord?ref=stta-community-patch)
<!-- links:end -->
[![License: Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)

An unofficial community patch for **Starship Troopers: Terran Ascendancy** (Blue Tongue Software / Hasbro Interactive, 2000), English PC version.

Goal: everything the official Nvidia patch (29 Oct 2001) fixes, plus the menu texts that have been missing since patch 1.1, plus fixes that make the game usable on current Windows. Target systems: Windows XP era hardware and Windows 10/11.

This repository contains no game files. You need your own copy of the game and the official patches. What we ship is code that patches the game in memory (proxy DLL) and, later, data files we write ourselves.

## Quick start

Bugs, questions, ideas: come to the [Discord](https://malura.de/go/discord?ref=stta-community-patch).

1. Install the game from your CD as usual.
2. Download `sttafix-setup-<version>.exe` from the [latest release](https://github.com/maluramichael/stta-community-patch/releases/latest) and run it.
3. Start the game with the desktop shortcut, choose your display settings and press Play. Keep the CD (or its image) in the drive, the game checks for it.

Works on Windows XP SP3 up to Windows 11. On Windows 8 and later the setup adds dgVoodoo2, so nothing else is needed.

## What you get

- Menu texts that have been missing since patch 1.1 (options, unit description, loading screen, briefing).
- A mouse that works on current hardware, kept inside the game picture.
- No more crash at startup on fast CPUs.
- Window, borderless or full screen, sharp whole-number or smooth scaling, Alt+Enter.
- Intro movies are skipped by default. They only play where the Indeo 5 codec exists (Windows XP); there Esc or Space ends one. The patch also adds a click for that, which is not verified in a running movie yet.
- A launcher for the game settings and a clean uninstall that restores your original files.

| | |
|---|---|
| ![mission briefing with text](docs/bilder/spiel-briefing.jpg) | ![strike team selection](docs/bilder/spiel-trupp.jpg) |
| ![first mission, landing zone](docs/bilder/spiel-landung.jpg) | ![first mission, troopers moving out](docs/bilder/spiel-mission.jpg) |

The pictures show the patched game on Windows 11, from a new campaign into the first mission.

## What we found

All claims below are backed by disassembly (Ghidra), runtime instrumentation (Frida) and screenshots. Details, addresses and hashes are in [`docs/`](docs) (German).

### 1. The missing menu texts are caused by a too short `localedata.eng`

Known symptom since 2001 (PCGamingWiki: "text in the options menu, unit description and in the loading screen may not be visible" with the Nvidia patch). The cause was unknown.

From patch 1.1 on, the executable no longer contains the English menu strings. It reads them from `locale/localedata.eng` by line number, and it expects a fixed number of lines: 1002 in version 1.0, **1055 in 1.1, 1104 in the Nvidia patch**. The English CD ships a file with only 1002 lines (`line0` to `line1001`), and neither patch ships a new one. Every string at line 1002 or later is loaded as an empty string.

Proof in the running game: adding placeholder lines `line1002=#1002` … `line1103=#1103` makes the numbers appear exactly where text was missing.

| Options menu, Nvidia patch | Same, with placeholder lines 1002-1103 |
|---|---|
| ![options menu without text](docs/bilder/nvidia-optionen-ohne-text.png) | ![options menu with placeholder line numbers](docs/bilder/nvidia-optionen-platzhalter-zeilen.png) |

Patch 1.1 shows the same empty options menu ([screenshot](docs/bilder/v11-optionen-ohne-text.png)), so this is not a bug of the Nvidia patch alone.

**Fixed.** We recovered the English text of every line the executables ask for (1004 to 1077) from the older executables, which still pass the same strings as literals at the corresponding code locations (`tools/recover_strings.py`, list in [`locale_eng_extra.txt`](src/dinput-proxy/locale_eng_extra.txt)). Our `dinput.dll` returns these texts whenever a line from 1002 on is empty. Your `localedata.eng` is not modified, and if it does contain text, the file wins.

| Screen (Nvidia patch) | without fix | with fix |
|---|---|---|
| Options | ![](docs/bilder/nvidia-optionen-ohne-text.png) | ![](docs/bilder/nvidia-optionen-mit-fix.png) |
| Unit description (Trooper Profile) | ![](docs/bilder/nvidia-trooper-profil-ohne-text.png) | ![](docs/bilder/nvidia-trooper-profil-mit-fix.png) |
| Loading screen | ![](docs/bilder/nvidia-laden-ohne-text.png) | ![](docs/bilder/nvidia-laden-mit-fix.png) |
| Mission briefing | ![](docs/bilder/nvidia-briefing-ohne-text.png) | ![](docs/bilder/nvidia-briefing-mit-fix.png) |

More screens and how each line was identified: [`docs/fix-menuetexte.md`](docs/fix-menuetexte.md) (German).

### 2. Both official patches are full recompiles

Patch 1.1 and the Nvidia patch rebuilt `StarshipTroopers.exe` and `D3D.dll` completely (new timestamps, every function moved). Notable changes:

- **Patch 1.1**: localization (language from the registry, per-language fonts, menu strings moved to `localedata`), input only from the system keyboard and mouse (fix for USB device crashes), a log file `btlog.log`.
- **Nvidia patch, `D3D.dll`**: no forced `DDSCAPS_VIDEOMEMORY` on the primary and back buffers, no `DDSCAPS_3DDEVICE` on textures, bounds checks in the terrain visibility recursion. A terrain structure shared by exe and DLL grew by 4 bytes, so the Nvidia exe and the Nvidia DLL only work together.
- The function named in the well-known 1.1 crash, `SPPD_RenderFVFPolygonPhysical`, is identical in all three versions.
- The timing routine that overflows on fast CPUs (integer divide overflow `c0000095` when `QueryPerformanceFrequency` reports the TSC rate, e.g. on Windows XP with a Pentium 4 at 3.2 GHz, or when the TSC runs above 4.29 GHz) is unchanged in all versions. **Fixed** in our `dinput.dll`, see [`docs/fix-zeitmessung.md`](docs/fix-zeitmessung.md) (German).

### 3. The mouse is unusable on modern PCs

The game builds its own cursor from raw DirectInput deltas and, if pointer acceleration is enabled in Windows, multiplies them by 2 or 4. With a modern high-DPI mouse, one pixel of movement moves the game cursor by hundreds of pixels. It also grabs mouse and keyboard exclusively, and with the `nonexclusive` switch it keeps warping the Windows cursor to the window centre.

**Fixed** by our proxy `dinput.dll` (see below): the game cursor follows the Windows cursor, no cursor warping, mouse and keyboard non-exclusive.

### 4. Smaller bugs found along the way

- An install folder whose last name contains a dot (e.g. `STTA v1.1`) breaks the game: it computes its working directory with `_splitpath`, treats `.1` as a file extension, ends up in the parent folder and aborts.
- Without the original setup program, the D3D driver selection is missing from the registry. The game then tries to start `Setup.exe`, which Windows only runs elevated because of its name, and shows "Reinstall Required".
- The primary display is stored with a private placeholder GUID `{246C510F-1813-11D3-A1CE-000001219738}`, not `GUID_NULL`. A wrong value makes `D3D.dll` fail silently and crash on cleanup.

## The fix: `dinput.dll`

A proxy for `DINPUT.dll`. The game imports only `DirectInputCreateEx` from it. Our DLL forwards that call to the system DLL and patches the executable in memory when it loads:

- the locale getter, to fill the missing menu texts,
- the mouse read routine, so the game cursor follows the Windows cursor,
- the `SetCursorPos` import, so the game stops warping the cursor,
- the DirectInput cooperative levels of mouse and keyboard (non-exclusive, foreground only).
- the CPU speed measurement at startup, which no longer overflows (`c0000095`).

It only patches if the expected bytes are found (patch 1.1 or Nvidia patch executable). With any other executable it changes nothing. It writes what it did to `sttafix.log` in the game folder. Set `STTAFIX_TEXT=0` to switch the text fix off for comparison.

Manual install for patch 1.1 or the Nvidia patch: copy `dinput.dll` next to `StarshipTroopers.exe`. Remove it to undo.

Tested on Windows 11 with dgVoodoo2 2.87 in windowed mode and on Windows XP SP3 (Pentium 4 3.2 GHz, GeForce 7800 GTX): menus with all texts, a training mission at 1280x1024.

## Setup and launcher: `sttafix-setup.exe`

Install the game from CD as usual, then run the setup. It finds or asks for the game folder, shows which version it found, brings it up to the Nvidia patch with our `dinput.dll`, and backs up every file it replaces. It also puts a launcher (`sttalauncher.exe`) into the game folder, adds a desktop shortcut and an entry under "Apps", so the patch can be removed like any other program.

| Setup | Launcher |
|---|---|
| ![setup](docs/bilder/setup-ordner-gefunden.png) | ![launcher](docs/bilder/launcher.png) |

The launcher sets resolution, colour depth, display mode (window, borderless, full screen), scaling (sharp whole-number factor or smooth), language and "skip intro movies", writes the registry values the game expects (including the ones whose absence causes "Reinstall Required") and starts the game. "Uninstall patch..." restores the original files.

Setup and launcher are one small Win32 program without C runtime, like the DLL and the patcher, so it runs on Windows XP SP3 as well. The patch data is embedded. Design, the registry virtualization detail and test results: [`docs/installer.md`](docs/installer.md) (German). Tested on Windows 11 and on real Windows XP SP3 (install over 0.1.0, game start from the launcher, uninstall). That XP test was done with 0.2.0; 0.3.0 has not been tested on XP yet. On Windows 8, 10 and 11 the game needs a DirectDraw wrapper. Since 0.3.0 the setup adds [dgVoodoo2](https://dege.fw.hu/) by Dege there: unmodified DLLs and a config for this game. It skips this if the game folder already has a `DDraw.dll`.

### Display and mouse

With dgVoodoo2, `dinput.dll` also handles the display:

- The game is DPI aware.
- In window mode the window grows to a whole-number multiple of the game resolution.
- The cursor is mapped onto the scaled picture. dgVoodoo does not translate mouse coordinates when it adds black borders.
- The mouse stays inside the picture while the game has the focus.
- Alt+Enter is remembered for the next start.

Blurred borders are not possible with dgVoodoo, the borders are black. Details and test results: [`docs/anzeige.md`](docs/anzeige.md) (German).

## The patcher: `sttapatch.exe`

The command line version of the setup, without launcher. Setup and patcher share the same code and backup format, so each can remove an install made by the other.


Brings an unmodified install of 1.0 (CD) or patch 1.1 up to the official Nvidia patch and adds `dinput.dll`. The package contains no game files, only byte deltas (bsdiff method) against your original files. Every input and output file is checked by SHA256 before anything is written, the originals go to `sttafix-backup\`, and `sttapatch /undo` restores them. Player instructions: [`dist/README.txt`](dist/README.txt). Details and test results: [`docs/patcher.md`](docs/patcher.md) (German).

Tested on Windows 11 with fresh installs of 1.0 and 1.1: the patched files are byte-identical to the official patch files, the game runs with all fixes, and undo restores every original file.

## Building

Visual Studio 2022 with C++ (Win32), CMake and [uv](https://docs.astral.sh/uv/):

```sh
pwsh tools/build.ps1 -Version 0.1
```

This builds `dinput.dll`, `sttapatch.exe` and `sttasetup.exe`, runs the tests and `tools/check_xp.py`, and writes `build/sttafix-0.1.zip` plus the single-file setup `build/sttafix-setup-0.1.exe`. Creating the deltas needs your own game files (an install of 1.0 plus the extracted patches 1.1 and Nvidia, paths as script parameters). Without them you get the binaries only, and the setup can only handle installs that already have the Nvidia patch.

`pwsh tools/build-setup.ps1 -Version 0.3.0` builds the same without game files: it downloads the deltas from release 0.2.0 (they depend only on the original game files, not on our code) and checks them by SHA256. GitHub Actions runs exactly this on every push to `master` and attaches setup and package to the run (`.github/workflows/build.yml`). A tag `v*`, set with `tools/release.ps1 -Version x.y.z`, publishes a release with both files.

Windows XP support without the old `v141_xp` toolset: all binaries skip the C runtime (own entry point, Win32 only), target subsystem 5.01 and import only functions that exist on Windows 2000/XP. `tools/check_xp.py` enforces that after every build.

## Running the game on Windows 10/11 for testing

See [`docs/testaufbau.md`](docs/testaufbau.md) (German) for the full setup: building an install from the CD without the installer, dgVoodoo2 in windowed mode, the registry values the game needs (`tools/set-registry.ps1`, no admin rights required thanks to registry virtualization), startup switches (`debuglog`, `nomovies`, `nonexclusive`), and scripts to start the game and take screenshots of its window only.

## Repository layout

How the parts fit together: [`docs/architecture.md`](docs/architecture.md).

| Path | Content |
|---|---|
| `docs/ausgangslage.md` | starting point and the original problem report |
| `docs/dateien.md` | SHA256 of every relevant file of 1.0, 1.1 and the Nvidia patch |
| `docs/patches.md` | what patch 1.1 and the Nvidia patch change, with addresses |
| `docs/testaufbau.md` | test setup on Windows 11, results, mouse fix details |
| `docs/fix-menuetexte.md` | text fix: how each missing line was identified, before/after screenshots |
| `docs/fix-zeitmessung.md` | timing overflow fix and how it was tested with a simulated Windows XP timer |
| `docs/recherche.md` | what the community already knows: projects, fixes, localized versions |
| `docs/patcher.md` | patcher design, Windows XP build, test on fresh installs |
| `docs/anzeige.md` | display modes, scaling and mouse capture with dgVoodoo2 |
| `docs/installer.md` | setup and launcher: design, registry, uninstall, tests, reuse for a rebuilt executable |
| `src/dinput-proxy/` | the fix (`dinput.dll`) and the recovered texts |
| `src/patcher/` | setup and launcher (`sttasetup.exe`), the patcher (`sttapatch.exe`) and their shared core: SHA256, delta format, generated hash table |
| `dist/` | player instructions shipped in the package (German and English) |
| `tools/` | build script, delta generator, XP check, analysis tools (Ghidra export script, function diff, PE report, locale call scanner), test scripts |

## Prior work and thanks

As far as we could find, nobody has reverse engineered STTA before. Blue Tongue's later engine TOSHI is well researched by the [OpenJPOG](https://github.com/AdventureT/OpenJPOG), [OpenBarnyard](https://github.com/InfiniteC0re/OpenBarnyard) and [OpenToshi](https://github.com/AdventureT/OpenToshi) projects. The comment threads on [Murray Lorden's blog post](https://muzboz.blogspot.com/2015/06/starship-troopers-terran-ascendancy.html) collect years of player experience with this game.

## License

Our code and documentation: Apache License 2.0, see [LICENSE](LICENSE) and [NOTICE](NOTICE). Please credit Michael Malura (malura.de) when you use this code. dgVoodoo2, which the setup includes, stays under its own license. Starship Troopers and Terran Ascendancy are trademarks of their respective owners. This project is not affiliated with Blue Tongue, Hasbro, Atari or Sony Pictures.

## More reverse engineering projects

| Project | Game | What it is |
|---|---|---|
| [re-evermore](https://github.com/maluramichael/re-evermore) | Secret of Evermore (SNES, 1995) | A new C++ engine that converts your own ROM once and then runs on its own data. |
| [secret-of-evermore-re](https://github.com/maluramichael/secret-of-evermore-re) | Secret of Evermore (SNES, 1995) | Reverse-engineering notes, labels and ROM extraction tools. |
| [re-sacredgold](https://github.com/maluramichael/re-sacredgold) | Sacred Gold (2004) | A from-scratch C++ engine that reads the original game data. |
| [re-gruntz](https://github.com/maluramichael/re-gruntz) | Gruntz (1999) | A from-scratch C++ engine that reads the original game data. |
| [re-silver](https://github.com/maluramichael/re-silver) | Silver (1999) | A from-scratch C++ engine that reads the original game data. |
| [re-nfsu](https://github.com/maluramichael/re-nfsu) | Need for Speed Underground (2003) | A from-scratch C++ engine that reads the original game data. |
| [re-stta](https://github.com/maluramichael/re-stta) | Starship Troopers: Terran Ascendancy (2000) | The game rebuilt function by function into a native executable. |
| [azeroth-survivors-re](https://github.com/maluramichael/azeroth-survivors-re) | World of Warcraft 1.12.1 | A survivors roguelite running on a from-scratch WoW 1.12.1 client engine (Rust + Bevy). |
| [dll-proxy-generator](https://github.com/maluramichael/dll-proxy-generator) | Any Windows game | A tool that creates a proxy DLL sitting between a game and the original DLL. |
