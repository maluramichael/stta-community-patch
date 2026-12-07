# Patcher: alle Fixes in einem Paket (Stand 28.11.2026)

`sttapatch.exe` bringt eine unveränderte Installation von 1.0 (CD) oder Patch 1.1 auf den Stand des Nvidia-Patches und legt die Proxy-`dinput.dll` (Maus, Menütexte, Zeitmessung) in den Spielordner. Bei einer Installation mit Nvidia-Patch kommt nur die DLL dazu. Anleitung für Spieler: [`dist/LIESMICH.txt`](../dist/LIESMICH.txt), [`dist/README.txt`](../dist/README.txt). Seit 30.11.2026 gibt es dazu ein Setup mit Launcher, das denselben Kern nutzt (`src/patcher/patchcore.h`): [installer.md](installer.md).

## Paket

```
sttapatch.exe
data/dinput.dll
data/10-*.dlt     Deltas 1.0 -> Nvidia-Stand (6 Dateien)
data/11-*.dlt     Deltas 1.1 -> Nvidia-Stand (Exe, D3D.dll)
LIESMICH.txt, README.txt
LICENSE.txt, NOTICE.txt   Apache-2.0 und Nennung von Michael Malura
```

Als Zip 242 KB. Keine Original-Spieldatei liegt im Paket. Die Deltas folgen dem bsdiff-Verfahren: Der Patcher addiert Bytes auf die Originaldatei und kopiert neue Abschnitte. Bei Exe und D3D.dll ist das ein echtes Delta (1.1 -> Nvidia komprimiert rund 74 KB statt 1,8 MB). Bei den Font-Dateien ähneln sich Quelle und Ziel kaum, dort trägt das Delta fast den ganzen Inhalt, ist ohne die 1.0-Originaldatei aber nicht nutzbar.

| Ziel | aus 1.0 | aus 1.1 |
|---|---|---|
| `StarshipTroopers.exe` (Nvidia) | `StarshipTroopers.exe` | `StarshipTroopers.exe` |
| `D3D.dll` (Nvidia) | `D3D.dll` | `D3D.dll` |
| `FONTS\Fonts_eng.b2d`, `FONTS\Fonts_ger.b2d` (1.1) | `fonts\font.b2d` (1.0 kennt die Dateien nicht) | schon vorhanden |
| `FONTS\Textures\font.ppm`, `verdana.ppm` (1.1) | gleichnamige 1.0-Datei | schon vorhanden |
| `FONTS\Textures\fonts.ppm` | in allen Fassungen gleich | |

`FONTS` und `fonts` sind unter Windows derselbe Ordner. Patch 1.1 überschreibt also zwei Texturen der CD und legt zwei Schriftdateien dazu.

## Ablauf

