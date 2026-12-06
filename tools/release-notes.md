**Download `sttafix-setup-0.3.0.exe`**, run it, pick your game folder. You need your own copy of the game (CD or image); this release contains no game files.

New in 0.3.0:

- The setup brings dgVoodoo2 on Windows 8, 10 and 11, so the game starts without further steps.
- The launcher offers window, borderless and full screen, and sharp (whole-number) or smooth scaling.
- The cursor matches the scaled picture, the mouse stays inside it while the game has the focus, and Alt+Enter is remembered.
- The game is DPI aware, so it is no longer enlarged or blurred by Windows display scaling.
- Intro movies are skipped by default, and `-skipintro` does the same for one start. A click now ends a running movie, like Esc and Space. The click is untested: the movies need the Indeo 5 codec, which current Windows does not ship.
- Setup and launcher have their own icon.

Checked on Windows 11 with a fresh 1.1 install: setup, new campaign into the first mission, uninstall restores the original files. `sttafix-0.3.0.zip` contains the command line patcher.
