# Recherche: Community, Engine, Fixes, lokalisierte Fassungen (Stand 28.11.2026)

Fünf parallele Web-Recherchen (Engine-Nachbauten, Dateiformate und Modding, bekannte Fehler und Fixes, lokalisierte Fassungen, archive.org/Wayback). "Gelesen" heißt: Seite selbst geöffnet. "Snippet" heißt: nur aus Suchergebnissen.

## Kurzfassung

- **Für STTA selbst gibt es keine Engine-Reimplementierung, kein Decompilation-Projekt, keinen Fan-Patch und keinen digitalen Re-Release** (GitHub, GitLab, SourceForge, Steam, GOG, Lutris geprüft). Wir sind das erste Engine-nahe Projekt.
- **Die Nachfolge-Engine TOSHI ist gut erforscht.** Blue Tongue nutzte sie ab Jurassic Park: Operation Genesis (2003). STTA ist ein Vorläufer, das Texturformat `.ppm` (Kennung `P7`, "Blue Tongue Software's PPM Photoshop format plugin") ist nachweislich dasselbe wie in JPOG. Code-Übernahme ist unwahrscheinlich (STTA: eigener D3D7-Renderer in `D3D.dll`, JPOG: D3D8), Ansprechpartner und Werkzeuge gibt es aber.
- **Die fehlenden Texte kennt die Community seit Jahren, die Ursache nicht.** PCGamingWiki: "text in the options menu, unit description and in the loading screen may not be visible" (Nvidia-Patch). Ein Kommentator im Blog eines Ex-Blue-Tongue-Testers vermutet den Wechsel von `font.b2d` auf `Fonts_eng.b2d`. Unsere Analyse (zu kurze `localedata.eng`, siehe [patches.md](patches.md)) ist neu.
- **Es gibt nur drei offizielle Patches**: `TroopersFullPatch1.1.zip` (943.364 B), `DemoPatch1.1.zip` (943.258 B), `TroopersFullNvidia.zip` (915.998 B). Keiner enthält eine `localedata`. Kein Patch 1.2, kein Sprach-Patch.
- **Beste Quelle für eine vollständige `localedata` (1104 Zeilen): die deutsche Retail-CD** von Infogrames (STATRPCD/A). Laut Redump wurde ihr Dateisystem am 29.10.2001 erzeugt, am selben Tag wie die Nvidia-Exe (PE-Zeit 2001-10-29 09:44 UTC). Vermutung, nicht verifiziert: Der Nvidia-Patch wurde aus dem Code dieser deutschen Fassung gebaut, daher die 1104 Zeilen.

## Engine und Nachfolgeprojekte (gelesen)

| Projekt | Was | Nutzen |
|---|---|---|
| https://github.com/AdventureT/OpenJPOG | Decompilation von JPOG und TOSHI 1.0, gemeinsamer Ghidra-Server | Ansprechpartner, Strukturen und Namensmuster |
| https://github.com/Voikanaa/jpog-decomp | C++20-Reimplementierung von JPOG, Formattabelle unter `docs/formats` | Formate |
| https://github.com/InfiniteC0re/OpenBarnyard | Matching-Decomp von Barnyard (TOSHI 2.0), sehr aktiv | Community |
| https://github.com/AdventureT/OpenToshi | Decomp von de Blob und TOSHI | Community |
| https://github.com/HENDRIX-ZT2/convert-ppm | Konverter Blue-Tongue-PPM ↔ TGA | direkt für STTA-Texturen nutzbar |

Engine-Name laut Ex-Tester Murray Lorden: intern "Toshi". Quellcode und 3ds-Max-Exporter gelten als verloren. `.pdo` gibt es nur in STTA.

## Formate und Modding (gelesen)

- Blog Murray Lorden, Kommentare 2015 bis 2021: https://muzboz.blogspot.com/2015/06/starship-troopers-terran-ascendancy.html. Wichtigste Community-Quelle. Verlinkt `http://www.muzboz.com/Dump/STTA_PPM.zip` (Photoshop-PPM-Plugin und Lade-Code, nicht heruntergeladen) und eine Hotkey-Liste (F12 "Toggle Bug Perception Icon (not used)").
- `.b2d` = "Blue Tongue 2D file" (UI, Fonts), Level-Skripte sind lesbarer Text. Keine Doku zu `.pow`, `.pdo`, `.ter`.
- Cheat Happens, Thread "Mod Starship Troopers" (2012 bis 2020): Bug-Hole-Dateien `Missions\cXmY\bh_*.txt` (`bug_type`, `startmode`, `totalbugs`, `dormant`), `interface.txt`, `st_db_attr.txt` (Einheitenwerte), Spielstand `inplay.plt` als INI (`[Info]`, `[GUID]`, `[Platoon]`, `Unit0=...`).
- Ein Editor "STTAEdit / Pyrowolfs_STTA_Editor" und ein Savegame-Editor werden erwähnt, sind aber verschollen.
- Tschechische Fan-Übersetzung (A&A Team): https://www.abcgames.cz/?p=preklady_zobraz&id=3779. Muss das Text- und Font-Format bearbeitet haben.
- Achtung: Cheats wie `-devuser` oder `god` gehören zum Shooter von 2005 (`STGame.exe`), nicht zu STTA.

