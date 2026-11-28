# Dateien und Hashes (Stand 28.11.2026)

Alle Hashes SHA256. Quelle: Server `/tank/games/pc/Starship Troopers Terran Ascendancy (2000)/`. Die 1.0-Dateien stammen aus den InstallShield-Archiven der CD (`data1.hdr`/`data1.cab`/`data2.cab`, entpackt mit unshield 1.5.1, Gruppe `Program Files`). Datum = Änderungsdatum der Datei auf dem Server bzw. im Cab, PE-Zeit = `TimeDateStamp` im PE-Header.

## CD

| Datei | Größe | SHA256 |
|---|---:|---|
| `troopers.iso` (ISO9660, erstellt 13.10.2000 20:46) | 522461184 | `5f725c96bbcb3cc285e126c6e2dff8f9fc96bb02a0805be3664b9d5557ae66dc` |

## Version 1.0 (CD, 13.10.2000)

| Datei | Größe | PE-Zeit (UTC) | SHA256 |
|---|---:|---|---|
| `StarshipTroopers.exe` | 1814528 | 2000-10-13 15:04:09 | `b4edfd881b480689a8eb35f584d8f925fed08f3336acc78a2be9f8faae5523b2` |
| `D3D.dll` | 208896 | 2000-10-13 15:01:40 | `1a48209613ce9ab5c0ab1f6412433031b32b00dcc75027f3d56a67817117d44d` |
| `fmod.dll` | 74240 | | `85de4db996f2378f9e7e6178382387b9dbbb052ac7353da35da6855cc3c26a72` |
| `fonts/font.b2d` | 35646 | | `f4bc8f010a9eb4d2daa701281e852c103dcbbb2e6adf367866580dd47b4a61f9` |
| `fonts/fonts.b2d` | 16658 | | `23228f242e5aa57927ba978551ac87b2fb94baffcccf7604565f31407f178155` |
| `locale/localedata.eng` | 27220 | | `ce58b4475d5f406647d21b8576366089774bf9c9f44c69cc32f96f021e232146` |
| `locale/localedata.fre`, `.ger`, `.spa` (identisch, nur leere `lineN=`) | 9929 | | `7ff9764fa67571dd174e034d0b73bd077a3ffaa0de2ad7d0c37222734c019c55` |

## Patch 1.1 (21.11.2000)

| Datei | Größe | Datum | PE-Zeit (UTC) | SHA256 |
|---|---:|---|---|---|
| `StarshipTroopers.exe` | 1798144 | 2000-11-21 16:21 | 2000-11-21 05:21:38 | `9681f2041499859391fdac0d40a11c4ff7ed85f4d5b584b487e833cb0976889e` |
| `D3D.dll` | 208896 | 2000-11-21 15:28 | 2000-11-21 04:28:01 | `f426e14e4fe1709f8ba2b0f20695bc0dc0d1852d4357f511cf2f6d1a20e1e5c3` |
| `FONTS/Fonts_eng.b2d` | 24183 | 2000-10-27 13:41 | | `198a2647989cd808fd3006ca14a54a20d2030680c67c0f6804eb26c03a257845` |
| `FONTS/Fonts_ger.b2d` | 26241 | 2000-10-30 16:11 | | `5837736f0c84c9bd33310adc81fae4d1c8cee78e181f81952655b19e175bea47` |
| `FONTS/Textures/font.ppm` | 262229 | 2000-10-26 15:46 | | `f8bc9edc0c8b8d7515b82a3e235bab4c4b7e4f0b1a35ea9f5bbb525a2b2810d7` |
| `FONTS/Textures/fonts.ppm` | 262229 | 2000-10-23 16:02 | | `92802b2648d0ca00670f2cb18d515dab7146bb5573b83d30841f21854a149480` |
| `FONTS/Textures/verdana.ppm` | 262229 | 2000-10-26 15:46 | | `4d39c04d6780662eb5a9116b7483c60d32848122cb48cf65bebfbf7a517f78a4` |
| `readme.txt` | 477 | 2000-11-21 15:58 | | `8a21305fc8f204e25bb8f7ba61075bd647f033562a91d4222ecdd8ac23c384fe` |

`btlog.log` im Patch-Ordner ist kein Teil des Patches: ein Log, das die 1.1-Exe 2023 auf einem anderen Rechner beim Start dort angelegt hat.

## Nvidia-Patch (29.10.2001)

| Datei | Größe | Datum | PE-Zeit (UTC) | SHA256 |
|---|---:|---|---|---|
| `StarshipTroopers.exe` | 1798144 | 2001-10-29 20:44 | 2001-10-29 09:44:03 | `e0a4c8ad40ab6b36024c711c39f16ddb7f3534f70324f4f25ecf74b35dc9c74e` |
| `D3D.dll` | 208896 | 2001-10-29 20:24 | 2001-10-29 09:24:03 | `47da49497be2f0c0688411e01936e530beefc0e3284002c22ed639b109168faa` |
| `FONTS/*` | | | | identisch mit Patch 1.1 (alle fünf Hashes gleich) |
| `README.TXT` | 608 | 2001-11-08 10:03 | | `116f7783921840c1682009daeb06937b8b69cafcbd8df5716cf027644232ea5f` |

Die README des Nvidia-Patches nennt nur `StarshipTroopers.exe` und `D3D.dll`. Der Ordner `FONTS` ist byte-gleich mit dem aus Patch 1.1. Die 1.1- und die Nvidia-Exe laden `Fonts/Fonts_<sprache>.b2d` (siehe [patches.md](patches.md)), die 1.0-Exe kennt diesen Ordner nicht. Ob er zum offiziellen Nvidia-Download gehörte oder beim Archivieren dazugelegt wurde, ist offen.

Die PE-Zeiten liegen jeweils genau elf Stunden vor dem Dateidatum. Vermutung, nicht verifiziert: Das Dateidatum ist Ortszeit in Melbourne (Blue Tongue, Sommerzeit UTC+11).
