/* CPU-Takt (TSC-Ticks pro Sekunde) aus einer kurzen Messung gegen QueryPerformanceCounter, ohne Überlauf.
   Das Original rechnet imul (vorzeichenbehaftet, 32x32 Bit) und div (64/32 Bit) und stürzt mit
   STATUS_INTEGER_OVERFLOW (c0000095) ab, sobald die QPC-Frequenz über 2^31 liegt (XP mit TSC als QPC)
   oder das Ergebnis nicht in 32 Bit passt (TSC über 4,29 GHz). */
#ifndef CPU_SPEED_H
#define CPU_SPEED_H

typedef unsigned long long u64;

/* tsc_delta: TSC-Ticks während der Messung, qpc_freq: QueryPerformanceFrequency,
   qpc_delta: QPC-Ticks während der Messung. Ergebnis: Ticks pro Sekunde, begrenzt auf 0xFFFFFFFF
   (das Spiel speichert 32 Bit), 0 bei unbrauchbarer Messung. */
static unsigned int cpu_speed_hz(u64 tsc_delta, u64 qpc_freq, u64 qpc_delta)
{
    u64 whole, rest, hz;
    if (qpc_delta == 0 || qpc_freq == 0) return 0;
    /* tsc_delta * qpc_freq / qpc_delta, in zwei Teilen gegen 64-Bit-Überlauf */
    whole = tsc_delta / qpc_delta;
    rest = tsc_delta % qpc_delta;
    if (whole != 0 && qpc_freq > 0xFFFFFFFFULL * 4 / whole) return 0xFFFFFFFFu;
    hz = whole * qpc_freq;
    if (rest != 0 && qpc_freq > (~0ULL) / rest) {
        /* rest * qpc_freq passt nicht in 64 Bit: Genauigkeit des Rests ist hier egal */
        hz += (rest / 1024) * qpc_freq / (qpc_delta / 1024 + 1);
    } else {
        hz += rest * qpc_freq / qpc_delta;
    }
    return hz > 0xFFFFFFFFULL ? 0xFFFFFFFFu : (unsigned int)hz;
}

#endif
