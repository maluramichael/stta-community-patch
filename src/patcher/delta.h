/* Byte-Delta im bsdiff-Verfahren (Colin Percival), unkomprimiert, eigenes Containerformat.
   Erzeugt von tools/make_patch.py (bsdiff4.core.diff), angewendet hier ohne C-Laufzeit.

   Aufbau, alle Zahlen 32 Bit little endian:
     "STTADLT1"  neue_größe  anzahl_steuer  diff_länge  extra_länge
     anzahl_steuer x (x, y, z): x Bytes diff + alt addieren, y Bytes extra kopieren, z (vorzeichenbehaftet)
                                in der alten Datei springen
     diff-Bytes, extra-Bytes */
#ifndef DELTA_H
#define DELTA_H

#define DELTA_HEADER 24

static unsigned int delta_u32(const unsigned char *p)
{
    return (unsigned int)p[0] | ((unsigned int)p[1] << 8) | ((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
}

/* Größe der neuen Datei, 0 wenn kein gültiger Kopf */
static unsigned int delta_new_size(const unsigned char *d, unsigned int d_len)
{
    static const char magic[8] = { 'S','T','T','A','D','L','T','1' };
    int i;
    if (d_len < DELTA_HEADER) return 0;
    for (i = 0; i < 8; i++) if (d[i] != (unsigned char)magic[i]) return 0;
    return delta_u32(d + 8);
}

/* 1 bei Erfolg. out muss delta_new_size Bytes fassen. Prüft alle Grenzen, ein kaputtes Delta liefert 0. */
static int delta_apply(const unsigned char *old, unsigned int old_len,
                       const unsigned char *d, unsigned int d_len, unsigned char *out, unsigned int out_len)
{
    unsigned int n_ctrl, diff_len, extra_len, i, k;
    const unsigned char *ctrl, *diff, *extra;
    unsigned int new_pos = 0, diff_pos = 0, extra_pos = 0;
    long long old_pos = 0;
    if (delta_new_size(d, d_len) != out_len) return 0;
    n_ctrl = delta_u32(d + 12);
    diff_len = delta_u32(d + 16);
    extra_len = delta_u32(d + 20);
    if (n_ctrl > (d_len - DELTA_HEADER) / 12) return 0;
    ctrl = d + DELTA_HEADER;
    diff = ctrl + n_ctrl * 12;
    if (diff_len > d_len - DELTA_HEADER - n_ctrl * 12) return 0;
    extra = diff + diff_len;
    if (extra_len != d_len - DELTA_HEADER - n_ctrl * 12 - diff_len) return 0;
    for (i = 0; i < n_ctrl; i++) {
        unsigned int x = delta_u32(ctrl + i * 12), y = delta_u32(ctrl + i * 12 + 4);
        int z = (int)delta_u32(ctrl + i * 12 + 8);
        if (x > out_len - new_pos || x > diff_len - diff_pos) return 0;
        for (k = 0; k < x; k++) {
            long long o = old_pos + k;
            unsigned char base = (o >= 0 && o < (long long)old_len) ? old[o] : 0;
            out[new_pos + k] = (unsigned char)(diff[diff_pos + k] + base);
        }
        new_pos += x; diff_pos += x; old_pos += x;
        if (y > out_len - new_pos || y > extra_len - extra_pos) return 0;
        for (k = 0; k < y; k++) out[new_pos + k] = extra[extra_pos + k];
        new_pos += y; extra_pos += y;
        old_pos += z;
    }
    return new_pos == out_len;
}

#endif
