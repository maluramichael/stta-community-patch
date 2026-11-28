STTA Community Patch for Starship Troopers: Terran Ascendancy
=============================================================

The patcher brings an install of version 1.0 (CD) or patch 1.1 up to the official Nvidia patch
(2001-10-29) and adds a custom dinput.dll to the game folder. The DLL fixes:

- missing menu texts (options menu, trooper profile, briefing, loading screen and more)
- the mouse: the game cursor follows the Windows cursor, and the game no longer grabs mouse and
  keyboard exclusively
- the startup crash (exception c0000095) on Windows XP machines that use the TSC as timer and on
  CPUs above 4.29 GHz

The package contains no original game files, only byte deltas. The patcher builds the new files
from the originals on your disk and checks each one by SHA256.


Requirements
------------

- Windows XP SP3 or later
- an unmodified install of 1.0 (CD), patch 1.1 or the Nvidia patch


Install
-------

1. Extract the zip anywhere (the game folder works too).
2. Run sttapatch.exe.
   - If sttapatch.exe sits in the game folder, it patches that folder.
   - Otherwise it asks for the game folder.
   - Or from the command line: sttapatch "C:\Games\Starship Troopers"
3. Press Enter at "Install the community patch?".

On Windows Vista or later with the game in C:\Program Files, run the patcher as administrator.


Uninstall
---------

Run sttapatch.exe again and answer y, or:

    sttapatch /undo "C:\Games\Starship Troopers"

Until then the originals stay in sttafix-backup inside the game folder.


What the patcher changes
------------------------

- StarshipTroopers.exe and D3D.dll: Nvidia patch
- FONTS\Fonts_eng.b2d, FONTS\Fonts_ger.b2d, FONTS\Textures\*.ppm: patch 1.1
  (only on version 1.0, patch 1.1 already has them)
- dinput.dll: new

The DLL writes sttafix.log to the game folder on startup.


Status
------

Tested on Windows 11 with fresh installs of 1.0 and 1.1, and on Windows XP SP3
(Pentium 4, GeForce 7800 GTX) with the Nvidia patch.
The restored menu texts are English only.

Source, analysis and bug reports: https://github.com/maluramichael/stta-community-patch
License: MIT
