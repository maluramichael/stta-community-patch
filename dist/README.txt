STTA Community Patch for Starship Troopers: Terran Ascendancy
=============================================================

The setup brings an install of version 1.0 (CD) or patch 1.1 up to the official Nvidia patch
(2001-10-29), adds a custom dinput.dll to the game folder and a launcher for the settings.
The DLL fixes:

- missing menu texts (options menu, trooper profile, briefing, loading screen and more)
- the mouse: the game cursor follows the Windows cursor, and the game no longer grabs mouse and
  keyboard exclusively
- the startup crash (exception c0000095) on Windows XP machines that use the TSC as timer and on
  CPUs above 4.29 GHz

The package contains no original game files, only byte deltas. The setup builds the new files
from the originals on your disk and checks each one by SHA256.


Requirements
------------

- Windows XP SP3 or later
- the game installed as usual: 1.0 (CD), patch 1.1 or the Nvidia patch, unmodified


Install
-------

1. Run sttafix-setup.exe.
2. Check the game folder (the one with StarshipTroopers.exe). If the setup does not find it,
   pick it with "Browse...".
3. Click "Install".

Then start the game with the desktop shortcut "Starship Troopers (Community Patch)" or with
sttalauncher.exe in the game folder. The launcher sets resolution, colour depth, display mode
(window, borderless or full screen), scaling, language and "Skip intro movies". "Play" starts
the game. Alt+Enter switches to full screen and back to the window (or borderless window)
while playing, and the game keeps the choice for the next start.

If the game is in C:\Program Files, Windows asks for administrator rights during install.

Windows 8, 10 and 11: the game itself needs a DirectDraw wrapper to start (without it, it
reports "Reinstall Required"). The setup adds dgVoodoo2 by Dege (dege.fw.hu), unmodified
DDraw.dll and D3DImm.dll plus a dgVoodoo.conf for this game. If the game folder already has
a DDraw.dll, the setup leaves it alone. Uninstalling removes dgVoodoo2 again.

Scaling "Sharp" enlarges the picture by a whole-number factor with black borders, "Smooth"
fills the screen as far as the aspect ratio allows. The mouse stays inside the picture while
the game has the focus (in window mode after the first click) and is free again on Alt+Tab.


Uninstall
---------

Click "Uninstall patch..." in the launcher, or remove "Starship Troopers Community Patch" under
"Apps" or "Programs and Features". All original files come back, and the launcher, the shortcut
and the entry are removed. Until then the originals stay in sttafix-backup inside the game folder.


Command line
------------

    sttafix-setup /install "C:\Games\Starship Troopers" [/noshortcut] [/quiet]
    sttafix-setup /uninstall "C:\Games\Starship Troopers" [/quiet]

The console patcher from version 0.1 is still included (sttapatch.exe with the data folder,
usage: sttapatch [/undo] [game folder]). It does the same without the launcher. Each one
recognises an install made by the other and can remove it.


What the setup changes
----------------------

- StarshipTroopers.exe and D3D.dll: Nvidia patch
- FONTS\Fonts_eng.b2d, FONTS\Fonts_ger.b2d, FONTS\Textures\*.ppm: patch 1.1
  (only on version 1.0, patch 1.1 already has them)
- dinput.dll and sttalauncher.exe: new

The DLL writes sttafix.log to the game folder on startup.


Status
------

Tested on Windows 11 with fresh installs of 1.0 and 1.1, and on Windows XP SP3
(Pentium 4, GeForce 7800 GTX) with the Nvidia patch, including setup, launcher and
uninstall. The restored menu texts are English only.

Source, analysis and bug reports: https://github.com/maluramichael/stta-community-patch
License: Apache License 2.0, see LICENSE.txt and NOTICE.txt.
Please credit Michael Malura (malura.de) when you use this code.
