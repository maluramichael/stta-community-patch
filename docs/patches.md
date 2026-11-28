# Was Patch 1.1 und der Nvidia-Patch ändern (Stand 28.11.2026)

Grundlage: die drei Stände aus [dateien.md](dateien.md), analysiert mit Ghidra 12.1.4 headless (`tools/ghidra/ExportFunctions.java`), PE-Vergleich (`tools/pe_report.py`), Funktionsvergleich (`tools/funcdiff.py`) und einer Rohsuche nach Aufrufen des Locale-Getters (`tools/locale_calls.py`). Adressen sind virtuelle Adressen (Exe-Basis `0x400000`, DLL-Basis `0x10000000`). Wo drei Adressen stehen, gilt die Reihenfolge 1.0 / 1.1 / Nvidia.

## Kurzfassung

- **Beide Patches sind komplette Neukompilate** von Exe und D3D.dll, keine Byte-Patches. Neue PE-Zeitstempel, verschobene Sektionen, jede Funktion liegt woanders. Ein Byte-Diff ist darum nutzlos, verglichen wird auf Funktionsebene.
- **Patch 1.1** baut Lokalisierung ein (Sprachwahl über die Registry, Schriften pro Sprache, fest eingebaute englische Menütexte wandern in `localedata.<sprache>`), stellt die Eingabe auf die System-Tastatur und -Maus um (Fix für USB-Abstürze) und schreibt ein Log `btlog.log`.
- **Der Nvidia-Patch** ändert in der D3D.dll Surface-Flags (kein erzwungener Videospeicher, kein `DDSCAPS_3DDEVICE` auf Texturen), baut Bereichsprüfungen in die Terrain-Sichtbarkeitsrekursion ein und vergrößert dafür eine gemeinsame Terrain-Struktur. In der Exe zieht er weitere Menütexte nach `localedata` um.
- **Ursache der fehlenden Texte (sehr wahrscheinlich):** Die Exe hat die Zeilenzahl von `localedata.<sprache>` fest eingebaut. 1.0 erwartet 1002 Zeilen, 1.1 erwartet 1055, Nvidia 1104. Die `localedata.eng` von der CD hat nur 1002 Zeilen (`line0` bis `line1001`). Beide Patches liefern keine neue `localedata.eng` mit. Alle Texte ab Zeile 1002 sind darum leer. Das betrifft mit 1.1 schon die Optionsmenü-Texte, nicht erst den Nvidia-Patch.

## Gemeinsamer Mechanismus: localedata

Ablauf in der Exe (Nvidia-Adressen, 1.0 und 1.1 gleich gebaut):

1. Sprachtabelle `0x5b0000` / `0x5ac640` / `0x5ac3d0`: vier Einträge zu je 16 Byte `{Endung, Name, Zeilenzahl, Puffer}`, Reihenfolge `eng`/`English`, `ger`/`Deutsch`, `spa`/`Espanol`, `fre`/`Francais`.

   | Stand | Zeilenzahl je Sprache |
   |---|---|
   | 1.0 | `0x3ea` = 1002 |
   | 1.1 | `0x41f` = 1055 |
   | Nvidia | `0x450` = 1104 |

2. Loader `0x4017d0` / `0x4017d0` / `0x4017e0`: öffnet `Locale/LocaleData.<endung>`, legt einen genullten Zeigerpuffer mit `Zeilenzahl * 4` Byte an und ruft den INI-Leser.
3. INI-Leser `0x403670` / `0x403790` / `0x403820`: liest Abschnitt `[LocaleStrings]`, Schlüssel `line0`, `line1`, ... per `GetPrivateProfileStringA`. Ein fehlender Schlüssel liefert den Standardwert (leerer String), die Schleife bricht deswegen nicht ab.
4. Callback `0x4018a0` (Nvidia): speichert jeden Wert der Reihe nach, bis die Zeilenzahl aus der Tabelle erreicht ist. Fehlende Zeilen werden also zu leeren Strings, nicht zu NULL. Das passt zum Bild "Text fehlt, aber kein Absturz".
5. Getter `0x401720` / `0x401720` / `0x401730`: `return puffer[index]`, ohne Bereichsprüfung.

Achtung beim Lesen von `btlog.log`: Die Zeile `[STLOCALE]:< Read [1055] lines from locale file` gibt die eingebaute Soll-Zahl aus der Sprachtabelle aus, nicht die Zahl der tatsächlich gelesenen Zeilen. Sie erscheint auch, wenn die Datei gar nicht geöffnet werden konnte.

Welche Zeilen die Exe direkt mit konstantem Index abfragt (`push imm; call getter`, Rohsuche über `.text`, also auch Code, den Ghidra nicht als Funktion erkannt hat):

