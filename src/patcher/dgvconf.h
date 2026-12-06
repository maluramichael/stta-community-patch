/* dgVoodoo.conf lesen und einzelne Werte ersetzen. Genutzt vom Launcher (schreibt Anzeigemodus und
   Skalierung) und von dinput.dll (liest die Skalierung, um den Cursor auf das Bild abzubilden).
   Ohne C-Laufzeit. Schlüssel stehen in dgVoodoo 2.8x je einmal in der Datei ("Key   = Wert"), die
   Abschnitte spielen deshalb keine Rolle. Fehlt ein Schlüssel, wird nichts angehängt. */
#ifndef DGVCONF_H
#define DGVCONF_H

/* Zeile, die mit key beginnt und nach Leerzeichen ein '=' hat. *vs/*ve: Wert ohne Leerzeichen am Rand.
   Rückgabe: Position hinter '=' oder -1. */
static long dgv_find(const char *buf, unsigned long len, const char *key, unsigned long *vs, unsigned long *ve)
{
    unsigned long i = 0, k, j;
    while (i < len) {
        for (k = 0; key[k] && i + k < len && buf[i + k] == key[k]; k++) {}
        if (!key[k]) {
            j = i + k;
            while (j < len && (buf[j] == ' ' || buf[j] == '\t')) j++;
            if (j < len && buf[j] == '=') {
                long eq = (long)(j + 1);
                j++;
                while (j < len && (buf[j] == ' ' || buf[j] == '\t')) j++;
                *vs = j;
                while (j < len && buf[j] != '\r' && buf[j] != '\n') j++;
                while (j > *vs && (buf[j - 1] == ' ' || buf[j - 1] == '\t')) j--;
                *ve = j;
                return eq;
            }
        }
        while (i < len && buf[i] != '\n') i++;
        i++;
    }
    return -1;
}

/* Wert von key nach out (höchstens cap-1 Zeichen, kleingeschrieben). 1 = gefunden. */
static int dgv_get(const char *buf, unsigned long len, const char *key, char *out, unsigned long cap)
{
    unsigned long vs, ve, n = 0;
    if (dgv_find(buf, len, key, &vs, &ve) < 0 || cap == 0) return 0;
    for (; vs < ve && n + 1 < cap; vs++, n++) out[n] = (buf[vs] >= 'A' && buf[vs] <= 'Z') ? (char)(buf[vs] + 32) : buf[vs];
    out[n] = 0;
    return 1;
}

/* Wert von key in buf (Länge *len, Platz cap) durch val ersetzen. 1 = ersetzt, 0 = Schlüssel fehlt
   oder kein Platz. */
static int dgv_set(char *buf, unsigned long *len, unsigned long cap, const char *key, const char *val)
{
    unsigned long vs, ve, vlen = 0, i, newlen;
    long eq = dgv_find(buf, *len, key, &vs, &ve);
    if (eq < 0) return 0;
    while (val[vlen]) vlen++;
    vs = (unsigned long)eq;   /* ab '=' neu schreiben: " wert" */
    newlen = *len - (ve - vs) + 1 + vlen;
    if (newlen > cap) return 0;
    if (newlen > *len) for (i = *len; i-- > ve;) buf[i + newlen - *len] = buf[i];
    else for (i = ve; i < *len; i++) buf[i - (*len - newlen)] = buf[i];
    buf[vs] = ' ';
    for (i = 0; i < vlen; i++) buf[vs + 1 + i] = val[i];
    *len = newlen;
    return 1;
}

/* Anzeigemodus des Launchers. Werte für dgVoodoo 2.8x (Doku: dege.fw.hu/dgVoodoo2/ReadmeGeneral,
   Kommentare in dgVoodoo.conf):
   - randlos = Fenster mit "borderless,fullscreensize": so groß wie der Monitor, Bild darin skaliert.
     "fake fullscreen" kann laut Doku nicht zentriert skalieren, deshalb nicht das.
   - scharf = ScalingMode centered + ImageScaleFactor 0 (größter ganzzahliger Faktor, Pixel verdoppelt),
     Rest schwarz. weich = stretched_ar, bilinear, Seitenverhältnis bleibt, Rest schwarz.
   - CaptureMouse an, Alt+Enter schaltet um (dinput.dll merkt sich den Modus).
   Rückgabe: Zahl der Schlüssel, die nicht gesetzt werden konnten. */
enum { MODE_WINDOW, MODE_BORDERLESS, MODE_FULLSCREEN };

static int dgv_apply_display(char *buf, unsigned long *len, unsigned long cap, int mode, int sharp)
{
    int missed = 0;
    missed += !dgv_set(buf, len, cap, "FullScreenMode", mode == MODE_FULLSCREEN ? "true" : "false");
    /* bei Vollbild unverändert: Alt+Enter aus randlos landet im Vollbild (Registry "Full Screen" = 1), randlos
       soll dann beim Zurückschalten erhalten bleiben */
    if (mode != MODE_FULLSCREEN)
        missed += !dgv_set(buf, len, cap, "WindowedAttributes", mode == MODE_BORDERLESS ? "borderless,fullscreensize" : "");
    missed += !dgv_set(buf, len, cap, "CenterAppWindow", "true");
    missed += !dgv_set(buf, len, cap, "KeepWindowAspectRatio", "true");
    missed += !dgv_set(buf, len, cap, "CaptureMouse", "true");
    missed += !dgv_set(buf, len, cap, "ScalingMode", sharp ? "centered" : "stretched_ar");
    missed += !dgv_set(buf, len, cap, "ImageScaleFactor", sharp ? "0" : "1");
    missed += !dgv_set(buf, len, cap, "Resampling", sharp ? "pointsampled" : "bilinear");
    missed += !dgv_set(buf, len, cap, "DisableAltEnterToToggleScreenMode", "false");
    return missed;
}

#endif
