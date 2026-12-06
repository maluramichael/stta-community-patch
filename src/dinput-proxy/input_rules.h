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

/* randlos oder Vollbild: Fenster deckt seinen Monitor ab */
static int covers_rect(const RECT *w, const RECT *monitor)
{
    return w->left <= monitor->left && w->top <= monitor->top && w->right >= monitor->right && w->bottom >= monitor->bottom;
}

/* armed: im Fenster wurde ins Bild geklickt. covers: randlos/Vollbild, dann ohne Klick. */
static int capture_wanted(int background, int foreground, int iconic, int armed, int covers)
{
    return !background && foreground && !iconic && (armed || covers);
}

/* Klick während eines Films: Das Original bricht nur mit Esc und Leertaste ab. msg ist die Nachricht an den
   Filmbildschirm (1 anlegen, 8 je Bild). Rückgabe 1 = Film jetzt abbrechen. Klicks von vor dem Film zählen
   nicht, und ein Klick wirkt genau einmal. */
static int movie_click_skips(unsigned msg, int *clicked)
{
    int skip = msg == 8 && *clicked;
    if (msg == 1 || msg == 8) *clicked = 0;
    return skip;
}

/* -skipintro auf der Kommandozeile des Spiels (strstr wie das Original bei seinen Schaltern) */
static int has_skip_intro(const char *cmdline)
{
    static const char want[] = "-skipintro";
    int i;
    for (; *cmdline; cmdline++) {
        for (i = 0; want[i] && cmdline[i] == want[i]; i++) {}
        if (!want[i]) return 1;
    }
    return 0;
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
