# Anzeige und Maus (Stand 05.12.2026, Kanboard #3322)

Ziel aus #3322, gleich für alle Nachbauten (Playbook `re-playbook/HANDBUCH.md`, Abschnitte 5 bis 8):
- Fenster, randlos und Vollbild, umschaltbar mit Alt+Enter, gespeichert.
- Maus eingefangen, solange das Spiel den Fokus hat.
- Ganzzahlige Skalierung.
- Ränder schwarz oder unscharf.

Der Patch hat keine eigene Engine. Unter Windows 8, 10 und 11 zeichnet dgVoodoo2, unter XP DirectDraw nativ. Hebel sind der Launcher (schreibt `dgVoodoo.conf` und die Registry) und die `dinput.dll` (Maus, Fenster, Alt+Enter).

## Was wo passiert

| Teil | Datei | Aufgabe |
|---|---|---|
| Launcher | `src/patcher/sttasetup.c` (`launcher_init`, `launcher_save`, `dgv_save`) | Auswahl Window/Borderless/Full screen und Sharp/Smooth. Schreibt `Full Screen` in die Registry des Spiels und, wenn `DDraw.dll` und `dgVoodoo.conf` im Spielordner liegen, die Anzeigewerte in die Conf. Ohne dgVoodoo nur Fenster und Vollbild, Skalierung gesperrt |
| Conf lesen/schreiben | `src/patcher/dgvconf.h` | `dgv_get`, `dgv_set`, ohne C-Laufzeit, von Launcher und `dinput.dll` gemeinsam genutzt |
| Bildlage | `src/dinput-proxy/cursor_map.h` (`image_rect`) | wo das skalierte Bild im Fenster liegt, gleiche Regeln wie dgVoodoo |
| Maus, Fenster, Alt+Enter | `src/dinput-proxy/dinput.c` (`mouse_read_hook`, `game_wndproc`, `size_window`, `update_clip`) | siehe unten |
| Setup | `src/patcher/sttasetup.c` (`add_wrapper`), `dist/dgVoodoo.conf` | legt ab Windows 8 dgVoodoo2 dazu, wenn noch keine `DDraw.dll` da ist |

## dgVoodoo-Werte

| Wahl | Schlüssel |
|---|---|
| Window | `FullScreenMode = false`, `WindowedAttributes =` (leer) |
| Borderless | `FullScreenMode = false`, `WindowedAttributes = borderless,fullscreensize` |
| Full screen | `FullScreenMode = true`, Registry `Full Screen = 1` |
| Sharp | `ScalingMode = centered`, `ImageScaleFactor = 0`, `Resampling = pointsampled` |
| Smooth | `ScalingMode = stretched_ar`, `ImageScaleFactor = 1`, `Resampling = bilinear` |
| immer | `CenterAppWindow = true`, `KeepWindowAspectRatio = true`, `CaptureMouse = true`, `DisableAltEnterToToggleScreenMode = false` |

`dist/dgVoodoo.conf` setzt außerdem `FreeMouse = true` (`[GeneralExt]`, der Launcher fasst den Wert nicht an): Laut Kommentar in der Conf lässt dgVoodoo die Maus dann auch bei skaliertem Bild im ganzen Fenster laufen, die Umrechnung macht die `dinput.dll`.

Randlos läuft nicht über `FullscreenAttributes = fake`: Laut dgVoodoo-Doku (ReadmeGeneral) kann fake fullscreen weder zentriert noch gestreckt skalieren und fällt auf "unspecified" zurück. `dist/dgVoodoo.conf` ist die Vorgabe-Conf von 2.87.6 mit randlos und scharf, ohne Wasserzeichen, `FPSLimit = 60`.

## dinput.dll

