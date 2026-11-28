# Ausgangslage (Stand 28.11.2026)

## Dateien auf dem Server

`/tank/games/pc/Starship Troopers Terran Ascendancy (2000)/` (SMB: `\\<XP-Testrechner>\games\pc\...`):

| Pfad | Inhalt |
|---|---|
| `troopers.iso` | Original-CD, englisch, 13.10.2000 (Exe-Version 1.0.0.1) |
| `Starship_Troopers_Terran_Ascendancy_Patch_1_1/` | offizieller Patch 1.1 (21.11.2000) |
| `Starship_Troopers_Terran_Ascendancy_Nvidia_Patch/` | Nvidia-Patch (29.10.2001): StarshipTroopers.exe, D3D.dll, FONTS |
| `Mods/` | dgVoodoo2 |
| `no_cd_version_1.1/` | NoCD-Crack, nicht verwenden |
| `LIESMICH.txt`, Handbuch-PDF | |

## Was auf dem XP-Testrechner (Windows XP SP3, P4 3,2 GHz, GeForce 7800 GTX) passiert ist

Installiert in `C:\Games` (Ordner `stta`), gestartet per Image-Mount. Backups dort: `stta\orig-1.0`, `stta\patch-1.1`, `stta\patch-nvidia`.

1. **Absturz beim Start, c0000095 (Integer-Divisionsüberlauf)** in der Zeitmessung, bei 1.0 und 1.1. Ursache: Das Spiel misst den CPU-Takt mit `imul` auf die QueryPerformanceFrequency. Auf dem P4 liefert QPC ohne Schalter den TSC-Takt (3,2 GHz, größer als 2^31), das Ergebnis läuft über. Workaround: `/usepmtimer` in `boot.ini`, dann ist QPC 3.579.545 Hz. Kandidat für einen echten Fix im Code.
2. **Access Violation im Menü** in `D3D!SPPD_RenderFVFPolygonPhysical` mit Patch 1.1. Behoben durch den Nvidia-Patch (Exe + D3D.dll + FONTS).
3. **Mit dem Nvidia-Patch fehlen Texte**: Optionsmenü, Einheitenbeschreibungen, Ladebildschirm. Bekannte Einschränkung laut PCGamingWiki. Das ist der Hauptfehler, den dieser Patch beheben soll.
4. Der "Hybrid-Patch" aus dem MUZBOZ-Blog (1.0-Exe + 1.1-D3D.dll) hängt auf der 7800 GTX im Menü.
5. Falsche Spur, zurückgenommen: `locale\localedata.ger` durch `localedata.eng` ersetzen. Die deutsche Windows-Locale lädt zwar `localedata.ger` (auf der englischen CD nur ein 9,9-KB-Platzhalter), die fehlenden Texte kommen aber vom Nvidia-Patch.
6. CD-Autorun klaut dem Vollbild-D3D den Fokus (auf dem XP-Testrechner per Policy für G: abgeschaltet). Kein Thema für den Patch, aber im Hinterkopf behalten.

## Offene Fragen

- Was genau ändert der Nvidia-Patch gegenüber 1.1 (Exe, D3D.dll, FONTS)? Warum verschwinden dadurch Texte?
- Lässt sich der Textfehler im Nvidia-Stand beheben, oder lässt sich umgekehrt der Absturz in 1.1 beheben?
- Läuft das Spiel auf Windows 10/11 (Testrechner, Windows 11) nativ oder nur mit dgVoodoo2, und zeigt es dort dieselben Fehler?