## Bekannte Fehler und Community-Fixes

| Quelle | Problem | Fix laut Quelle | Bezug zu uns |
|---|---|---|---|
| PCGamingWiki (gelesen über API) | Texte fehlen mit Nvidia-Patch | keiner | genau unser Fehler |
| PCGamingWiki | Absturz zum Desktop | Desktopkomposition aus oder dgVoodoo | unklar |
| PCGamingWiki | Spiel läuft bei hoher Bildrate schneller | FPS begrenzen | Timing, wir setzen `FPSLimit = 60` |
| Offizielle FAQ (https://www.nightsolo.net/games/stta/faq.html) | Voodoo-Absturz, Eingabe-Abstürze | Startschalter `nomovies`, `nonexclusive`; Patch 1.1 | bestätigt die Schalter aus dem Code |
| Blog Lorden, mehrere Kommentare | Nvidia-Patch: Menü ok, Absturz beim Missionsstart (GTX 980M, GTX 1070) | dgVoodoo ohne Nvidia-Patch oder Hybrid 1.0-Exe + 1.1-DLL | passt zur Access Violation in der D3D.dll; Hybrid passt zu "Texte in 1.0-Exe noch eingebaut" |
| Vogons (Snippet) | Seitenverhältnis-Korrektur in dgVoodoo verursacht Mausprobleme | Auflösung erzwingen ohne Aspect-Korrektur | Maus siehe [testaufbau.md](testaufbau.md) |
| Steam (Sacred-Gold-Thread) | weiße Texturen mit neuem dgVoodoo und AMD | dgVoodoo 2.54 | merken |
| keine | Divisionsüberlauf c0000095 | nirgends beschrieben | nur unsere Beobachtung auf dem XP-Testrechner |

Atari-Support-FAQ (2004, Wayback) listet einen Eintrag "Graphics: Missing menu items" (Issue 1151). Der Antworttext ist nicht archiviert.

## Lokalisierte Fassungen

| Fassung | Beleg | Chance auf `localedata` mit 1104 Zeilen |
|---|---|---|
| Deutschland, Infogrames, STATRPCD/A, EAN 3546430019054 | http://redump.org/disc/54384/ (Daten-Track 721.038.528 B, SHA-1 `24b672cef1429b13742e5891eb15efde21010af8`, erzeugt 2001-10-29), https://ogdb.eu/index.php?section=game&gameid=15991 ("bereits auf 1.1 gepatcht", Text und Sprache deutsch) | hoch (für `ger`, ob auch `eng`: offen) |
| UK/Europa 2000, Microprose | http://redump.org/disc/128726/ (erzeugt 2000-10-27) | niedrig, Stand wie US-CD |
| UK-Neuauflage Infogrames Nov. 2001 | Snippet spong.com | mittel, unbelegt |
| Frankreich 20.12.2000 (Microprose) | Snippet MobyGames | unklar, ob übersetzt |
| Polen (CD Projekt) | gry-online.pl, nur Englisch | niedrig |
| Russische Bootlegs | archive.org `troopers_202101`: enthält `Addon/LOCALE/localedata.eng` mit 26.880 B vom 29.10.2000 (CD-Datei: 27.220 B) | niedrig, aber eine abweichende `localedata.eng` mit unbekannter Herkunft |

Demos (`TroopersLiteDemo.exe`, 63.714.816 B, Oktober/November 2000) liegen vor 1.1 und helfen nicht.

Unbekannt geblieben: ein Paket "STT_UK_11_nVidia" (einmal im Blog erwähnt).

## Was daraus folgt

1. Text-Fix: `localedata.eng` mit 1104 Zeilen selbst bauen. Quellen: Literale der 1.0- und 1.1-Exe an den Stellen, wo später `getter(n)` steht, plus vorhandene Zeilen der CD-Datei. Abgleich mit der deutschen CD, falls der Auftraggeber sie beschaffen kann.
2. Maus-Fix als Proxy-DLL (absoluter Cursor statt Rohdeltas, kein `SetCursorPos`, nicht exklusiv), siehe [testaufbau.md](testaufbau.md).
3. Kontakt zur OpenJPOG/OpenBarnyard-Community (Discord, Ghidra-Server) für Engine-Wissen.
