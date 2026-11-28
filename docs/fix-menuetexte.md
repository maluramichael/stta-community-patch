# Fix: fehlende Menütexte (Stand 28.11.2026)

## Ursache

Ab Patch 1.1 holt die Exe viele Menütexte aus `locale/localedata.<sprache>` per Zeilennummer. Die Exe hat die Zeilenzahl fest eingebaut (1.1: 1055, Nvidia: 1104), die englische CD-Datei endet bei `line1001`. Alle Zeilen ab 1002 werden leer geladen und als leerer Text gezeichnet. Herleitung und Adressen: [patches.md](patches.md). Gegenprobe mit Platzhaltern im Spiel: [testaufbau.md](testaufbau.md).

## Umsetzung

In der Proxy-`dinput.dll` (`src/dinput-proxy`), die schon den Maus-Fix enthält. Gründe:

- Keine Spieldatei wird verändert, weder Exe noch `localedata.eng`. DLL entfernen macht alles rückgängig.
- Der Spieler braucht nur eine Datei.
- Steht in `localedata.eng` doch Text (zum Beispiel aus einer vollständigeren Fassung oder einer Übersetzung), hat die Datei Vorrang.

Die DLL ersetzt den Locale-Getter der Exe (`const char *getter(int zeile)`, Nvidia `0x401730`, 1.1 `0x401720`, in beiden Fassungen byte-gleich: `call aktueller_eintrag; mov eax,[eax+0xc]; mov ecx,[esp+4]; mov eax,[eax+ecx*4]; ret`) durch einen Sprung auf `locale_get_hook`. Die liest wie das Original den Eintrag aus dem Puffer und gibt bei leerer Zeile ab 1002 unseren Text zurück (`locale_fill.h`). Gepatcht wird nur, wenn die 16 Bytes des Getters stimmen.

Die Texte stehen in [`src/dinput-proxy/locale_eng_extra.txt`](../src/dinput-proxy/locale_eng_extra.txt), `tools/gen_locale_table.py` erzeugt daraus `locale_eng_extra.h`. Mit `STTAFIX_TEXT=0` bleibt der Text-Fix aus (für Vergleichsbilder).

Die Karte nannte als Alternativen, den Textausgabe-Pfad zu reparieren (Fonts, Render-State) oder auf 1.1 zurückzubauen. Beides ist nach der Analyse unnötig: Fonts und Darstellung sind in Ordnung, es fehlt nur der Text.

## Woher die Texte kommen

`tools/recover_strings.py` richtet für jeden Getter-Aufruf der neueren Exe die Befehlsfolge mit der älteren Exe aus und liest das Literal, das dort an derselben Stelle übergeben wurde:

- Zeilen 1004 bis 1054: aus der 1.0-Exe (1.0 → 1.1)
- Zeilen 1055 bis 1077: aus der 1.1-Exe (1.1 → Nvidia)

Wo der Code sich wiederholt (Optionsmenü, Trooper-Profil) liefert die Ausrichtung mehrdeutige Treffer. Dort wurden beide Fassungen der Reihe nach verglichen (String-Pushes in 1.0 gegen Zeilennummern in 1.1). Sonderfälle von Hand am Disassembly geprüft:

| Zeile | Text | Beleg |
|---|---|---|
| 1018 / 1019 | Yes / No | 1.0 `0x527577`: `cmp [ebx+0x50],1` wählt `"Yes"`/`"No"`, 1.1 `0x527837` an derselben Stelle 1018/1019 |
| 1061 / 1062 | Retry / Retries | 1.1 `0x51fd29`: `"Retry"` bei 1, sonst `"Retries"`, Nvidia `0x5200be` an derselben Stelle 1061/1062, eingesetzt in 1006 "%d %s Used Lieutenant!" |
| 1058 | Upgrades | Folge im Debriefing: 1.1 "Trooper Stats", "Upgrades", "Mission Debriefing", Nvidia 1057, 1058, 1060 |
| 1059 | Mission Briefing | 1.1 nutzt das Literal bei `0x51d152`, Nvidia fragt an der entsprechenden Stelle `0x51d400` Zeile 1059 ab |
| 1065 | Saved! | Literal fehlt in der Nvidia-Exe, die Ausrichtung zeigt genau auf das Literal in 1.1 (`0x525bd7`) |
| 1077 | Xenograph | Literal in 1.1 an zwei Stellen, in Nvidia nur noch an einer. Die andere Stelle (Nvidia `0x51dcfa`) fragt jetzt Zeile 1077 ab |

Zeilen 1002, 1003 und 1078 bis 1103 fragt keine der beiden Exes ab (weder direkt noch über berechnete Indizes, die Basiswerte der berechneten Abfragen liegen alle unter 1002). Sie bleiben leer.

Die vollständige Liste steht in `locale_eng_extra.txt`, ebenso die Schreibweise der Originale (`"Flight Path Verfication...."` mit Tippfehler, `" Holding a %s as a primary weapon."` mit führendem Leerzeichen). Die Texte bleiben wie im Original.

## Nachweis

Nvidia-Stand, Testrechner (Windows 11, dgVoodoo2 im Fenster), links `STTAFIX_TEXT=0`, rechts mit Fix. Bedient ohne echte Maus über den Test-Modus der DLL (`STTAFIX_TEST=1`).

| Stelle | ohne Fix | mit Fix |
|---|---|---|
| Optionsmenü | ![](bilder/nvidia-optionen-ohne-text.png) | ![](bilder/nvidia-optionen-mit-fix.png) |
| Einheitenbeschreibung (Trooper Profile, Tooltip "Unit Description") | ![](bilder/nvidia-trooper-profil-ohne-text.png) | ![](bilder/nvidia-trooper-profil-mit-fix.png) |
| Ladebildschirm | ![](bilder/nvidia-laden-ohne-text.png) | ![](bilder/nvidia-laden-mit-fix.png) |
| Missionsbriefing | ![](bilder/nvidia-briefing-ohne-text.png) | ![](bilder/nvidia-briefing-mit-fix.png) |
| Neues Spiel | ![](bilder/nvidia-neues-spiel-ohne-text.png) | ![](bilder/nvidia-neues-spiel-mit-fix.png) |

Im laufenden Spiel gesehen: 1007, 1008 bis 1026 (Optionsmenü komplett), 1030, 1031 (Training), 1032 bis 1043, 1064 (Trooper-Profil), 1054 (Ladebildschirm), 1055, 1056, 1059, 1075, 1076 (Briefing), 1066 (Laden), 1071 bis 1074 (Neues Spiel). Die übrigen Zeilen (Debriefing, Beförderung, Dropbay-Meldungen 1044 bis 1053 beim Missionsstart, Speichern) sind aus dem Code zugeordnet, aber noch nicht im Bild bestätigt.

Mit 1.1 gilt derselbe Fix (Zeilen bis 1054), die DLL erkennt beide Exes. Im Optionsmenü geprüft: [ohne Fix](bilder/v11-optionen-ohne-text.png), [mit Fix](bilder/v11-optionen-mit-fix.png).

## Offen

- Bestätigung der restlichen Zeilen im Bild (Debriefing nach einer Mission, Beförderung, Speichern).
- Andere Sprachen: Die DLL liefert für leere Zeilen ab 1002 immer Englisch. Für eine deutsche Fassung mit vollständiger `localedata.ger` greift das nicht, weil dort Text steht.