| Stand | Indizes über 1001 |
|---|---|
| 1.0 | keine (höchster: 1001) |
| 1.1 | 1004 bis 1054 (50 Stück, 1018 fehlt) |
| Nvidia | wie 1.1, dazu 1055 bis 1077 (1061 fehlt) |

Dazu kommen Abfragen mit berechnetem Index (aus Tabellen in `.data`), die diese Suche nicht sieht. Die Zeilenzahl 1104 im Nvidia-Stand lässt vermuten, dass Indizes bis 1103 vorkommen.

Beleg für den Umzug der Texte, Bildschirm "Trooper Profile" (`0x5248e0` / `0x524ae0` / `0x524e90`): In 1.0 stehen dort die Literale `"Rank:"`, `"Grade:"`, `"Kills:"`, `"Drops:"`, `"Experience:"`, daneben schon `getter(443)`. In 1.1 sind die Literale weg, an ihrer Stelle stehen `getter(0x408)` bis `getter(0x413)` (Zeilen 1032 bis 1043). Ebenso fehlen ab 1.1 in der Exe `"Graphics"`, `"Texture Quality"`, `"Sound Quality"`, `"ToolTips"`, `"Colour Depth"`, `"Use Hardware"` (Optionsmenü), `"Welcome Lieutenant %s."` und weitere, und ab Nvidia `"Mission Briefing"`, `"Start Mission"`, `"Trooper Stats"`, `"Enter Lieutenant Name"`, `"Strike Team"` und weitere. Geprüft per Suche über alle entpackten CD-Dateien: `Texture Quality`, `Trooper Stats`, `Enter Lieutenant Name`, `Start Mission` und `Welcome Lieutenant` stehen nirgends sonst. Einzelne Texte gibt es aber schon in `localedata.eng` unter anderer Zeilennummer (`Mission Briefing` ist dort `line223`), die neue Zeile ist trotzdem leer.

Sprachwahl: 1.0 setzt die Sprache fest auf Englisch (`0x401700`: `set_locale(0)`). 1.1 und Nvidia setzen erst Englisch und lesen dann `HKLM\Software\BTS\Locale\CurrentLocale` (`0x401990` / `0x4019a0`, aufgerufen aus `0x401e70` in Nvidia). Der Wert wird mit den Endungen `eng`, `ger`, `spa`, `fre` verglichen, ohne Treffer bleibt es Englisch. Die Windows-Spracheinstellung wird nicht abgefragt. Dass auf dem XP-Testrechner `localedata.ger` geladen wurde (Ausgangslage Punkt 5), spricht für einen Registry-Wert `CurrentLocale=ger`. Nicht verifiziert: Wer diesen Wert gesetzt hat.

Schriften: 1.1 und Nvidia laden `Fonts/Fonts_<endung>.b2d` (`0x402d30` / `0x402dc0`) mit den Blöcken `FrontEnd`, `text blocks`, `BigItalicFont`, `Verdana20PT`. 1.0 kennt diesen Pfad nicht und nutzt `fonts/font.b2d` und `fonts/fonts.b2d`. Für die Sprachen `spa` und `fre` liefert keiner der Patches eine Schriftdatei.

## Patch 1.1 gegenüber 1.0

### StarshipTroopers.exe

- **Lokalisierung** wie oben: Registry-Sprachwahl, `Fonts/Fonts_%s.b2d`, 53 zusätzliche Locale-Zeilen, die fest eingebauten Texte des Options- und Profilmenüs entfernt.
- **Eingabe:** 1.0 zählt alle DirectInput-Geräte auf (Callback `0x5335d0`: `"BTINPUT: Found [%s,%s]"`, `"Unsupported device!"`, `"Not supporting joysticks yet..."`). 1.1 legt nur noch die System-Maus (`0x533cb0`) und die System-Tastatur (`0x533e20`) an (`"[BTINPUT] Successfully added the system mouse!"`). Das passt zur Readme ("drop to desktop", USB-Abstürze).
- **Log:** `btlog.log` mit Rechnername, Benutzer, Windows-Verzeichnis (neue Imports `GetComputerNameA`, `GetUserNameA`, `GetWindowsDirectoryA`, `OutputDebugStringA`). Neue Kommandozeilen-Schalter laut Strings: `nomovies`, `debuglog`, `ConfigTest` (nicht im Code nachverfolgt).
- Entfernt: eine Liste von rund 310 `EXPORT/Pows/*.pow`-Pfaden (322 in 1.0, 11 in 1.1) (vermutlich eine Vorlade-Liste, nicht nachverfolgt).
- **Zeitmessung unverändert:** Die Funktion mit `QueryPerformanceFrequency`, `rdtsc`, `Sleep(10)` und der Division (`0x533a10` / `0x534090` / `0x534830`) ist in allen drei Ständen nach Normalisierung identisch. Der Divisionsüberlauf c0000095 auf schnellen CPUs ist also in keinem Patch behoben.

