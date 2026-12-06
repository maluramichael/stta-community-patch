/* Entscheidungen zu Mausfang, Alt+Enter und Bildlage als reine Funktionen: dinput.c wendet sie an,
   test_sttafix.c prüft sie ohne Fenster und ohne die echte Maus (Playbook, Abschnitt 22). */
#ifndef INPUT_RULES_H
#define INPUT_RULES_H
#include <windows.h>
#include "cursor_map.h"
#include "dgvconf.h"

/* Nachrichten, bei denen der Cursor sofort frei sein muss */
static int releases_capture(UINT msg, WPARAM wp)
{
    return (msg == WM_ACTIVATEAPP && !wp) || msg == WM_KILLFOCUS || (msg == WM_ACTIVATE && LOWORD(wp) == WA_INACTIVE) ||
           msg == WM_ENTERSIZEMOVE;
}

/* Alt+Enter, erster Anschlag: Alt gedrückt (Bit 29), keine Wiederholung (Bit 30) */
static int is_alt_enter(UINT msg, WPARAM wp, LPARAM lp)
{
    return msg == WM_SYSKEYDOWN && wp == VK_RETURN && (lp & (1 << 29)) != 0 && (lp & (1 << 30)) == 0;
}

/* randlos oder Vollbild: Fenster deckt den Bildschirm ab */
static int covers_screen(const RECT *w, int screen_w, int screen_h)
{
    return w->left <= 0 && w->top <= 0 && w->right >= screen_w && w->bottom >= screen_h;
}

/* armed: im Fenster wurde ins Bild geklickt. covers: randlos/Vollbild, dann ohne Klick. */
static int capture_wanted(int background, int foreground, int iconic, int armed, int covers)
{
    return !background && foreground && !iconic && (armed || covers);
}

/* Wo das Bild liegt, folgt aus der dgVoodoo.conf (cursor_map.h, image_rect) */
static int dgv_fit(const char *buf, unsigned long len)
{
    char v[32];
    int factor0 = dgv_get(buf, len, "ImageScaleFactor", v, sizeof v) && v[0] == '0' && v[1] == 0;
    if (!dgv_get(buf, len, "ScalingMode", v, sizeof v)) return FIT_STRETCH;
    if (lstrcmpA(v, "centered") == 0) return factor0 ? FIT_INTEGER : FIT_CENTER;
    if (lstrcmpA(v, "stretched_ar") == 0 || lstrcmpA(v, "centered_ar") == 0) return FIT_ASPECT;
    return FIT_STRETCH;
}

#endif