- **DPI-bewusst** (`SetProcessDPIAware` per `GetProcAddress`, unter XP nicht vorhanden). Ohne das legte dgVoodoo bei 150 % Skalierung das randlose Fenster 1,5-mal zu groß an (3840x2160 bei -640,-360 auf einem logisch 2560x1440 großen Desktop).
- **Fenstergröße im Fenstermodus** (`size_window`, nur mit `dgVoodoo.conf` im Spielordner, gemessen am Monitor des Fensters): Das Spiel legt sein rahmenloses Fenster so groß an, als hätte es einen Rahmen (662x566 für 640x480 bei 150 %). dgVoodoo streckt das Bild im Fenster immer auf die ganze Fläche, ScalingMode gilt dort nicht. Deshalb setzt die DLL die Fläche einmal je Spielauflösung auf das größte Vielfache, das in den Arbeitsbereich passt: scharf ganzzahlig, weich mit Seitenverhältnis. Gemessen auf dem Testrechner (Windows 11) (3840x2160, Arbeitsbereich 2088 hoch): 640x480 wird zu 2560x1920 (scharf) bzw. 2784x2088 (weich).
- **Cursor auf das Bild**: dgVoodoo rechnet `GetCursorPos`/`GetClientRect` bei schwarzen Rändern nicht um (gemessen: Client 3840x2160 bei 640x480 im Bild). Randlos und im Vollbild bildet die DLL den Cursor deshalb auf `image_rect` ab. Im Fenster ist das Bild die ganze Fläche.
- **Maus einfangen**: `ClipCursor` auf das sichtbare Bild in Bildschirmkoordinaten, solange das Spielfenster vorn und nicht minimiert ist. Randlos und im Vollbild (Fenster deckt den Monitor) sofort, im Fenster erst nach einem Klick ins Bild. Erneut gesetzt wird nur, wenn `GetClipCursor` abweicht. Weil `ClipCursor` systemweit gilt und die Maus-Routine nur läuft, solange das Spiel abfragt, ersetzt die DLL die Fensterprozedur. Bei `WM_ACTIVATEAPP(FALSE)`, `WM_ACTIVATE(WA_INACTIVE)`, `WM_KILLFOCUS` und `WM_ENTERSIZEMOVE` gibt sie den Cursor sofort frei. dgVoodoos eigenes `CaptureMouse` hat im Fenster nichts eingefangen (gemessen: `GetClipCursor` = ganzer Bildschirm).
- **Fenstergröße nach Vollbild**: Kommt das Fenster aus dem Vollbild zurück (deckt den Monitor nicht mehr), setzt die DLL die Größe erneut, auch bei gleicher Spielauflösung.
- **Alt+Enter merken**: dgVoodoo schaltet zwischen dem Fenster aus der Conf (normal oder randlos) und Vollbild um, speichert aber nichts. Das weicht vom Playbook (Abschnitt 7) ab, das zwischen Fenster und dem eingestellten Vollbildmodus umschaltet: Hier ist "randlos" die Fensterseite, die andere Seite immer Vollbild. Der Launcher schreibt `WindowedAttributes` deshalb nur bei Window und Borderless. Steht nach einem Alt+Enter aus randlos `Full Screen = 1`, bleibt randlos für den Rückweg erhalten. Bei `WM_SYSKEYDOWN` mit `VK_RETURN`, Alt (Bit 29) und ohne Wiederholung (Bit 30) schreibt die DLL den Registry-Wert `Full Screen` um. Das gilt nur, wenn die Conf `DisableAltEnterToToggleScreenMode = false` hat. Der Spielprozess ist virtualisiert, der Schreibzugriff auf HKLM landet im VirtualStore, wo das Spiel auch liest.
- **Hintergrundmodus** `STTAFIX_BACKGROUND=1`: Die DLL lehnt jede Fensteraktivierung ab (CBT-Haken im Haupt-Thread), sonst nahm das Spiel beim Start rund 1,5 s den Vordergrund. Gemessen am 06.12.2026: 0 Stichproben mit Fokus in 6 Läufen, einer davon bis in die erste Mission. Fenster hinter alle anderen, holt sich das Spiel den Vordergrund, geht er an das Fenster zurück, das beim Start vorn war. Maus nie einfangen, Alt+Enter nicht merken. `STTAFIX_DIAG=1` schreibt jede Sekunde Fenster, Bildlage und Cursor nach `sttafix.log`.

## Was nicht geht

- **Unscharfe Ränder**: dgVoodoo hat dafür keine Option, die Ränder sind schwarz.
- **Aufrunden mit bis zu 10 % Beschnitt**: `ImageScaleFactor = 0` rundet immer ab. Ein fester Faktor passt nicht, weil das Menü in 640x480 und der Einsatz in der gewählten Auflösung läuft.
- **Maus im Menü frei**: Die Menüs von STTA nutzen den eigenen Spielcursor, Einsatz und Menü sind von außen nicht ohne weitere Analyse der Exe zu unterscheiden. Der Fang bleibt deshalb auch im Menü an. Im Fenster greift er erst nach einem Klick, und Alt+Tab gibt die Maus frei.
- **XP**: kein dgVoodoo (braucht D3D11). Fenster, Vollbild und Maus wie bisher, die DLL rechnet dort mit der ganzen Fläche.

## Tests am 05.12.2026 (Testrechner,Windows 11, 3840x2160 bei 150 %)

Spielstarts im Hintergrund (`STTAFIX_BACKGROUND=1`, `tools/run-test.ps1`, Screenshots per PrintWindow, jetzt DPI-bewusst):