### D3D.dll

- Neue Erkennung von DirectX-Version und Betriebssystem (`"Dx:\tDirectX 7 or better"`, `"OS:\tWindows NT"`), dafür `LoadLibrary("DDRAW.DLL")`, `LoadLibrary("DINPUT.DLL")` und `CoCreateInstance(CLSID_DirectMusic)` (neue Imports aus `ole32.dll`).
- Ausführliches Logging der Registry-Einstellungen `HKLM\Software\BTS\SPPD\v1.00.000\Display\...\Preferences` (`0x10005cc0`).
- `SPPD_RenderFVFPolygonPhysical` (`0x10009d80` / `0x1000a450` / `0x1000a450`), die Absturzstelle aus der Ausgangslage, ist in allen drei Ständen inhaltlich gleich. Der Absturz mit 1.1 liegt also an den Daten, die hineinkommen, oder am Treiber, nicht an dieser Funktion.

## Nvidia-Patch gegenüber 1.1

### D3D.dll

Von 575 Funktionen sind 528 unverändert. Inhaltlich geändert:

1. **Surface-Flags bei der Device-Erzeugung** (`0x10005040`, `ddsCaps.dwCaps`):
   - Primäre Flip-Kette: `0x6218` zu `0x2218`, also `DDSCAPS_VIDEOMEMORY` (`0x4000`) entfernt, `3DDEVICE | PRIMARYSURFACE | FLIP | COMPLEX` bleiben.
   - Back Buffer im Fenstermodus: `0x6040` zu `0x2040`, ebenfalls ohne `DDSCAPS_VIDEOMEMORY`.
2. **Textur-Surfaces** (`0x100105c0`, `0x100108d0`, `DDSURFACEDESC2` mit `dwFlags 0x1007`, `dwCaps2 = DDSCAPS2_TEXTUREMANAGE`):
   - `dwCaps 0x3000` zu `0x1000`: `DDSCAPS_3DDEVICE` auf Texturen entfernt.
   - Mipmap-Textur `0x403008` zu `0x401008`: ebenso ohne `DDSCAPS_3DDEVICE`.
3. **Bereichsprüfung in der Terrain-Sichtbarkeit**: Die rekursive Funktion `0x100139b0` und ihre Aufrufer `0x10013bf0`/`0x10013c00` und `0x10013d20`/`0x10013d40` prüfen jetzt `index < terrain->count` (neues Feld an Offset `0x1da4`), bevor sie auf das Knoten-Array (16 Byte pro Eintrag) zugreifen. Vorher konnte ein Index außerhalb des Arrays gelesen und beschrieben werden.
4. **Terrain-Struktur um 4 Byte gewachsen:** Durch das neue Feld verschieben sich alle Felder ab `0x1da4` um 4 (`0x1dc8` zu `0x1dcc`, `0x1dd4` zu `0x1dd8` usw.). Die Exe nutzt dieselbe Struktur (`SPPD_InitTerrain` bekommt sie als Parameter), ihre Offsets sind im Nvidia-Stand genauso verschoben. **Nvidia-Exe und Nvidia-D3D.dll gehören darum zusammen**, ebenso 1.0 bzw. 1.1 mit ihrer jeweiligen DLL. Gemischte Kombinationen (wie der "Hybrid-Patch" 1.0-Exe mit 1.1-DLL) sind riskant. Offen: Wo das Feld `0x1da4` geschrieben wird. Weder Exe noch DLL greifen mit diesem Offset schreibend zu, vermutlich wird es per Block-Kopie oder über einen Zeiger auf einen Teilbereich gefüllt.

