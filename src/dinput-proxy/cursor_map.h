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

#endif
