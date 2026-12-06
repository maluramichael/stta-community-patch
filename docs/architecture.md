# Architecture

The patch changes no game file by hand. It has two programs and one DLL, all Win32 C without a C runtime, so they run from Windows XP SP3 to Windows 11.

## Parts

| Part | Source | Job |
|---|---|---|
| `dinput.dll` | `src/dinput-proxy/` | loaded by the game in place of the system DLL; patches the executable in memory |
| `sttasetup.exe` (setup and launcher) | `src/patcher/sttasetup.c` | installs the patch, writes the game settings, starts the game, uninstalls |
| `sttapatch.exe` | `src/patcher/sttapatch.c` | the same installation from the command line |

## Layers

```
sttasetup.c            sttapatch.c               dinput.c
(windows, registry)    (console)                 (hooks into the game)
        \                  /                        |
         patchcore.h, delta.h, sha256.h        input_rules.h, cursor_map.h, cpu_speed.h,
         (detect, patch, back up, undo)        locale_fill.h  (pure functions, tested)
                \                                   /
                 dgvconf.h, skipintro.h  (shared by launcher and DLL)
```

Rules that can be decided without a window or a running game live in headers as pure functions. The programs call them and apply the result. `ctest` covers them (`test_sttafix.c`, `test_patcher.c`, `test_patchcore.c`).

## Data flow

1. **Install.** `patchcore.h` identifies the game version by SHA256, applies the byte deltas to build the Nvidia patch files, backs up every file it replaces and records them in `sttafix-backup\files.txt`. The setup adds `dinput.dll`, a copy of itself as `sttalauncher.exe` and, on Windows 8 and later, dgVoodoo2.
2. **Settings.** The launcher writes the registry values the game reads (including its virtualized `HKLM` copy) and the display keys in `dgVoodoo.conf`. "Skip intro movies" is stored under `HKCU\Software\STTACommunityPatch`.
3. **Game start.** The game imports `DirectInputCreateEx` from `dinput.dll`. On load the DLL checks the expected bytes of a known executable (1.1 or Nvidia) and only then patches: menu text lookup, mouse reading, cooperative levels, CPU speed measurement, movie screen. It reads `dgVoodoo.conf` to know where the scaled picture is.
4. **Uninstall.** The same manifest restores the originals.

## Testing

- `pwsh tools/build.ps1` builds, runs `ctest` and checks every import against Windows XP (`tools/check_xp.py`).
- `tools/run-test.ps1` starts the real game in the background (no focus, no sound), drives it through the test input file of the DLL and takes pictures of its window. `STTAFIX_BACKGROUND`, `STTAFIX_DIAG`, `STTAFIX_TEST` and `STTAFIX_TEXT` are the switches of the DLL, described at the top of `dinput.c`.

Details per topic (German): [installer.md](installer.md), [anzeige.md](anzeige.md), [patcher.md](patcher.md), [patches.md](patches.md).