Vermutung, nicht verifiziert: Der Fix für die Access Violation in `SPPD_RenderFVFPolygonPhysical` mit 1.1 ist die Kombination aus 1. bis 3. Welcher Teil auf der GeForce 7800 GTX entscheidet, lässt sich nur im Test klären (Karte #3057).

### StarshipTroopers.exe

- **Weitere Texte nach localedata**: Zeilenzahl 1055 zu 1104, neue direkte Abfragen der Zeilen 1055 bis 1077 (zum Beispiel `getter(0x434)`, `getter(0x435)` in `0x51d900`, `0x51dc70`). Aus der Exe verschwunden sind unter anderem `"Mission Briefing"`, `"Mission Debriefing"`, `"Mission Sector"`, `"Start Mission"`, `"Strike Team"`, `"Trooper Equip"`, `"Trooper Profile"`, `"Trooper Stats"`, `"Required Items"`, `"Select Lieutenant Profile"`, `"Select Platoon Insignia"`, `"Enter Lieutenant Name"`, `"Enter Platoon Name"`, `"Auto Select"`, `"Empty Slot..."`, `"Waiting..."`.
- **Tastaturbelegung pro Sprache**: neue Zeichentabellen (`qwertyuiop[]`, `asdfghjkl;'``, `QWERTYUIOP{}` und eine Variante ohne Sonderzeichen), Log-Text jetzt `"LOCALE: Language changed to [%s]->[%s].  Keyboard mapping also changed."`. Nicht im Detail nachverfolgt.
- Terrain-Struktur-Offsets wie in der DLL um 4 verschoben.
- Kleinkram: Credits ohne Spitznamen (`Bill "Wonderboy" Colby` zu `Bill Colby`), Build-Datum `Oct 29 2001 16:21:36` statt `Nov 21 2000 20:44:01`.

### FONTS

Byte-gleich mit Patch 1.1, keine Änderung.

## Warum mit dem Nvidia-Patch Texte fehlen

**Am 28.11.2026 im laufenden Spiel bestätigt:** Mit `localedata.eng` plus Platzhaltern `line1002=#1002` bis `line1103=#1103` erscheinen im Optionsmenü genau an den leeren Stellen diese Nummern ([Bild](bilder/nvidia-optionen-platzhalter-zeilen.png), ohne Platzhalter: [Bild](bilder/nvidia-optionen-ohne-text.png)). Details in [testaufbau.md](testaufbau.md).

Ursprüngliche Herleitung aus dem Code:

Sehr wahrscheinlich, durch den Code belegt: Optionsmenü und weitere Menütexte kommen ab 1.1 aus den Zeilen 1002 bis 1103 von `localedata.eng`. Die CD-Datei endet bei `line1001`, keiner der Patches liefert eine neue Datei. Die fehlenden Zeilen werden als leere Strings geladen und als leerer Text gezeichnet. Mit 1.1 tritt das genauso auf, ist auf dem XP-Testrechner nur nicht aufgefallen, weil 1.1 vorher im Menü abstürzt.

Daraus folgt ein naheliegender Fix ohne Code-Änderung: eine `localedata.eng` mit 1104 Zeilen, deren Zeilen 1002 bis 1103 die englischen Texte enthalten. Die Texte lassen sich größtenteils aus der 1.0- und 1.1-Exe zurückgewinnen, indem man jede neue `getter(n)`-Stelle mit dem Literal an derselben Stelle der Vorgängerversion abgleicht (siehe "Trooper Profile" oben). Die deutsche Fassung des Spiels (Hasbro Europe) hatte vermutlich eine vollständige Datei, eine solche CD wäre die einfachere Quelle.

Noch nicht erklärt:

- **Einheitenbeschreibungen**: Die Insekten-Beschreibungen stehen in `localedata.eng` schon in den Zeilen 14 bis 29, also unterhalb von 1002. Entweder fragt der Nvidia-Stand dafür neue Zeilen ab 1002 an (berechneter Index, von der Rohsuche nicht erfasst), oder auf dem XP-Testrechner wurde `localedata.ger` geladen (Registry `CurrentLocale=ger`), die nur leere Zeilen enthält. Prüfen im Test (#3057): Registry-Wert auslesen, im Debugger den Index beim Aufruf des Getters beim Anzeigen einer Einheitenbeschreibung mitschreiben.
- **Ladebildschirm**: nicht untersucht, vermutlich derselbe Mechanismus.

## Weiter

Testaufbau auf dem Testrechner (Windows 11), Registry-Werte und erste Laufergebnisse: [testaufbau.md](testaufbau.md). Was die Community schon weiß: [recherche.md](recherche.md).

## Reproduzieren

```sh
# Funktionsexporte (je Binary einige Minuten, Projekt landet in work/ghidra)
analyzeHeadless work/ghidra nvidia_StarshipTroopers -import work/nvidia/StarshipTroopers.exe \
  -scriptPath tools/ghidra -postScript ExportFunctions.java work/export/nvidia_StarshipTroopers.txt

uv run tools/pe_report.py work/v1.0/D3D.dll work/v1.1/D3D.dll work/nvidia/D3D.dll
uv run tools/funcdiff.py work/export/v1.1_D3D.txt work/export/nvidia_D3D.txt --diff
uv run tools/locale_calls.py work/nvidia/StarshipTroopers.exe 0x401730
```
