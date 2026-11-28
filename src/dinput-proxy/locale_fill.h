/* Ersatz für leere localedata-Zeilen ab 1002 (fehlen in der englischen CD-Fassung). */
#ifndef LOCALE_FILL_H
#define LOCALE_FILL_H

#include <stddef.h>
#include "locale_eng_extra.h"

/* loaded: was das Spiel aus localedata geladen hat (NULL oder "" = fehlt). Liefert loaded, wenn dort
   Text steht, sonst unseren englischen Text für die Zeile, sonst loaded unverändert. */
static const char *locale_fill(const char *loaded, int line)
{
    if (loaded && loaded[0]) return loaded;
    if (line >= LOCALE_EXTRA_FIRST && line < LOCALE_EXTRA_FIRST + LOCALE_EXTRA_COUNT) {
        const char *extra = locale_eng_extra[line - LOCALE_EXTRA_FIRST];
        if (extra) return extra;
    }
    return loaded;
}

#endif
