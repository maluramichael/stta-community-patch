# Setup und Launcher (Stand 30.11.2026)

Ziel (Kanboard #3244, Vorgabe aus #3243): Der Spieler installiert das Spiel ganz normal von CD, startet danach unser Setup, das den Patch darüberlegt und die Originale sichert. Gespielt wird über einen Launcher mit Einstellungen. Deinstallieren holt alle Originaldateien zurück.

| Setup | Launcher |
|---|---|
| ![Setup](bilder/setup-ordner-gefunden.png) | ![Launcher](bilder/launcher.png) |

## Technik: eigenes Win32-Programm statt Inno Setup oder NSIS

- **Windows XP SP3 ist Ziel** (XP-Testrechner). Inno Setup 6 erzeugt nach meinem Stand Setups erst ab Vista (nicht verifiziert), dafür bräuchte es das alte Inno 5.6. NSIS liefe unter XP, wäre aber ein zweites Werkzeug neben CMake.
- Den Launcher müssen wir sowieso selbst schreiben, die Patch-Logik (Fassung erkennen, Deltas, Sicherung, Manifest) gibt es schon in C. Ein eigenes Setup nutzt sie direkt, statt `sttapatch.exe` aus einem fremden Installer heraus aufzurufen.
- Gleiche Bauweise wie `dinput.dll` und `sttapatch.exe`: ohne C-Laufzeit, Subsystem 5.01, `tools/check_xp.py` prüft jeden Import.

## Aufbau

Eine Exe, `sttasetup.exe` (im Paket `sttafix-setup.exe`), ist Setup und Launcher zugleich:

- Liegt sie in einem Spielordner, in dem der Patch installiert ist (`sttafix-backup\files.txt`), zeigt sie den Launcher. Sonst das Setup.
- Das Setup kopiert sich selbst als `sttalauncher.exe` in den Spielordner. Die Datei steht im Manifest als neu angelegt (`N`), die Deinstallation entfernt sie also wie `dinput.dll`.
- Die Deltas und `dinput.dll` stecken als RCDATA-Ressourcen in der Exe (4,6 MB unkomprimiert, im Zip rund 250 KB). CMake erzeugt dafür `payload.h` (Name zu Ressourcen-ID) und `payload-<config>.rc` aus `STTAFIX_DATA_DIR`.

| Datei | Inhalt |
|---|---|
| `src/patcher/patchcore.h` | gemeinsamer Kern: Fassung erkennen, Dateien im Speicher erzeugen und prüfen, sichern, ersetzen, zurückholen. Genutzt von `sttapatch.c` und `sttasetup.c` |
| `src/patcher/sttasetup.c` | Setup, Launcher, Deinstallation, Registry |
| `src/patcher/sttasetup.rc`, `sttasetup_ids.h` | die beiden Dialoge |
| `src/patcher/sttasetup.manifest` | `asInvoker`, Common Controls 6, `dpiAware` |
| `src/patcher/test_patchcore.c` | Test: ein Spielordner mit Manifest im Format von 0.1.0 wird zurückgesetzt |

### Setup

1. Spielordner suchen: eigener Ordner, dann `HKLM\...\App Paths\StarshipTroopers.exe`, dann Uninstall-Einträge mit "Starship Troopers" im Namen, dann `%ProgramFiles%\Hasbro Interactive\Starship Troopers` und `%ProgramFiles%\Starship Troopers`. auf dem XP-Testrechner (Installation mit dem Original-Installer) fand das Setup den Spielordner so von selbst. Welcher der Wege gegriffen hat, ist nicht einzeln geprüft. Der Original-Installer schreibt außerdem `HKLM\SOFTWARE\BTS\InstallOptions\TargetDir`, falls einmal ein weiterer Weg nötig ist. Findet sich nichts, wählt der Spieler den Ordner per "Browse...".
2. Beim Ändern des Ordners erkennt das Setup die Fassung (SHA256 von Exe und D3D.dll) und zeigt sie an. Warnung, wenn der letzte Ordnername einen Punkt enthält (das Spiel startet dort nicht, siehe [testaufbau.md](testaufbau.md)).
3. "Install": wie `sttapatch`. Ab Windows 8 kommt dgVoodoo2 dazu, wenn noch keine `DDraw.dll` im Spielordner liegt: `DDraw.dll` und `D3DImm.dll` unverändert aus 2.87.6, dazu `dist/dgVoodoo.conf`. Die Lizenz erlaubt das (ReadmeGeneral, Abschnitt 1: einzelne, unveränderte Dateien mit einem Spiel oder Mod), der Auftraggeber hat es am 05.12.2026 so entschieden. Außerdem `sttalauncher.exe`, immer `sttafix-LICENSE.txt` und `sttafix-NOTICE.txt` (Apache-2.0 verlangt beide bei jeder Weitergabe, das Setup bettet sie ein; im Manifest als neu angelegt, die Deinstallation entfernt sie), Eintrag unter `HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\STTACommunityPatch` (Anzeige unter "Apps") und auf Wunsch die Desktop-Verknüpfung "Starship Troopers (Community Patch)". Ist der Patch schon installiert, heißt der Knopf "Reinstall": erst zurücksetzen, dann neu installieren (so kommt auch eine neuere Version über eine ältere).

### Launcher

| Einstellung | Wo |
|---|---|
| Auflösung (Liste aus `EnumDisplaySettings`, ab 640x480), Farbtiefe 16/32 | `BTS\SPPD\v1.00.000\Display\{5D81...}\Preferences`: `Width`, `Height`, `BPP`, `TBPP` |
| Anzeige Window/Borderless/Full screen, Skalierung Sharp/Smooth | `Full Screen` (ebenda) und, mit dgVoodoo im Spielordner, `dgVoodoo.conf`, siehe [anzeige.md](anzeige.md) |
| Sprache (nur Sprachen, deren `locale\localedata.<xxx>` Text enthält) | `BTS\Locale\CurrentLocale` |
| Intro überspringen, Vorgabe an | Startschalter `nomovies`, gemerkt in `HKCU\Software\STTACommunityPatch\SkipIntro` (fehlt der Wert, gilt an) |

**Intro-Filme (0.3.0, Kanboard #3427):** `sttalauncher.exe -skipintro` überspringt sie bei diesem Start, ohne die Einstellung zu ändern. Dasselbe kann das Spiel selbst (`StarshipTroopers.exe -skipintro`, die DLL setzt den Schalter an die Stelle von `nomovies`). Der neue Wert `SkipIntro` ersetzt `NoMovies`: Der Launcher von 0.2.0 hat `NoMovies = 0` bei jedem Speichern geschrieben, so wäre die Vorgabe "an" nie angekommen. Esc und Leertaste brechen einen Film im Original ab (`0x52d1a0`), die DLL ergänzt den Klick. Einen Original-Modus hat der Patch nicht. Die Filme sind Indeo 5: Windows 10/11 bringt den Codec nicht mit, dort zeigt das Spiel gleich das Menü. **Ungeprüft:** der Klick-Abbruch in einem laufenden Film (kein Rechner mit Codec zur Hand).

Die englische CD bringt `localedata.ger`, `.fre` und `.spa` als leere Vorlagen mit (1002 Zeilen `lineN=` ohne Text, `localedata.eng` hat 692 Zeilen mit Text). Mit einer davon hätte das Spiel keine Menütexte, deshalb bietet der Launcher sie nicht an. Bei nur einer Sprache ist die Auswahl gesperrt. Stand `CurrentLocale` vorher auf einer leeren Sprache, schreibt der Launcher beim Speichern `eng`.

Fehlen `Driver`, `DirectDraw`, `D3D Driver`, `Z Depth`, `Palette`, `AutoMipMap`, legt der Launcher sie mit den Werten aus [testaufbau.md](testaufbau.md) an. Damit entfällt "Reinstall Required", wenn das Konfigurationsprogramm des Spiels nie lief. Vorhandene Werte bleiben unverändert.

**Wohin schreiben:** Das Spiel ist 32 Bit ohne Manifest, Windows virtualisiert seine HKLM-Zugriffe. Es liest zuerst `HKCU\Software\Classes\VirtualStore\MACHINE\SOFTWARE\WOW6432Node\BTS` (32-Bit-Windows: ohne `WOW6432Node`), dann `HKLM\SOFTWARE\BTS`. Der Launcher hat ein Manifest mit `asInvoker` und wird deshalb nicht virtualisiert. Er schreibt beide Stellen (HKLM nur, wenn er darf) und liest in derselben Reihenfolge wie das Spiel. Unter XP gibt es keine Virtualisierung, dort zählt nur HKLM (Konto mit Administratorrechten nötig, wie beim Spiel selbst).

### Deinstallation

`sttalauncher.exe /uninstall "<ordner>"` (Knopf im Launcher, Eintrag unter "Apps"). Eine laufende Exe lässt sich nicht löschen, deshalb kopiert sich der Launcher nach `%TEMP%\sttafix-uninstall.exe` und startet die Kopie mit `/wait <pid>`. Die Kopie wartet, bis der Launcher beendet ist, und ruft `core_undo` auf. `core_undo` entfernt danach auch den Apps-Eintrag und die Verknüpfung, wenn der Eintrag zu diesem Spielordner gehört. Das gilt auch für `sttapatch /undo` ab dieser Version. `sttapatch` 0.1.0 entfernt die Dateien richtig, lässt aber Eintrag und Verknüpfung stehen.

Die Temp-Kopie bleibt liegen (4,6 MB, wird beim nächsten Deinstallieren überschrieben). Als Administrator merkt Windows sie zum Löschen beim Neustart vor.

### Rechte

Das Manifest verlangt `asInvoker`: Setup und Deinstallation schreiben so nie in den VirtualStore, sondern scheitern sauber, wenn sie nicht dürfen. Vor dem Schreiben prüft das Programm, ob der Spielordner beschreibbar ist. Wenn nicht (Vista oder neuer, z. B. `C:\Program Files`), startet es sich per `runas` neu, der Knopf zeigt dann das UAC-Schild. Die Installer-Erkennung von Windows (Dateinamen mit "setup", "install", "patch") greift bei Programmen mit `requestedExecutionLevel` nicht.

### Kommandozeile

```
sttasetup /install "<ordner>" [/noshortcut] [/quiet]
sttasetup /uninstall "<ordner>" [/yes] [/quiet]
```

`/quiet` zeigt kein Fenster und schreibt die Meldungen nach `%TEMP%\sttasetup.log`. `/elevated` und `/wait <pid>` setzt das Programm selbst beim Neustart.

## Wiederverwendung für die nachgebaute Exe (#3243)

Setup und Launcher hängen nicht an den Deltas, sondern an der Tabelle in `patch_table.h` (Fassungen, Schritte) und an der Payload:

- Eine nachgebaute `StarshipTroopers.exe` kommt als zusätzliche Datei in die Payload und wird wie der Launcher über `extra` an `core_install` übergeben. Da im Spielordner schon eine Exe liegt, sichert der Kern das Original (`B StarshipTroopers.exe`) und ersetzt es. Die Deinstallation holt es zurück.
- Soll die nachgebaute Exe nur auf einem bestimmten Stand aufsetzen (z. B. erst Nvidia-Patch, dann Ersatz), bleibt die Delta-Tabelle für die Daten (Fonts) zuständig und die Exe kommt als `extra` dazu. Die Prüfung der Ausgangsfassung (`core_detect`) bleibt gleich.
- Neue Einstellungen der nachgebauten Exe: weitere Steuerelemente in `IDD_LAUNCHER`, Werte in `launcher_init` lesen und in `launcher_save` schreiben.

## Tests am 30.11.2026 (Testrechner,Windows 11)

Kopien der unveränderten Installationen: `fresh10` nach `inst10` (7633 Dateien), `fresh11` nach `inst11` (7634 Dateien), vorher SHA256 aller Dateien festgehalten. Registry-Zweig `BTS` des VirtualStore vorher exportiert und danach wieder eingespielt.

| Test | Ergebnis |
|---|---|
| 1.0, `sttasetup /install ... /quiet /noshortcut` | Rückgabe 0, 6 Dateien plus `dinput.dll` und `sttalauncher.exe`, Exe mit Hash des Nvidia-Patches, Apps-Eintrag angelegt |
| 1.0, `sttalauncher.exe /uninstall ... /quiet` (über die Temp-Kopie) | alle 7633 Dateien byte-gleich mit vorher, `sttafix-backup` weg, Apps-Eintrag weg |
| 1.1 über die Oberfläche | Ordner eingetragen, Anzeige "Found Starship Troopers Patch 1.1", Install, Verknüpfung und Apps-Eintrag angelegt, "Start launcher" öffnet den Launcher |
| Launcher, 800x600, Intro überspringen, Play | Werte im VirtualStore, Spiel läuft als `StarshipTroopers.exe nomovies` mit dgVoodoo im Fenster bis ins Hauptmenü, `sttafix.log`: Nvidia-Patch erkannt, alle Fixes aktiv. In HKLM gibt es keinen Zweig `BTS`: das Spiel liest also genau die Werte, die der Launcher schreibt |
| Launcher, "Uninstall patch..." über die Desktop-Verknüpfung, Rückfrage bestätigt | Meldung "The community patch was removed", alle Dateien byte-gleich außer `btlog.log` (schreibt das Spiel), Verknüpfung und Apps-Eintrag weg |
| 1.1 mit `sttapatch` 0.1.0 installiert, dann `sttasetup /install` | entfernt erst 0.1.0, installiert neu |
| danach `sttapatch` 0.1.0 `/undo` | entfernt auch `sttalauncher.exe`, alle Dateien byte-gleich |
| neues `sttapatch.exe` (Kern ausgelagert): Install, zweiter Aufruf, `/undo` auf 1.0 | Rückgabe 0, 1 ("already installed"), 0, alle Dateien byte-gleich |
| Setup aus `tools/build.ps1` (Payload aus dem Paketbau) | Install und Deinstallation auf 1.0 wie oben |
| Erster Start ohne Registry-Werte (VirtualStore-Zweig `BTS` gelöscht), Play | Launcher legt alle Werte an, identisch mit `tools/set-registry.ps1` (`Driver`, `DirectDraw`, `D3D Driver`, `Z Depth` 16, `Palette` 0, `AutoMipMap` 1, Auflösung 1024x768x32). Den Spielstart dazu nicht ausgewertet: parallel lief ein Test der Session re-stta, der Screenshot traf deren Fenster |
| Launcher auf 1.1-Installation von CD | nur "English" in der Auswahl, Auswahl gesperrt |
| Setup-Fenster, Knopf "Uninstall" auf installiertem 1.1-Ordner | Rückfrage, Meldung "removed", alle Dateien byte-gleich außer `btlog.log` und `interface\textures\tcache\*.txf` (legt das Spiel an) |

## Test am 07.12.2026: Lizenz und NOTICE (Testrechner,Windows 11)

Setup aus `tools/build-setup.ps1` (Stand von Karte 3636), Kopie von `fresh10` (7633 Dateien, SHA256 vorher festgehalten). Den Apps-Eintrag unter HKCU vorher exportiert und danach zurückgespielt.

| Test | Ergebnis |
|---|---|
| `sttasetup /install ... /noshortcut /quiet` | Rückgabe 0, `sttafix-LICENSE.txt` und `sttafix-NOTICE.txt` gleich `LICENSE` bzw. `NOTICE` mit CRLF, im Manifest als `N`, dazu Launcher und dgVoodoo2 |
| `sttasetup /uninstall ... /yes /quiet` | Rückgabe 0, beide entfernt, alle 7633 Dateien byte-gleich, keine zusätzlichen |
| Paket `sttafix-<version>.zip` | enthält `LICENSE.txt` und `NOTICE.txt` (BOM, CRLF) neben `LIESMICH.txt` und `README.txt` |

Stolperstein: `file(WRITE)` übersetzt unter Windows `\n` selbst in `\r\n`. Ein vorher ersetztes `\r\n` wurde so zu `\r\r\n`. Deshalb erzeugt `configure_file(... NEWLINE_STYLE CRLF)` die eingebetteten Texte.

## Test am 30.11.2026 auf dem XP-Testrechner (Windows XP SP3)

Release `sttafix-setup-0.2.0.exe`, Spielordner kopiert nach `C:\Games\Starship Troopers\setuptest` (7809 Dateien, Stand Nvidia-Patch mit `sttapatch` 0.1.0). Werte unter `HKLM\SOFTWARE\BTS` vorher notiert.

| Schritt | Ergebnis |
|---|---|
| Setup starten | findet die echte Installation `C:\Games\Starship Troopers\stta` von selbst. Ordner auf die Kopie umgestellt: "installed in this folder" (0.1.0 erkannt) ([Bild](bilder/xp-setup.png)) |
| Reinstall | entfernt 0.1.0, installiert neu, Verknüpfung auf dem Desktop. Dialoge im XP-Stil mit Ersatzschrift, gut lesbar |
| Launcher | liest die echten Werte aus HKLM (1920x1080, 16 Bit, Vollbild), Sprache nur Englisch |
| Play | `sttafix.log`: Nvidia-Patch erkannt, alle Fixes aktiv. Das Spiel verlangt wie immer die CD (`troopers.iso` eingehängt), danach Intro im Vollbild |
| "Uninstall patch...", Ja | Meldung "removed", Exe und D3D.dll MD5-gleich mit der echten Installation, `dinput.dll`, Launcher, Sicherung und Verknüpfung weg |

Danach `CurrentLocale` (vom Launcher neu angelegt, Wert `eng` wie die Voreinstellung des Spiels) wieder gelöscht, Kopie entfernt, Image ausgehängt. Die echte Installation blieb unberührt.

**Nicht getestet:**

- **Windows 10/11 ohne Wrapper:** Dort startet das Spiel nur mit einem DirectDraw-Wrapper wie dgVoodoo2 ([testaufbau.md](testaufbau.md), nativ "Reinstall Required"). Für die Tests oben lagen `DDraw.dll`, `D3DImm.dll` und `dgVoodoo.conf` von Hand im Spielordner. Bis 0.2.0 enthält das Setup keinen Wrapper, seit 0.3.0 bringt es dgVoodoo2 mit (Tests in [anzeige.md](anzeige.md)).

- Spielordner unter `C:\Program Files` mit UAC-Abfrage (runas-Weg): Die Abfrage läuft auf dem sicheren Desktop, den die Testskripte nicht bedienen.
- Unter XP, ob der Eintrag unter `HKCU\...\Uninstall` in "Software" der Systemsteuerung erscheint (die Deinstallation über den Launcher ist geprüft).
- Auflösung im Einsatz: Das Hauptmenü läuft immer in 640x480, die gewählte Auflösung gilt erst in der Mission. Geprüft ist nur, dass das Spiel seine Werte aus dem Schlüssel liest, den der Launcher schreibt.
