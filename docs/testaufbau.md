# Testaufbau auf dem Testrechner (Windows 11) (Stand 28.11.2026)

Testrechner: Windows 11, AMD Ryzen 9 5950X, NVIDIA GeForce RTX 3090. Das Spiel läuft hier ohne Installer, aus den CD-Dateien zusammengesetzt, mit dgVoodoo2 im Fenster.

## Installation ohne Setup

1. ISO mounten (Windows-Mount reicht): `Mount-DiskImage work\src\troopers.iso`. Das Laufwerk heißt `Troopers` und ist ein CD-ROM-Laufwerk. Genau das prüft die Exe (`0x4012b0`: `GetDriveTypeA == DRIVE_CDROM` und Volume-Label `Troopers`).
2. Spielordner bauen: die Datenordner der CD (`common export fmv fonts game hud interface locale missions platoons sound sprites units`) kopieren, darüber die Gruppe `Program Files` aus den InstallShield-Cabs (`unshield -d out x data1.cab`, siehe [dateien.md](dateien.md)). Schreibschutz entfernen (`attrib -r /s /d`), die CD-Dateien sind schreibgeschützt.
3. Patch-Dateien darüber kopieren (Exe, D3D.dll, FONTS).
4. Für den Fenstermodus `DDraw.dll` und `D3DImm.dll` aus `dgVoodoo2_87_6.zip\MS\x86` dazulegen, in `dgVoodoo.conf` `FullScreenMode = false`, `dgVoodooWatermark = false`, `FPSLimit = 60`.
5. Registry-Werte setzen: `pwsh tools/set-registry.ps1 -FullScreen 0` (siehe unten).

Ordner auf dem Testrechner (Windows 11): `<Testordner>\{base10, v11, nvidia, v11-dgv, nvidia-dgv}`, dazu `fresh10` und `fresh11` als unveränderte Installationen für den Patcher-Test ([patcher.md](patcher.md)). Beim Kopieren von der eingebundenen ISO `robocopy /R:0 /W:0` nehmen: Mit den Standard-Wiederholungen hing robocopy einmal nach 1 MB über zehn Minuten (Ursache nicht geklärt), mit `/R:0 /W:0` lief es ohne Fehler durch.

**Wichtig: kein Punkt im Ordnernamen.** Das Spiel setzt sein Arbeitsverzeichnis selbst (`0x532c20` in 1.1): `_fullpath`, `_splitpath`, `_makepath`. Bei einem Ordner wie `v1.1-dgv` hält `_splitpath` den Teil `.1-dgv` für eine Dateiendung und wirft den Ordnernamen weg. Das Spiel landet im übergeordneten Ordner, findet `Locale/LocaleData.eng` nicht und bricht ab ("abnormal program termination" nach "[LOCALE]: Can't open locale file!!"). Ein Installationspfad mit Punkt im letzten Ordner bricht das Spiel also auch beim Spieler. Kandidat für den Patch.

## Registry

STTA ist ein 32-Bit-Programm ohne Manifest. Windows virtualisiert seine Schreibzugriffe auf `HKLM\Software` nach `HKCU\Software\Classes\VirtualStore\MACHINE\SOFTWARE\WOW6432Node`, und dort liest es auch zuerst. Adminrechte braucht man deshalb nicht. `tools/set-registry.ps1` schreibt:

| Schlüssel unter `...\BTS\` | Wert | Bedeutung |
|---|---|---|
| `SPPD\v1.00.000\Display\General` | `Driver` (String) = `{5D81DC88-A7D2-4BFE-AF63-9CA4C08B4BEE}` | Treiberwahl, GUID aus dem Export `SPPD_GUID` der D3D.dll (in allen drei Ständen gleich). Fehlt sie, will die Exe `Setup.exe` starten. Das scheitert, weil Windows Programme namens "setup" nur mit Adminrechten startet, und es kommt "Reinstall Required". |
| `SPPD\v1.00.000\Display\{5D81...}\Preferences` | DWORD `Full Screen`, `Width`, `Height`, `BPP`, `TBPP`, `Z Depth`, `Palette`, `AutoMipMap` | gelesen von `0x10005cc0` (D3D.dll 1.1), geschrieben vom Konfigurationsdialog `0x100059d0` |
| dito | `DirectDraw` (String) = `{246C510F-1813-11D3-A1CE-000001219738}` | DirectDraw-Gerät. Für die primäre Anzeige nutzt die D3D.dll diese eigene Platzhalter-GUID (`0x10026ef0`), nicht GUID_NULL. Mit falscher GUID scheitert die Initialisierung still und die DLL stürzt danach beim Aufräumen ab (`0x10007560`, Zugriffsverletzung). |
| dito | `D3D Driver` (String) = `{84E63DE0-46AA-11CF-816F-0000C020156E}` | `IID_IDirect3DHALDevice` |
| `Locale` | `CurrentLocale` (String) | optional, `eng`/`ger`/`spa`/`fre`, ohne Wert Englisch |
| `InstallOptions` | DWORD `CDTexture`, `CDVideo`, `CDSound`, `CDMusic` | 1 = diese Daten von CD laden. Ohne Wert alles aus dem Spielordner. |

## Starten und beobachten

- Startschalter (aus dem Code, Nvidia `0x401b10`): `debuglog` (Log-Meldungen zusätzlich als MessageBox "Debug Message"), `nomovies` (Intro überspringen), `nonexclusive` (DirectInput nicht exklusiv, Flags `0xA` statt `5`), `ConfigTest`.
- Log: `btlog.log` im Spielordner, ab 1.1 immer.
- `tools/run-test.ps1 -Dir ... -Name ... -Shots '8,15'`: startet im Hintergrund (ohne Fokus, `sound 0`, `nomovies`), bestätigt Dialoge des Spiels per `WM_KEYDOWN VK_RETURN` an das Dialogfenster (keine Tasten ans Vordergrundfenster), macht Screenshots nur vom Spielfenster (`PrintWindow`), beendet das Spiel und meldet, wie oft das Spiel in den Stichproben vorn war. Der Registry-Zweig des Spiels wird gesichert und zurückgespielt. `-Clicks '10:474,446,klick'` bedient das Spiel über den Testkanal, `-KeepRunning` lässt es laufen.
- `tools/game-input.ps1 -ProcessId ... -Click '556,447' -Name ...`: ein Klick ins laufende Spiel mit Screenshot danach.
- `tools/shot.ps1 -ProcessId ... -Name ...`: Screenshot des Fensters dieses Prozesses.
- `tools/shot-launcher.ps1 -Exe ...\sttalauncher.exe -Name ...`: Launcher oder Setup im Hintergrund aufnehmen.
- Frida (über REA): `instrument_with_frida` im Spawn-Modus. Frida startet den Prozess im eigenen Arbeitsverzeichnis, das Skript muss zuerst `SetCurrentDirectoryA(<Spielordner>)` aufrufen. Unter dgVoodoo wird die D3D.dll verschoben geladen (bei `0x1340000` statt `0x10000000`), Hooks relativ zur Ladeadresse setzen.
- Absturzdetails: Windows-Ereignisprotokoll, Anwendung, Ereignis 1000 (Modul und Offset).

## Ergebnisse 28.11.2026

| Frage | Ergebnis |
|---|---|
| Startet 1.1? | Ja, mit dgVoodoo2 im Fenster bis ins Hauptmenü ("Ver: 1.1"), nach den Korrekturen oben. [Bild](bilder/win11-v11-dgvoodoo-hauptmenue.png) |
| Startet Nvidia? | Ja, ebenso. [Bild](bilder/win11-nvidia-dgvoodoo-hauptmenue.png) |
| Nativ ohne dgVoodoo? | Nein, unter Windows 11 scheitert die D3D-Initialisierung: Die D3D.dll findet den eingestellten Anzeigemodus nicht in der Liste, die DirectDraw meldet (`0x10004b30` vergleicht Breite, Höhe, Farbtiefe; getestet 1024x768x32 und 640x480x32). Folge: "Reinstall Required". |
| Divisionsüberlauf c0000095? | Nein. QPC-Frequenz auf dem Testrechner (Windows 11) ist 10.000.000 Hz (Windows 10/11 Standard), das Spiel misst "CPU Speed=3393MHZ" und läuft weiter. Der Fehler tritt nur auf, wenn QPC den TSC-Takt liefert (XP auf dem XP-Testrechner ohne `/usepmtimer`). |
| Absturz im Menü mit 1.1? | auf dem Testrechner (Windows 11) nicht nachstellbar: Mit dgVoodoo laufen Hauptmenü und Optionsmenü ohne Absturz, nativ startet die D3D-Ausgabe gar nicht (siehe oben). Der Absturz in `SPPD_RenderFVFPolygonPhysical` hängt am alten Treiber unter XP (XP-Testrechner, GeForce 7800 GTX). |
| Fehlende Texte? | **Ja, mit 1.1 und mit Nvidia**, im Optionsmenü fehlen alle Beschriftungen: [Nvidia](bilder/nvidia-optionen-ohne-text.png), [1.1](bilder/v11-optionen-ohne-text.png). |
| Ursache bestätigt? | **Ja.** Gegenprobe: `localedata.eng` um `line1002=#1002` bis `line1103=#1103` ergänzt. Im Optionsmenü erscheinen genau an den leeren Stellen diese Nummern ([Bild](bilder/nvidia-optionen-platzhalter-zeilen.png)): Überschriften `1008` (Grafik) und `1016` (Sound), Einstellungen `#1009`, `#1010`, `#1012` bis `#1015`, `#1017`, `#1020`, `#1021` bis `#1023`, Werte `#1011`, `#1018`, `#1025`, `#1026`. |

