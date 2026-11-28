# Testaufbau auf dem Testrechner (Windows 11) (Stand 28.11.2026)

Testrechner: Windows 11, AMD Ryzen 9 5950X, NVIDIA GeForce RTX 3090. Das Spiel läuft hier ohne Installer, aus den CD-Dateien zusammengesetzt, mit dgVoodoo2 im Fenster.

## Installation ohne Setup

1. ISO mounten (Windows-Mount reicht): `Mount-DiskImage work\src\troopers.iso`. Das Laufwerk heißt `Troopers` und ist ein CD-ROM-Laufwerk. Genau das prüft die Exe (`0x4012b0`: `GetDriveTypeA == DRIVE_CDROM` und Volume-Label `Troopers`).
2. Spielordner bauen: die Datenordner der CD (`common export fmv fonts game hud interface locale missions platoons sound sprites units`) kopieren, darüber die Gruppe `Program Files` aus den InstallShield-Cabs (`unshield -d out x data1.cab`, siehe [dateien.md](dateien.md)). Schreibschutz entfernen (`attrib -r /s /d`), die CD-Dateien sind schreibgeschützt.
3. Patch-Dateien darüber kopieren (Exe, D3D.dll, FONTS).
4. Für den Fenstermodus `DDraw.dll` und `D3DImm.dll` aus `dgVoodoo2_87_6.zip\MS\x86` dazulegen, in `dgVoodoo.conf` `FullScreenMode = false`, `dgVoodooWatermark = false`, `FPSLimit = 60`.
5. Registry-Werte setzen: `pwsh tools/set-registry.ps1 -FullScreen 0` (siehe unten).

Ordner auf dem Testrechner (Windows 11): `<Testordner>\{base10, v11, nvidia, v11-dgv, nvidia-dgv}`.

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
- `tools/run-test.ps1 -Dir ... -Name ... -Shots '8,15' -GameArgs 'debuglog nomovies'`: startet, bestätigt Dialoge des Spiels per `WM_KEYDOWN VK_RETURN` an das Dialogfenster (keine Tasten ans Vordergrundfenster), macht Screenshots nur vom Spielfenster (`PrintWindow`), beendet das Spiel. Screenshots landen in `~/.claude/screenshots/stta-community-patch/`.
- `tools/shot.ps1 -Name ...`: Screenshot des laufenden Spielfensters.
- Frida (über REA): `instrument_with_frida` im Spawn-Modus. Frida startet den Prozess im eigenen Arbeitsverzeichnis, das Skript muss zuerst `SetCurrentDirectoryA(<Spielordner>)` aufrufen. Unter dgVoodoo wird die D3D.dll verschoben geladen (bei `0x1340000` statt `0x10000000`), Hooks relativ zur Ladeadresse setzen.
- Absturzdetails: Windows-Ereignisprotokoll, Anwendung, Ereignis 1000 (Modul und Offset).

## Ergebnisse 28.11.2026

| Frage | Ergebnis |
|---|---|
| Startet 1.1? | Ja, mit dgVoodoo2 im Fenster bis ins Hauptmenü ("Ver: 1.1"), nach den Korrekturen oben. Nativ ohne dgVoodoo nicht weiter getestet: Das Spiel geht dann in exklusives Vollbild und blockiert den Desktop, während der Auftraggeber an Testrechner arbeitet. |
| Startet Nvidia? | Ja, ebenso bis ins Hauptmenü. Bilder: [1.1](bilder/win11-v11-dgvoodoo-hauptmenue.png), [Nvidia](bilder/win11-nvidia-dgvoodoo-hauptmenue.png). |
| Divisionsüberlauf c0000095? | Nein. QPC-Frequenz auf dem Testrechner (Windows 11) ist 10.000.000 Hz (Windows 10/11 Standard), das Spiel misst "CPU Speed=3393MHZ" und läuft weiter. Der Fehler tritt nur auf, wenn QPC den TSC-Takt liefert (XP auf dem XP-Testrechner ohne `/usepmtimer`). |
| Absturz im Menü mit 1.1? | Hauptmenü ohne Absturz. Untermenüs nicht erreicht (siehe Maus). |
| Fehlende Texte mit Nvidia? | Noch nicht im Bild belegt, Untermenüs nicht erreicht. |

## Maus: das eigentliche Hindernis

- Das Spiel liest die Maus per DirectInput als Rohbewegung und baut daraus einen eigenen Cursor (Nvidia `0x532e30`, Felder `0xa3`/`0xa4` der BTINPUT-Gerätestruktur, Bereich `0xab`..`0xae`). Ist in Windows "Zeigerbeschleunigung" an, vervielfacht es die Deltas zusätzlich mit 2 oder 4. Auf einer heutigen Maus mit hoher DPI bewegt 1 Pixel den Spielcursor um Hunderte Pixel. Unbedienbar.
- Im exklusiven Modus (Standard) holt es sich Maus und Tastatur komplett. Im Fenster ließ es sich nur über den Task-Manager beenden.
- Mit `nonexclusive` setzt das Spiel den Windows-Cursor selbst immer wieder in die Fenstermitte (`SetCursorPos` in `0x533660`) und kapert so die Maus auch außerhalb des Fensters.
- Prototyp eines Fixes: `tools/frida/mouse-absolute.js` setzt nach jedem Lesen den Spielcursor auf die Position des Windows-Cursors im Fenster und kann für Tests Position und Klick aus `work/mouse-control.txt` übernehmen. Erster Versuch: Die Steuerung kommt an (Cursor bewegt sich, Klick wird ausgelöst), aber das Leeren der Steuerdatei per Frida `File.writeAllText` hat nicht funktioniert, der Klick wurde wiederholt. Für einen brauchbaren Test muss zusätzlich `SetCursorPos` in `0x533660` stillgelegt werden.

Für den Community-Patch heißt das: Ohne Maus-Fix (absoluter Cursor, kein `SetCursorPos`, nicht exklusiv) ist das Spiel auf heutigen Rechnern im Fenster kaum spielbar. Der Fix gehört in die Proxy-DLL.