1. Fassung über SHA256 von `StarshipTroopers.exe` erkennen, `D3D.dll` muss zur selben Fassung gehören (gemischte Stände lehnt der Patcher ab, siehe [patches.md](patches.md): Exe und DLL teilen eine Struktur).
2. Alle Zieldateien im Speicher erzeugen: Quelldatei per SHA256 prüfen, Delta anwenden, Ergebnis per SHA256 prüfen. Dateien, die schon im Zielstand sind, überspringen.
3. Erst wenn alles stimmt: Originale nach `sttafix-backup\` kopieren und `sttafix-backup\files.txt` schreiben (`B <pfad>` gesichert, `N <pfad>` neu angelegt).
4. Dateien über eine `.new`-Zwischendatei und `MoveFileEx` ersetzen, Schreibschutz vorher entfernen.

`sttapatch /undo` kopiert die `B`-Dateien zurück, löscht die `N`-Dateien, die Sicherung und `sttafix.log`. Schlägt dabei etwas fehl, bleibt die Sicherung liegen. Ist `sttafix-backup\files.txt` vorhanden, installiert der Patcher nicht noch einmal (interaktiv fragt er, ob er den Patch entfernen soll).

Ohne Argumente (Doppelklick) nimmt der Patcher seinen eigenen Ordner, wenn dort `StarshipTroopers.exe` liegt, sonst fragt er per Ordnerdialog. Er fragt vor dem Schreiben nach und wartet am Ende auf Enter. Mit Argumenten (`sttapatch [/undo] [ordner]`) läuft er ohne Rückfragen.

Die Hashes stehen in `src/patcher/patch_table.h`, erzeugt von `tools/make_patch.py` zusammen mit den Deltas. Das Skript prüft jedes Delta mit einer eigenen Python-Umsetzung gegen, bevor es geschrieben wird.

## Windows XP

Die Karte verlangt XP SP3 ohne neue VC-Laufzeit. VS 2022 (Toolset v143) ist installiert, `v141_xp` nicht. Statt das abgekündigte Toolset nachzuinstallieren, kommen DLL und Patcher ohne C-Laufzeit aus:

- eigener Einsprungpunkt (`/ENTRY:DllMain` bzw. `entry`), der Start der statischen CRT entfällt. Die CRT von v143 importiert Vista-Funktionen (`FlsAlloc`, `InitializeCriticalSectionEx`), damit würde der XP-Lader die Datei ablehnen.
- Dateien, Text und Speicher nur über Win32 (`CreateFile`, `wvsprintf`, `lstrcpy`, `HeapAlloc`). `libcmt` liefert nur noch Hilfsroutinen ohne Importe (64-Bit-Division in `cpu_speed.h`).
- `/SUBSYSTEM:...,5.01`, `/arch:IA32` (kein SSE2), `/GS-`.

`tools/check_xp.py` prüft nach jedem Build Subsystem- und OS-Version (höchstens 5.1) und gleicht alle Importe mit einer Liste ab, deren Funktionen es laut Microsoft-Doku seit Windows 2000 oder XP gibt. Ergebnis: `dinput.dll` importiert 24 Funktionen aus kernel32 und 4 aus user32, `sttapatch.exe` zusätzlich shell32 (Ordnerdialog, Kommandozeile) und ole32.

Die Prüfung belegt nur, dass der Lader keine fehlende Funktion findet. Der Lauf auf echtem XP ist unten beschrieben (XP-Testrechner).

## Test auf dem Testrechner (Windows 11) (Windows 11)

Frische Installationen nach [testaufbau.md](testaufbau.md): `<Testordner>\fresh10` (CD-Daten plus Gruppe "Program Files", Exe `b4edfd88…`) und `<Testordner>\fresh11` (dazu Patch 1.1, Exe `9681f204…`). Vor dem Patchen SHA256 aller Dateien festgehalten (7583 bzw. 7585 Dateien).

| Schritt | 1.0 | 1.1 |
|---|---|---|
| `sttapatch <ordner>` | 6 Dateien plus `dinput.dll`, Rückgabe 0 | Exe, D3D.dll, `dinput.dll`, Rückgabe 0 |
| Ergebnis gegen die Original-Patchdateien | alle 8 Dateien byte-gleich mit Nvidia-Patch bzw. Patch 1.1 | ebenso |
| zweiter Aufruf | | bricht ab: "already installed", Rückgabe 1 |
| Spiel starten (dgVoodoo2 im Fenster, Test-Modus der DLL) | `sttafix.log`: Nvidia-Patch erkannt, Zeitmessung ersetzt, Texte ergänzt. Optionsmenü mit allen Texten ([Bild](bilder/patcher-fresh10-optionen.png)) | ebenso ([Bild](bilder/patcher-fresh11-optionen.png)) |
| `sttapatch /undo <ordner>` | Rückgabe 0, alle 7583 Originaldateien byte-gleich, Sicherung entfernt | ebenso (7585) |
| zweites `/undo` | | "not installed", Rückgabe 2 |

Übrig bleiben nach dem Rückgängigmachen nur Dateien, die das Spiel beim Start selbst anlegt (`btlog.log`, Textur-Cache `*\tcache\*.txf`).

Zusätzlich mit 1.0: schreibgeschützte `StarshipTroopers.exe` (wie bei Kopien von der CD) wird ersetzt und von `/undo` samt Schreibschutz zurückgeholt, die Sicherung verschwindet trotzdem vollständig. Ein Spielordner mit über 260 Zeichen wird abgelehnt (Rückgabe 2).

Zusätzlich mit 1.1: Paket in den Spielordner entpackt und `sttapatch.exe` ohne Argumente gestartet (Eingabe umgeleitet, also Standardantworten). Eine fremde `dinput.dll` im Spielordner wird gesichert (`B dinput.dll`) und von `/undo` zurückgeholt.

Nicht getestet: Ordnerdialog und Rückfragen an einer echten Konsole, Spielordner unter `C:\Program Files` (Dateivirtualisierung, im LIESMICH steht: als Administrator starten).

## Test auf dem XP-Testrechner (echtes Windows XP)

XP-Testrechner: Windows XP SP3, Pentium 4 3,2 GHz, 2 GB RAM, GeForce 7800 GTX, `boot.ini` mit `/usepmtimer`. Spiel in `C:\Games\Starship Troopers\stta`, schon auf Nvidia-Stand (MD5 von Exe und D3D.dll wie im Nvidia-Patch). Bedient per xpctl, gestartet über den üblichen Starter (`launch.vbs`, hängt `troopers.iso` ein).

1. Spielordner vorher kopiert: `stta-sicherung-20261128` (7803 Dateien, 430,8 MB, MD5 geprüft).
2. Release `sttafix-0.1.0.zip` nach `C:\xpctl\sttafix`, `sttapatch.exe "C:\Games\Starship Troopers\stta"`: "Found: Starship Troopers Nvidia patch", schreibt nur `dinput.dll`, Rückgabe 0. Patcher und DLL laden also unter XP.
3. `sttafix.log`: Nvidia-Patch erkannt, Zeitmessung ersetzt, Maus-Fix und Texte aktiv. Gemessen: QPC 3.579.545 Hz (PM-Timer wegen `/usepmtimer`), CPU-Takt 3.214.465.965 Hz.
4. Im Spiel (Vollbild, ohne dgVoodoo): Hauptmenü, Optionsmenü mit allen Texten ([Bild](bilder/xp-optionen.png)), Trainingsauswahl, Briefing, Dropbay mit "Mission Briefing", "Strike Team", "Required Items", "Auto Select" ([Bild](bilder/xp-dropbay.png)), Trainingsmission "Physical Fitness" in 1280x1024, über eine Minute ohne Absturz ([Bild](bilder/xp-mission.png)). Klicks per xpctl trafen die Schaltflächen genau (Maus-Fix).
5. Spiel per xpctl beendet. Der Patch bleibt auf dem XP-Testrechner installiert.

6. Danach `/usepmtimer` aus `boot.ini` entfernt und neu gestartet: QPC jetzt 3,21 GHz (der Absturzfall), das Spiel startet mit der DLL ohne Absturz bis in die Menüs ([fix-zeitmessung.md](fix-zeitmessung.md)).

Nicht geprüft auf dem XP-Testrechner: Einheitenbeschreibung (Tooltip erschien weder bei Hover noch bei Rechtsklick im Dropbay, auf dem Testrechner (Windows 11) bestätigt).

## Bauen

```
pwsh tools/build.ps1 -Version 0.1
```

Erzeugt die Deltas (braucht die Spieldateien, Standardpfade `<Testordner>\base10`, `work\v1.1`, `work\nvidia`), baut mit CMake (`src/CMakeLists.txt`), lässt `ctest` und `tools/check_xp.py` laufen und schreibt `build/sttafix-<version>.zip`. Ohne Spieldateien entstehen nur die Binaries.