| Test | Ergebnis |
|---|---|
| Fenster, scharf | Fenster 2560x1920 mittig, Bild unverzerrt, Cursor auf die ganze Fläche |
| Fenster, weich | Fenster 2784x2088 |
| randlos, scharf | Fenster 3840x2160, die DLL rechnet das Bild bei 640,120 mit 2560x1920. **Nur sichtbar prüfbar**: PrintWindow liefert bei randlosem Fenster immer das gestreckte Bild ohne Ränder, auch mit `ImageScaleFactor 1`. Der erste Probelauf mit echter Bildschirmaufnahme zeigte schwarze Ränder |
| Mission (Testkanal `STTAFIX_TEST`, Training "Physical Fitness", 1024x768, Fenster scharf) | Cursorbereich des Spiels im Einsatz 1024x768, also gleich der Render-Auflösung. Die DLL setzt das Fenster beim Wechsel auf 2048x1536 (Faktor 2) |
| versteckter Desktop (`CreateDesktop`, Spiel per `lpDesktop` gestartet) | Spiel startet, seine Eingabeschleife läuft dort aber nicht: kein diag-Eintrag, keine Reaktion auf gepostetes Alt+Enter. Für Maus- und Umschalttests ungeeignet |
| Launcher (Wegwerf-Ordner, Auswahl per Fensternachricht) | liest Modus und Skalierung aus Registry und Conf, schreibt randlos/weich und Vollbild/scharf richtig, ändert nur die Anzeigeschlüssel |
| Setup auf frischer 1.1 (Kopie von `fresh11`) | legt `DDraw.dll` und `D3DImm.dll` byte-gleich mit dem Original-Zip und `dgVoodoo.conf` gleich `dist/` an, alle als neu im Manifest. Spiel startet daraus mit Nvidia-Stand und allen Fixes |
| Deinstallation | dgVoodoo, `dinput.dll`, Launcher und Sicherung weg, Exe und D3D.dll wieder original, Dateiliste gleich `fresh11` |
| Setup mit eigener `DDraw.dll` im Ordner | bleibt unverändert, kein dgVoodoo aus dem Setup, nach der Deinstallation noch da |

Offen, nur im Vordergrund prüfbar (der Auftraggeber): Lage der Ränder randlos und im Vollbild, Cursor an den Bildkanten, Maus eingefangen und bei Alt+Tab frei, Alt+Enter hin und zurück samt Speichern, ob das Enter von Alt+Enter im Menü einen Knopf auslöst (das Spiel liest die Tastatur über DirectInput, die Fensterprozedur kann es nicht schlucken). Gründe: Die Pixel liefert nur der zusammengesetzte Bildschirm (PrintWindow zeigt randlos den gestreckten Puffer), Fang und Alt+Tab brauchen den Fokus, und ein gepostetes Alt+Enter würde dgVoodoo auf des Auftraggebers Bildschirm wirklich in den Vollbildmodus schalten.

## Abnahme 0.3.0 am 06.12.2026 (Testrechner,Hintergrund)

Frische Kopie einer 1.1-Installation, Setup 0.3.0 (`/install /quiet`), Spiel per `tools/run-test.ps1` mit Testkanal, Ton aus.

| Test | Ergebnis |
|---|---|
| Setup | schreibt Exe, D3D.dll, `dinput.dll`, Launcher, `DDraw.dll`, `D3DImm.dll`, `dgVoodoo.conf` |
| randlos, scharf (Vorgabe) | Fenster 3840x2160, Bild laut DLL 640,120 mit 2560x1920, Hauptmenü |
| Fenster, scharf | 640x480 auf 2560x1920, im Einsatz 1024x768 auf 2048x1536 (Faktor 2) |
| Start bis erste Mission | neue Kampagne, Briefing "Bughouse 1", Trupp per Auto Select, Landung, Marschbefehl wird ausgeführt. Kein Absturz, keine fehlenden Texte |
| Vordergrund | in keiner Stichprobe gehörte er dem Spiel oder dem Launcher |
| Deinstallation | alle Originaldateien byte-gleich zurück, übrig bleiben nur Dateien, die das Spiel selbst schreibt (Texturcache, `platoons/inplay.plt`, `tstamp.txt`, `btlog.log`) |

Neu als Testfälle (ctest, ohne Spiel): Mausfang über alle Kombinationen (`capture_wanted`), Freigabe-Nachrichten, Alt+Enter nur beim ersten Anschlag, und der Rundlauf Launcher schreibt `dgVoodoo.conf`, DLL liest daraus die Bildlage (mit `dist/dgVoodoo.conf`). Die Regeln stehen in `src/dinput-proxy/input_rules.h`.

Weiter nur am echten Bildschirm prüfbar (Nachtest, Kanboard #3322): schwarze Ränder randlos und im Vollbild, Klicks an den Bildkanten, Fang und Alt+Tab, Alt+Enter hin und zurück.
