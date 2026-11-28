# Fix: Absturz der Zeitmessung c0000095 (Stand 28.11.2026)

## Fehler

Beim Start misst das Spiel den CPU-Takt (`[BTPROFILE]: CPU Speed=%dMHZ`). Die Funktion liegt in 1.1 bei `0x534090`, im Nvidia-Stand bei `0x534830`, 0x81 Bytes, in beiden Fassungen byte-gleich (1.0: `0x533a10`, nur andere Import-Adressen):

```
QueryPerformanceFrequency(&freq)          ; 0 bei Fehler
QueryPerformanceCounter(&q0); t0 = rdtsc
Sleep(10)
QueryPerformanceCounter(&q1); t1 = rdtsc
0x534898  mov eax, [tsc_delta_lo]
0x53489b  mov ebx, [freq_lo]
0x53489e  imul ebx                ; edx:eax = tsc_delta * freq, vorzeichenbehaftet, 32x32 Bit
0x5348a0  mov ecx, [qpc_delta_lo]
0x5348a3  div ecx                 ; eax = edx:eax / qpc_delta, Quotient muss in 32 Bit passen
```

Das Ergebnis sind TSC-Ticks pro Sekunde. Es landet in `0x5bca68` (Nvidia) und wird nur für die Profiler-Ausgabe genutzt (`[BTPROFILE]`, Durchschnittszeiten), nicht für die Spielzeit.

`div` löst `STATUS_INTEGER_OVERFLOW` (c0000095) aus, wenn der Quotient nicht in 32 Bit passt. Das passiert in zwei Fällen:

1. **QPC-Frequenz über 2³¹.** Unter Windows XP liefert `QueryPerformanceFrequency` auf vielen Rechnern den TSC-Takt (Pentium 4 mit 3,2 GHz: 3.200.000.000). `imul` liest das als negative Zahl, das 64-Bit-Produkt wird riesig, der Quotient läuft über. Das ist der Absturz auf dem XP-Testrechner. Workaround dort: `/usepmtimer` in `boot.ini`, dann ist QPC 3.579.545 Hz.
2. **TSC-Takt über 4,29 GHz** (2³² Hz). Dann passt schon das richtige Ergebnis nicht in 32 Bit. Windows 10/11 liefert zwar 10 MHz als QPC-Frequenz, aber CPUs mit mehr als 4,29 GHz TSC-Takt stürzen trotzdem ab. Vermutung, auf dem Testrechner (Windows 11) (3,39 GHz) nicht nachstellbar.

## Fix

In der Proxy-`dinput.dll` (`src/dinput-proxy`): Sprung am Anfang der Funktion auf `cpu_speed_hook`. Die misst genauso (QPC, `rdtsc`, `Sleep(10)`), rechnet aber vorzeichenlos in 64 Bit, zerlegt die Multiplikation gegen 64-Bit-Überlauf und begrenzt das Ergebnis auf `0xFFFFFFFF` (`cpu_speed.h`). Gepatcht wird nur, wenn alle 0x81 Bytes der Originalfunktion stimmen. `sttafix.log` meldet "Zeitmessung ersetzt" und den gemessenen Wert.

Tests (`ctest`, `test_sttafix.c`): Windows-10/11-Fall (QPC 10 MHz), XP-Fall (QPC 3,2 GHz), PM-Timer-Fall (3,579545 MHz), 5 GHz TSC (begrenzt statt Absturz), Messung ohne QPC-Differenz.

## Nachweis auf dem Testrechner (Windows 11)

Testrechner liefert 10 MHz als QPC-Frequenz, der Fehler tritt dort nicht auf. Deshalb wird ein XP-Rechner simuliert: `tools/frida-fake-qpc.js` ersetzt `kernel32!QueryPerformanceFrequency` (3.200.000.000 Hz) und `QueryPerformanceCounter` (echte Zeit, um Faktor 320 hochskaliert) für den ganzen Prozess.

| Lauf | Ergebnis |
|---|---|
| Nvidia-Stand ohne `dinput.dll`, simulierte QPC 3,2 GHz | Ausnahme "arithmetic" bei `0x5348a3` (`div ecx`), Teiler ist die QPC-Differenz von rund 32 Mio., also Divisionsüberlauf. Das Spiel kommt nicht über die Messung hinaus. |
| Nvidia-Stand mit `dinput.dll`, gleiche Simulation | `sttafix.log`: "CPU-Takt gemessen: QPC-Frequenz 3200000000 Hz, Ergebnis 3395401818 Hz" (Beasts TSC-Takt 3,39 GHz). Spiel läuft bis ins Hauptmenü ([Bild](bilder/zeitmessung-xp-simuliert-mit-fix.png)). |

Ohne Simulation (QPC 10 MHz) misst die DLL auf dem Testrechner (Windows 11) 3.393.649.802 Hz, wie das Original (`CPU Speed=3393MHZ` im `btlog.log`).

auf dem XP-Testrechner (XP SP3, Pentium 4 3,2 GHz) läuft die DLL seit Karte #3054 ([patcher.md](patcher.md#test-auf-XP-Testrechner-echtes-windows-xp)): "Zeitmessung ersetzt", QPC 3.579.545 Hz, Ergebnis 3.214.465.965 Hz. Dort steht aber noch `/usepmtimer` in `boot.ini`, die Original-Messung wäre damit auch nicht abgestürzt.

Danach auf Wunsch `/usepmtimer` aus der `boot.ini` vom XP-Testrechner entfernt (Stand wie `boot.ini.bak-20261120`, die Fassung mit Schalter liegt als `boot.ini.xpctl-bak` daneben) und neu gestartet. Jetzt der echte Absturzfall: `sttafix.log` meldet "QPC-Frequenz 3214510000 Hz, Ergebnis 3214503757 Hz". Die Frequenz liegt über 2³¹, die Original-Messung wäre an `div` gescheitert. Mit der DLL läuft das Spiel bis ins Hauptmenü, der Auftraggeber hat am Rechner das Optionsmenü mit allen Texten geöffnet. Der Workaround `/usepmtimer` ist damit überflüssig.

Nicht gemacht: Gegenprobe ohne DLL auf dem XP-Testrechner (der Auftraggeber spielte gerade). Den Absturz ohne Fix belegt die Simulation oben.