## Maus-Fix (Proxy-DLL)

Das Spiel war im Fenster unbedienbar:

- Es liest die Maus per DirectInput als Rohbewegung und baut daraus einen eigenen Cursor (Nvidia `0x532e30`, Felder `0xa3`/`0xa4` der BTINPUT-Gerätestruktur, Bereich `0xab`..`0xae`). Ist in Windows "Zeigerbeschleunigung" an, vervielfacht es die Deltas zusätzlich mit 2 oder 4. Auf einer heutigen Maus mit hoher DPI bewegt 1 Pixel den Spielcursor um Hunderte Pixel.
- Im exklusiven Modus (Standard) holt es sich Maus und Tastatur komplett.
- Mit `nonexclusive` setzt es den Windows-Cursor ständig in die Fenstermitte (`SetCursorPos` in `0x533660`).

Fix: `src/dinput-proxy` baut eine `dinput.dll` für den Spielordner. Die Exe importiert aus `DINPUT.dll` nur `DirectInputCreateEx`, die Proxy-DLL reicht das an die System-DLL weiter und patcht beim Laden im Speicher (nur wenn alle erwarteten Bytes stimmen, sonst nichts):

| Stelle | Nvidia | 1.1 | Änderung |
|---|---|---|---|
| Aufruf der Maus-Leseroutine | `0x533664` → `0x532e30` | `0x535324` → `0x533980` | Umleitung auf eine Hülle, die danach den Spielcursor auf die Windows-Cursorposition im Fenster setzt |
| Import `user32!SetCursorPos` | `0x55c218` | `0x55c228` | Attrappe, die nichts tut |
| Maus `SetCooperativeLevel` | `0x53326d` (5), `0x533286` (0xA) | `0x533d9d`, `0x533db6` | 6 = nicht exklusiv, nur im Vordergrund |
| Tastatur `SetCooperativeLevel` | `0x533403` (0x15) | `0x533f33` | 0x16 = nicht exklusiv, Vordergrund, ohne Windows-Taste |

Geprüft am 28.11.2026 auf dem Testrechner (Windows 11): Die DLL erkennt beide Exes (`sttafix.log`), das Spiel kapert Maus und Cursor nicht mehr, und per Frida gelesen folgt der Spielcursor dem Windows-Cursor (Windows-Cursor bei x=276 im 656 Pixel breiten Fenster, Spielcursor bei 269 von 640). Test der Abbildung: `ctest --test-dir build/dinput -C Release`.

Für automatische Tests ohne echte Maus: Mit `STTAFIX_TEST=1` übernimmt die DLL Cursor und Klick aus `sttafix-input.txt` im Spielordner (`x y` oder `x y klick`, Spielkoordinaten 640x480). `tools/run-test.ps1 -TestInput` setzt die Variable. So entstanden die Bilder oben.

Offen: Das Spielfenster holt sich beim Start den Vordergrund, obwohl es mit `SW_SHOWNOACTIVATE` gestartet wird (dgVoodoo oder das Spiel aktivieren es selbst).
