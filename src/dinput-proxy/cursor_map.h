/* Abbildung Windows-Cursor (Client-Koordinaten des Spielfensters) auf den Cursorbereich des Spiels. */
#ifndef CURSOR_MAP_H
#define CURSOR_MAP_H

/* client_x/y: Cursor relativ zur Client-Fläche, client_w/h: Größe der Client-Fläche,
   min_x/y und size_w/h: Cursorbereich des Spiels (BTINPUT-Felder 0xab..0xae).
   Ergebnis liegt immer in [min, min + size - 1]. */
static void cursor_map(int client_x, int client_y, int client_w, int client_h,
                       int min_x, int min_y, int size_w, int size_h, int *out_x, int *out_y)
{
    long long x, y;
    if (client_w <= 0) client_w = 1;
    if (client_h <= 0) client_h = 1;
    if (size_w <= 0) size_w = 1;
    if (size_h <= 0) size_h = 1;
    x = (long long)client_x * size_w / client_w;
    y = (long long)client_y * size_h / client_h;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x > size_w - 1) x = size_w - 1;
    if (y > size_h - 1) y = size_h - 1;
    *out_x = min_x + (int)x;
    *out_y = min_y + (int)y;
}

/* Wo im Client das Spielbild liegt, wenn der Wrapper (dgVoodoo) es skaliert: Die Client-Fläche ist bei
   randlosem Fenster und Vollbild so groß wie der Monitor, das Bild darin zentriert mit schwarzen Rändern.
   dgVoodoo rechnet GetCursorPos/GetClientRect dabei nicht um (gemessen 05.12.2026), also muss der Cursor
   auf dieses Rechteck abgebildet werden. Gleiche Regeln wie dgVoodoo:
     FIT_STRETCH  ganze Fläche (ScalingMode stretched/unspecified, Verhalten bis 0.2.0)
     FIT_ASPECT   größtes Rechteck mit Seitenverhältnis des Spiels (stretched_ar, centered_ar)
     FIT_INTEGER  größter ganzzahliger Faktor, der passt, mindestens 1 (centered + ImageScaleFactor 0)
     FIT_CENTER   ungeskaliert in der Mitte (centered + ImageScaleFactor 1)
   Ein Fenster in Spielgröße oder ein ganzzahliges Vielfaches davon ergibt in jedem Modus die ganze Fläche. */
enum { FIT_STRETCH, FIT_ASPECT, FIT_INTEGER, FIT_CENTER };

static void image_rect(int mode, int game_w, int game_h, int client_w, int client_h, int *x, int *y, int *w, int *h)
{
    long long rw = client_w, rh = client_h;
    if (game_w > 0 && game_h > 0 && client_w > 0 && client_h > 0) {
        if (mode == FIT_ASPECT) {
            if ((long long)client_w * game_h <= (long long)client_h * game_w) {
                rh = ((long long)client_w * game_h + game_w / 2) / game_w;
            } else {
                rw = ((long long)client_h * game_w + game_h / 2) / game_h;
            }
        } else if (mode == FIT_INTEGER || mode == FIT_CENTER) {
            int k = client_w / game_w < client_h / game_h ? client_w / game_w : client_h / game_h;
            if (mode == FIT_CENTER || k < 1) k = 1;
            rw = (long long)game_w * k;
            rh = (long long)game_h * k;
        }
    }
    *w = (int)rw;
    *h = (int)rh;
    *x = (client_w - *w) / 2;
    *y = (client_h - *h) / 2;
}

#endif
