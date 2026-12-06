/*
 * STTA Community Patch: Proxy für DINPUT.dll (Starship Troopers: Terran Ascendancy).
 *
 * Die Exe importiert aus DINPUT.dll nur DirectInputCreateEx. Diese DLL liegt im Spielordner, reicht den
 * Aufruf an die System-dinput.dll weiter und patcht beim Laden die Maus-Behandlung der Exe im Speicher:
 *
 *  1. Absoluter Cursor: Das Spiel baut seinen Cursor aus rohen DirectInput-Deltas (auf heutigen Mäusen
 *     hunderte Pixel pro Pixel). Nach jedem Lesen der Maus setzen wir den Spielcursor auf die Position
 *     des Windows-Cursors im Spielfenster.
 *  2. Kein SetCursorPos: Das Spiel setzt den Windows-Cursor sonst ständig in die Fenstermitte.
 *  3. Maus und Tastatur nicht exklusiv (nur im Vordergrund), damit das Spiel Maus und Tastatur nicht
 *     komplett an sich reißt.
 *  4. Fehlende Menütexte: Ab 1.1 liest die Exe Menütexte aus localedata.<sprache>, Zeile 1002 und höher
 *     fehlen aber in der englischen CD-Datei. Der Locale-Getter wird ersetzt: Ist eine Zeile ab 1002
 *     leer, kommt unser englischer Text (locale_eng_extra.txt). Steht in der Datei etwas, gilt die Datei.
 *  5. Zeitmessung beim Start: Die CPU-Takt-Messung rechnet mit imul/div in 32 Bit und stürzt mit
 *     c0000095 ab, wenn QueryPerformanceFrequency über 2^31 liegt (XP mit TSC als QPC) oder der TSC
 *     über 4,29 GHz taktet. Ersetzt durch eine überlauffreie Rechnung (cpu_speed.h).
 *
 *  6. Anzeige mit dgVoodoo (liest dgVoodoo.conf im Spielordner): Cursor auf das skalierte Bild statt auf
 *     die ganze Client-Fläche abbilden (schwarze Ränder), Maus im Bild einfangen (randlos/Vollbild sofort,
 *     im Fenster nach einem Klick, frei bei Fokusverlust), Alt+Enter-Modus in der Registry merken,
 *     Prozess DPI-bewusst. Siehe docs/anzeige.md.
 *
 *  7. Intro-Filme: Klick bricht einen laufenden Film ab (das Original kann nur Esc und Leertaste), und der
 *     Schalter -skipintro wirkt wie das originale "nomovies".
 *
 * Gepatcht wird nur, wenn an allen Stellen die erwarteten Bytes stehen (bekannte Exe 1.1 oder Nvidia).
 * Sonst bleibt alles unverändert. Protokoll: sttafix.log im Spielordner.
 *
 * Mit STTAFIX_TEXT=0 bleibt der Text-Fix aus (Vergleichsbilder, Fehlersuche).
 *
 * STTAFIX_BACKGROUND=1: Testlauf, Fenster hinter alle anderen, Maus nie einfangen, Alt+Enter nicht merken.
 * STTAFIX_DIAG=1: Fenster, Bildlage und Cursor jede Sekunde nach sttafix.log.
 *
 * Test-Modus (nur mit Umgebungsvariable STTAFIX_TEST=1): Steht in sttafix-input.txt im Spielordner
 * "x y" oder "x y klick", wird der Spielcursor auf x,y (Spielkoordinaten) gesetzt, bei "klick" mit
 * einem Linksklick. Die Datei wird danach gelöscht. So lässt sich das Spiel testen, ohne die echte
 * Maus anzufassen.
 *
 * Läuft ab Windows XP: keine C-Laufzeit (eigener Einsprungpunkt DllMain, nur kernel32/user32), siehe
 * src/CMakeLists.txt und tools/check_xp.py.
 */
#include <windows.h>
#include <stdarg.h>
#include "input_rules.h"
#include "locale_fill.h"
#include "cpu_speed.h"
#include "test_input.h"
#include <intrin.h>

typedef HRESULT (WINAPI *DirectInputCreateEx_t)(HINSTANCE, DWORD, REFIID, LPVOID *, void *);
typedef void (__cdecl *void_fn)(void);
typedef int (__cdecl *int_fn)(void);
typedef int *(__cdecl *dev_at_fn)(int);
typedef HWND (__cdecl *hwnd_fn)(void);
typedef int *(__cdecl *entry_fn)(void);

struct exe_layout {
    const char *name;
    DWORD read_call;        /* call <mouse_read> in der Update-Routine */
    DWORD mouse_read;       /* liest DirectInput und rechnet den Spielcursor */
    DWORD dev_count;        /* Anzahl BTINPUT-Geräte */
    DWORD dev_at;           /* BTINPUT-Gerät i, Feld 0 = Typ (1 Maus, 2 Tastatur) */
    DWORD game_hwnd;        /* liefert das Spielfenster */
    DWORD mouse_coop_excl;  /* Operand von push 5   (DISCL_EXCLUSIVE|DISCL_FOREGROUND) */
    DWORD mouse_coop_bg;    /* Operand von push 0xa (DISCL_NONEXCLUSIVE|DISCL_BACKGROUND) */
    DWORD kbd_coop;         /* Operand von push 0x15 (EXCLUSIVE|FOREGROUND|NOWINKEY) */
    DWORD iat_setcursorpos; /* Import-Slot user32!SetCursorPos */
    DWORD locale_get;       /* const char *getter(int zeile): return aktueller_eintrag()->puffer[zeile] */
    DWORD locale_entry;     /* aktueller Eintrag der Sprachtabelle {endung, name, zeilen, puffer} */
    DWORD cpu_speed;        /* misst TSC-Ticks pro Sekunde (QPC, rdtsc, Sleep(10), imul/div) */
    DWORD movie_register;   /* Operand mit der Adresse der Nachrichtenfunktion beim Anmelden des Filmbildschirms */
    DWORD movie_message;    /* diese Funktion (self, ?, nachricht, daten, ?) */
    DWORD movie_skip;       /* Aufruf wie bei Esc: (self, 1, 0, 0, 0.4f) */
    DWORD nomovies_str;     /* Zeichenkette "nomovies", dahinter 3 Byte Füllung */
};

static const struct exe_layout layouts[] = {
    { "Nvidia-Patch 29.10.2001", 0x533664, 0x532e30, 0x5337f0, 0x5337a0, 0x533af0,
      0x53326d, 0x533286, 0x533403, 0x55c218, 0x401730, 0x4017d0, 0x534830,
      0x52d161, 0x52d1a0, 0x404210, 0x5603f4 },
    { "Patch 1.1 21.11.2000",    0x535324, 0x533980, 0x5354b0, 0x535460, 0x532bb0,
      0x533d9d, 0x533db6, 0x533f33, 0x55c228, 0x401720, 0x4017c0, 0x534090,
      0x52cd51, 0x52cd90, 0x404180, 0x5603d4 },
};

/* Originalcode der Takt-Messung, in 1.1 und Nvidia byte-gleich (Importe QPF 0x55c044, QPC 0x55c040,
   Sleep 0x55c174). Gepatcht wird nur bei genau diesen Bytes. */
static const unsigned char cpu_speed_orig[0x81] = {
    0x55,0x8b,0xec,0x83,0xec,0x3c,0x8d,0x45,0xe4,0x50,0xff,0x15,0x44,0xc0,0x55,0x00,0x85,0xc0,0x75,0x04,
    0x8b,0xe5,0x5d,0xc3,0x53,0x8d,0x4d,0xf4,0x56,0x8b,0x35,0x40,0xc0,0x55,0x00,0x51,0xff,0xd6,0x0f,0x31,
    0x89,0x45,0xdc,0x89,0x55,0xe0,0x6a,0x0a,0xff,0x15,0x74,0xc1,0x55,0x00,0x8d,0x55,0xec,0x52,0xff,0xd6,
    0x0f,0x31,0x89,0x45,0xc4,0x89,0x55,0xc8,0x8b,0x45,0xec,0x8b,0x55,0xf0,0x2b,0x45,0xf4,0x1b,0x55,0xf8,
    0x89,0x45,0xcc,0x89,0x55,0xd0,0x8b,0x45,0xc4,0x8b,0x55,0xc8,0x2b,0x45,0xdc,0x1b,0x55,0xe0,0x89,0x45,
    0xd4,0x89,0x55,0xd8,0x8b,0x45,0xd4,0x8b,0x5d,0xe4,0xf7,0xeb,0x8b,0x4d,0xcc,0xf7,0xf1,0x89,0x45,0xfc,
    0x8b,0x45,0xfc,0x5e,0x5b,0x8b,0xe5,0x5d,0xc3 };

/* BTINPUT-Gerät: Feldindizes (je 4 Byte), in 1.1 und Nvidia gleich */
enum { F_BUTTONS = 0x9f, F_PRESSED = 0xa0, F_RELEASED = 0xa1, F_X = 0xa3, F_Y = 0xa4,
       F_MIN_X = 0xab, F_MIN_Y = 0xac, F_W = 0xad, F_H = 0xae };

static HMODULE real_dinput;
static DirectInputCreateEx_t real_create;
static const struct exe_layout *layout;
static void_fn orig_mouse_read;
static char game_dir[MAX_PATH];
static int test_mode;
static int text_fix = 1;
static int background;      /* STTAFIX_BACKGROUND: Testlauf hinter allen Fenstern, Maus nie einfangen */
static HWND start_foreground;   /* im Hintergrundmodus: Fenster, das beim Laden vorn war */
static int diag;            /* STTAFIX_DIAG: Fenster, Bildlage und Cursor jede Sekunde ins Log */
static int fit_mode;        /* FIT_* aus cursor_map.h, aus dgVoodoo.conf */
static int altenter_saves;  /* dgVoodoo schaltet mit Alt+Enter um: Modus in der Registry mitschreiben */
static int has_wrapper;     /* dgVoodoo.conf gelesen. Ohne sie (XP, Vista, 7 nativ) bleibt das Fenster, wie es ist */

static void mem_copy(void *dst, const void *src, size_t n)
{
    unsigned char *d = dst;
    const unsigned char *s = src;
    while (n--) *d++ = *s++;
}

/* Pfad im Spielordner, NULL wenn zu lang */
static char *game_path(char *out, const char *name)
{
    if (lstrlenA(game_dir) + lstrlenA(name) >= MAX_PATH) return NULL;
    lstrcpyA(out, game_dir);
    lstrcatA(out, name);
    return out;
}

/* wvsprintfA: kein %I64u, keine Gleitkommazahlen, höchstens 1024 Zeichen */
static void log_line(const char *fmt, ...)
{
    char path[MAX_PATH], line[1100];
    HANDLE f;
    DWORD n;
    va_list ap;
    if (!game_path(path, "sttafix.log")) return;
    va_start(ap, fmt);
    n = (DWORD)wvsprintfA(line, fmt, ap);
    va_end(ap);
    line[n++] = '\r';
    line[n++] = '\n';
    f = CreateFileA(path, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    WriteFile(f, line, n, &n, NULL);
    CloseHandle(f);
}

static int bytes_at(DWORD addr, const unsigned char *expect, size_t n)
{
    const unsigned char *p = (const unsigned char *)addr;
    if (IsBadReadPtr(p, n)) return 0;
    while (n--) if (*p++ != *expect++) return 0;
    return 1;
}

static void write_bytes(DWORD addr, const void *src, size_t n)
{
    DWORD old;
    VirtualProtect((void *)addr, n, PAGE_EXECUTE_READWRITE, &old);
    mem_copy((void *)addr, src, n);
    VirtualProtect((void *)addr, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)addr, n);
}

static const char *__cdecl locale_get_hook(int line)
{
    int *entry = ((entry_fn)layout->locale_entry)();
    const char **lines = entry ? (const char **)entry[3] : NULL;
    const char *loaded = (lines && line >= 0 && line < entry[2]) ? lines[line] : NULL;
    return locale_fill(loaded, line);
}

static unsigned int __cdecl cpu_speed_hook(void)
{
    LARGE_INTEGER freq, q0, q1;
    unsigned long long t0, t1;
    unsigned int hz;
    if (!QueryPerformanceFrequency(&freq)) return 0;
    QueryPerformanceCounter(&q0);
    t0 = __rdtsc();
    Sleep(10);
    QueryPerformanceCounter(&q1);
    t1 = __rdtsc();
    hz = cpu_speed_hz(t1 - t0, (u64)freq.QuadPart, (u64)(q1.QuadPart - q0.QuadPart));
    log_line("sttafix: CPU-Takt gemessen: QPC-Frequenz %lu Hz (oberes Wort %lu), Ergebnis %u Hz",
             (DWORD)freq.LowPart, (DWORD)freq.HighPart, hz);
    return hz;
}

/* Hintergrundmodus: Das Spiel bzw. dgVoodoo aktiviert sein Fenster beim Start und nimmt so den Vordergrund, lange
   bevor die Maus-Routine ihn zurückgeben kann. Der Haken im Haupt-Thread lehnt jede Aktivierung ab. */
static LRESULT CALLBACK no_activate_hook(int code, WPARAM wp, LPARAM lp)
{
    if (code == HCBT_ACTIVATE) return 1;
    return CallNextHookEx(NULL, code, wp, lp);
}

static int movie_clicked;   /* setzt die Maus-Routine bei einem neuen Tastendruck */

typedef int (__cdecl *message_fn)(void *, int, unsigned, void *, void *);
typedef void (__cdecl *skip_fn)(void *, int, int, int, DWORD);

static int __cdecl movie_message_hook(void *self, int a2, unsigned msg, void *data, void *a5)
{
    if (movie_click_skips(msg, &movie_clicked)) {
        log_line("sttafix: Film per Klick abgebrochen");
        ((skip_fn)layout->movie_skip)(self, 1, 0, 0, 0x3ecccccd);   /* 0.4f: Blende wie bei Esc */
    }
    return ((message_fn)layout->movie_message)(self, a2, msg, data, a5);
}

static BOOL WINAPI no_set_cursor_pos(int x, int y)
{
    (void)x; (void)y;
    return TRUE;
}

static void apply_test_input(int *dev)
{
    static DWORD last_check;
    static int release_next;
    char path[MAX_PATH], buf[64];
    HANDLE f;
    DWORD n = 0;
    int x, y;
    const char *word;
    if (release_next) {
        dev[F_BUTTONS] &= ~1;
        dev[F_RELEASED] |= 1;
        release_next = 0;
    }
    if (GetTickCount() - last_check < 100) return;
    last_check = GetTickCount();
    if (!game_path(path, "sttafix-input.txt")) return;
    f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    ReadFile(f, buf, sizeof buf - 1, &n, NULL);
    CloseHandle(f);
    DeleteFileA(path);
    buf[n] = 0;
    if (parse_test_input(buf, &x, &y, &word)) {
        dev[F_X] = dev[F_MIN_X] + x;
        dev[F_Y] = dev[F_MIN_Y] + y;
        if (lstrcmpA(word, "klick") == 0) {
            dev[F_BUTTONS] |= 1;
            dev[F_PRESSED] |= 1;
            release_next = 1;
        }
        log_line("test: cursor %d,%d %s", x, y, word);
    }
}

/* Maus einfangen: solange das Spielfenster vorn ist, bleibt der Cursor im Spielbild (ClipCursor).
   ClipCursor gilt systemweit und die Maus-Routine läuft nur, solange das Spiel abfragt. Deshalb gibt
   die Fensterprozedur (subclass) den Cursor beim Verlust des Fokus sofort frei, nicht erst beim
   nächsten Bild. */
static WNDPROC orig_wndproc;
static HWND hooked_hwnd;
static int clipped;
static int armed;   /* im Fenster erst nach einem Klick ins Bild einfangen, Titelleiste bleibt nutzbar */

static void release_clip(void)
{
    if (clipped) ClipCursor(NULL);
    clipped = 0;
}

/* Alt+Enter: dgVoodoo schaltet um, merkt sich den Modus aber nicht. Wir schreiben "Full Screen" um,
   damit der nächste Start im zuletzt gewählten Modus beginnt. Der Spielprozess ist virtualisiert, ein
   Schreibzugriff auf HKLM landet dort, wo das Spiel liest (VirtualStore, unter XP HKLM selbst). */
static void toggle_saved_fullscreen(void)
{
    HKEY k;
    DWORD v = 0, size = sizeof v;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\BTS\\SPPD\\v1.00.000\\Display\\{5D81DC88-A7D2-4BFE-AF63-9CA4C08B4BEE}\\Preferences",
                      0, KEY_READ | KEY_WRITE, &k) != ERROR_SUCCESS) return;
    RegQueryValueExA(k, "Full Screen", NULL, NULL, (BYTE *)&v, &size);
    v = !v;
    RegSetValueExA(k, "Full Screen", 0, REG_DWORD, (const BYTE *)&v, sizeof v);
    RegCloseKey(k);
    log_line("sttafix: Alt+Enter, Full Screen jetzt %lu gespeichert", v);
}

static LRESULT CALLBACK game_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (releases_capture(msg, wp)) {
        release_clip();
        armed = 0;
    }
    if (msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN) armed = 1;
    if (is_alt_enter(msg, wp, lp) && altenter_saves && !background) {
        release_clip();
        armed = 0;
        toggle_saved_fullscreen();
    }
    return CallWindowProcA(orig_wndproc, hwnd, msg, wp, lp);
}

/* randlos oder Vollbild: Fenster deckt seinen Monitor ab, dann sofort einfangen (kein Klick nötig) */
static int covers_monitor(HWND hwnd)
{
    RECT w;
    MONITORINFO mi;
    mi.cbSize = sizeof mi;
    return GetWindowRect(hwnd, &w) && GetMonitorInfoA(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi) &&
           covers_rect(&w, &mi.rcMonitor);
}

/* Fenstermodus: Das Spiel legt sein Fenster (ohne Rahmen) so groß an, als hätte es einen Rahmen, unter
   dgVoodoo 662x566 für 640x480 bei 150 %, das Bild wird verzerrt gestreckt. Wir setzen die Fläche auf
   ein Vielfaches der Spielauflösung, so groß wie es in den Arbeitsbereich passt: scharf ganzzahlig, weich
   mit Seitenverhältnis. Einmal je Spielauflösung (das Menü läuft in 640x480, der Einsatz in der gewählten). */
static int size_done_w, size_done_h, was_full;

static void size_window(HWND hwnd, int game_w, int game_h)
{
    RECT wa, r;
    int x, y, w, h;
    DWORD style, ex;
    MONITORINFO mi;
    if (!has_wrapper) return;
    if (game_w <= 0 || game_h <= 0 || (game_w == size_done_w && game_h == size_done_h)) return;
    size_done_w = game_w;
    size_done_h = game_h;
    mi.cbSize = sizeof mi;
    if (!GetMonitorInfoA(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi)) return;
    wa = mi.rcWork;
    style = (DWORD)GetWindowLongA(hwnd, GWL_STYLE);
    ex = (DWORD)GetWindowLongA(hwnd, GWL_EXSTYLE);
    SetRect(&r, 0, 0, 0, 0);
    AdjustWindowRectEx(&r, style, FALSE, ex);   /* Rahmenbreite, beim rahmenlosen Fenster 0 */
    image_rect(fit_mode == FIT_ASPECT || fit_mode == FIT_STRETCH ? FIT_ASPECT : FIT_INTEGER, game_w, game_h,
               (wa.right - wa.left) - (r.right - r.left), (wa.bottom - wa.top) - (r.bottom - r.top), &x, &y, &w, &h);
    if (w > (wa.right - wa.left) || h > (wa.bottom - wa.top)) return;   /* passt nicht: lassen, wie es ist */
    w += r.right - r.left;
    h += r.bottom - r.top;
    SetWindowPos(hwnd, NULL, wa.left + ((wa.right - wa.left) - w) / 2, wa.top + ((wa.bottom - wa.top) - h) / 2, w, h,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    log_line("sttafix: Fenster für %dx%d auf %dx%d gesetzt", game_w, game_h, w, h);
}

static void update_clip(HWND hwnd, const RECT *img)
{
    RECT want, cur;
    POINT tl, br;
    if (!capture_wanted(background, GetForegroundWindow() == hwnd, IsIconic(hwnd), armed, covers_monitor(hwnd))) {
        release_clip();
        return;
    }
    tl.x = img->left; tl.y = img->top; br.x = img->right; br.y = img->bottom;
    ClientToScreen(hwnd, &tl);
    ClientToScreen(hwnd, &br);
    want.left = tl.x; want.top = tl.y; want.right = br.x; want.bottom = br.y;
    if (clipped && GetClipCursor(&cur) && EqualRect(&cur, &want)) return;
    ClipCursor(&want);
    clipped = 1;
}

static void __cdecl mouse_read_hook(void)
{
    int i, n;
    HWND hwnd;
    POINT pt;
    RECT rc, img;
    orig_mouse_read();
    n = ((int_fn)layout->dev_count)();
    hwnd = ((hwnd_fn)layout->game_hwnd)();
    if (hwnd && hwnd != hooked_hwnd) {
        hooked_hwnd = hwnd;
        orig_wndproc = (WNDPROC)SetWindowLongA(hwnd, GWL_WNDPROC, (LONG)game_wndproc);
        if (!orig_wndproc) hooked_hwnd = NULL;
        if (background) SetWindowPos(hwnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE);
    }
    /* Hintergrund: Holt sich das Spiel (oder dgVoodoo) den Vordergrund, geht er an das Fenster zurück, das
       beim Start vorn war. Das darf ein Prozess, solange er selbst vorn ist. */
    if (background && hwnd && GetForegroundWindow() == hwnd && start_foreground && IsWindow(start_foreground)) {
        SetForegroundWindow(start_foreground);
        SetWindowPos(hwnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE);
    }
    for (i = 0; i < n; i++) {
        int *dev = ((dev_at_fn)layout->dev_at)(i);
        int x, y, w, h, full;
        if (!dev || dev[0] != 1 || !hwnd) continue;   /* nur die Maus */
        full = covers_monitor(hwnd);
        if (full) {
            was_full = 1;
        } else {
            if (was_full) size_done_w = size_done_h = 0;   /* zurück aus dem Vollbild: Größe neu setzen */
            was_full = 0;
            size_window(hwnd, dev[F_W], dev[F_H]);
        }
        if (test_mode) {
            /* im Test-Modus bleibt der Cursor, wo die Testdatei ihn hinsetzt */
            apply_test_input(dev);
            if (diag && GetClientRect(hwnd, &rc)) {
                static DWORD last_t;
                if (GetTickCount() - last_t >= 1000) {
                    last_t = GetTickCount();
                    log_line("diag: Test-Modus, Client %dx%d, Spiel %dx%d, Cursor Spiel %d,%d", rc.right, rc.bottom,
                             dev[F_W], dev[F_H], dev[F_X] - dev[F_MIN_X], dev[F_Y] - dev[F_MIN_Y]);
                }
            }
            if (dev[F_PRESSED] & 3) movie_clicked = 1;
            continue;
        }
        if (dev[F_PRESSED] & 3) movie_clicked = 1;   /* linke oder rechte Taste */
        if (!GetCursorPos(&pt) || !ScreenToClient(hwnd, &pt) || !GetClientRect(hwnd, &rc)) continue;
        /* im Fenster streckt dgVoodoo das Bild immer auf die ganze Fläche (gemessen), ScalingMode gilt nur
           randlos und im Vollbild */
        image_rect(full ? fit_mode : FIT_STRETCH, dev[F_W], dev[F_H], rc.right, rc.bottom, &x, &y, &w, &h);
        cursor_map(pt.x - x, pt.y - y, w, h, dev[F_MIN_X], dev[F_MIN_Y], dev[F_W], dev[F_H], &dev[F_X], &dev[F_Y]);
        /* Bild größer als die Fläche (Faktor 1 passt nicht): auf die sichtbare Fläche klemmen */
        img.left = x > 0 ? x : 0; img.top = y > 0 ? y : 0;
        img.right = x + w < rc.right ? x + w : rc.right; img.bottom = y + h < rc.bottom ? y + h : rc.bottom;
        if (hooked_hwnd == hwnd) update_clip(hwnd, &img);
        if (diag) {
            static DWORD last;
            RECT wr;
            if (GetTickCount() - last >= 1000 && GetWindowRect(hwnd, &wr)) {
                last = GetTickCount();
                log_line("diag: Fenster %d,%d-%d,%d, Client %dx%d, Spiel %dx%d, Bild %d,%d %dx%d, Cursor Client %d,%d -> Spiel %d,%d, "
                         "vorn %d, eingefangen %d", wr.left, wr.top, wr.right, wr.bottom, rc.right, rc.bottom, dev[F_W], dev[F_H],
                         x, y, w, h, pt.x, pt.y, dev[F_X] - dev[F_MIN_X], dev[F_Y] - dev[F_MIN_Y], GetForegroundWindow() == hwnd, clipped);
            }
        }
    }
}

/* Skalierung aus dgVoodoo.conf im Spielordner: daraus folgt, wo das Bild im Fenster liegt (image_rect).
   Ohne dgVoodoo (XP nativ) ist die Client-Fläche so groß wie das Bild, FIT_STRETCH wie bisher. */
static void read_wrapper_conf(void)
{
    char path[MAX_PATH], v[32], buf[32768];
    HANDLE f;
    DWORD n = 0;
    if (!game_path(path, "dgVoodoo.conf")) return;
    f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    ReadFile(f, buf, sizeof buf, &n, NULL);
    CloseHandle(f);
    fit_mode = dgv_fit(buf, n);
    has_wrapper = 1;
    altenter_saves = dgv_get(buf, n, "DisableAltEnterToToggleScreenMode", v, sizeof v) && lstrcmpA(v, "false") == 0;
    log_line("sttafix: dgVoodoo.conf gelesen, Bildlage %d (0 ganze Fläche, 1 Seitenverhältnis, 2 ganzzahlig, 3 mittig), "
             "Alt+Enter merken %d", fit_mode, altenter_saves);
}

static void install_patches(void)
{
    static const unsigned char push5 = 0x05, push_a = 0x0a, push15 = 0x15;
    size_t k;
    char *p, *slash = NULL;
    GetModuleFileNameA(NULL, game_dir, sizeof game_dir);
    for (p = game_dir; *p; p++) if (*p == '\\') slash = p;
    if (slash) slash[1] = 0;
    test_mode = GetEnvironmentVariableA("STTAFIX_TEST", NULL, 0) > 0;
    diag = GetEnvironmentVariableA("STTAFIX_DIAG", NULL, 0) > 0;
    {
        char v[8] = "";
        background = GetEnvironmentVariableA("STTAFIX_BACKGROUND", v, sizeof v) > 0 && lstrcmpA(v, "0") != 0;
        if (background) {
            start_foreground = GetForegroundWindow();
            SetWindowsHookExA(WH_CBT, no_activate_hook, NULL, GetCurrentThreadId());
        }
    }
    {
        char v[8] = "";
        GetEnvironmentVariableA("STTAFIX_TEXT", v, sizeof v);
        text_fix = lstrcmpA(v, "0") != 0;
    }
    log_line("sttafix: geladen, Spielordner %s, Test-Modus %d", game_dir, test_mode);

    for (k = 0; k < sizeof layouts / sizeof layouts[0]; k++) {
        const struct exe_layout *l = &layouts[k];
        unsigned char call[5], getter[16];
        DWORD rel = l->mouse_read - (l->read_call + 5);
        DWORD rel_entry = l->locale_entry - (l->locale_get + 5);
        static const unsigned char getter_tail[11] = { 0x8b, 0x40, 0x0c, 0x8b, 0x4c, 0x24, 0x04, 0x8b, 0x04, 0x88, 0xc3 };
        call[0] = 0xE8;
        mem_copy(call + 1, &rel, 4);
        getter[0] = 0xE8;
        mem_copy(getter + 1, &rel_entry, 4);
        mem_copy(getter + 5, getter_tail, sizeof getter_tail);
        if (bytes_at(l->read_call, call, 5) && bytes_at(l->locale_get, getter, 16) && bytes_at(l->mouse_coop_excl, &push5, 1) &&
            bytes_at(l->mouse_coop_bg, &push_a, 1) && bytes_at(l->kbd_coop, &push15, 1) &&
            !IsBadReadPtr((void *)l->iat_setcursorpos, 4) &&
            *(FARPROC *)l->iat_setcursorpos == GetProcAddress(GetModuleHandleA("user32.dll"), "SetCursorPos")) {
            layout = l;
            break;
        }
    }
    if (!layout) {
        log_line("sttafix: unbekannte Exe, keine Patches");
        return;
    }
    {
        unsigned char coop_mouse = 0x06;  /* DISCL_NONEXCLUSIVE|DISCL_FOREGROUND */
        unsigned char coop_kbd = 0x16;    /* dazu DISCL_NOWINKEY */
        unsigned char call[5];
        DWORD rel = (DWORD)mouse_read_hook - (layout->read_call + 5);
        void *stub = (void *)no_set_cursor_pos;
        orig_mouse_read = (void_fn)layout->mouse_read;
        call[0] = 0xE8;
        mem_copy(call + 1, &rel, 4);
        write_bytes(layout->mouse_coop_excl, &coop_mouse, 1);
        write_bytes(layout->mouse_coop_bg, &coop_mouse, 1);
        write_bytes(layout->kbd_coop, &coop_kbd, 1);
        write_bytes(layout->iat_setcursorpos, &stub, 4);
        write_bytes(layout->read_call, call, 5);
        if (bytes_at(layout->cpu_speed, cpu_speed_orig, sizeof cpu_speed_orig)) {
            unsigned char jmp[5];
            DWORD rel_cpu = (DWORD)cpu_speed_hook - (layout->cpu_speed + 5);
            jmp[0] = 0xE9;
            mem_copy(jmp + 1, &rel_cpu, 4);
            write_bytes(layout->cpu_speed, jmp, 5);
            log_line("sttafix: Zeitmessung ersetzt (kein Divisionsüberlauf c0000095)");
        } else {
            log_line("sttafix: Zeitmessung unbekannt, nicht ersetzt");
        }
        if (!IsBadReadPtr((void *)layout->movie_register, 4) && *(DWORD *)layout->movie_register == layout->movie_message) {
            DWORD hook = (DWORD)movie_message_hook;
            write_bytes(layout->movie_register, &hook, 4);
        } else {
            log_line("sttafix: Filmbildschirm unbekannt, Klick bricht keinen Film ab");
        }
        if (has_skip_intro(GetCommandLineA()) && bytes_at(layout->nomovies_str, (const unsigned char *)"nomovies\0\0\0", 12)) {
            write_bytes(layout->nomovies_str, "-skipintro", 11);
            log_line("sttafix: -skipintro, Intro-Filme aus");
        }
        if (text_fix) {
            unsigned char jmp[5];
            DWORD rel_get = (DWORD)locale_get_hook - (layout->locale_get + 5);
            jmp[0] = 0xE9;
            mem_copy(jmp + 1, &rel_get, 4);
            write_bytes(layout->locale_get, jmp, 5);
        }
    }
    read_wrapper_conf();
    {
        /* DPI-bewusst: Ohne das rechnet Windows bei 125/150 % Skalierung alle Koordinaten des Spiels um,
           dgVoodoo legt das randlose Fenster aber in echten Pixeln an. Gemessen bei 150 %: Fenster
           3840x2160 bei -640,-360 auf einem 2560x1440 großen Desktop. Gibt es ab Vista, unter XP fehlt die
           Funktion und es bleibt alles beim Alten. */
        typedef BOOL (WINAPI *dpi_fn)(void);
        dpi_fn set_dpi_aware = (dpi_fn)GetProcAddress(GetModuleHandleA("user32.dll"), "SetProcessDPIAware");
        if (set_dpi_aware) set_dpi_aware();
    }
    log_line("sttafix: %s erkannt, Maus-Fix aktiv (absoluter Cursor, kein SetCursorPos, nicht exklusiv), "
             "Menütexte ab Zeile 1002 %s", layout->name, text_fix ? "ergänzt" : "nicht ergänzt (STTAFIX_TEXT=0)");
}

HRESULT WINAPI DirectInputCreateEx(HINSTANCE inst, DWORD version, REFIID iid, LPVOID *out, void *outer)
{
    if (!real_create) {
        char path[MAX_PATH];
        UINT n = GetSystemDirectoryA(path, MAX_PATH);   /* 32-Bit-Prozess: SysWOW64 per Umleitung */
        if (n == 0 || n > MAX_PATH - 12) return E_FAIL;
        lstrcatA(path, "\\dinput.dll");
        real_dinput = LoadLibraryA(path);
        if (real_dinput) real_create = (DirectInputCreateEx_t)GetProcAddress(real_dinput, "DirectInputCreateEx");
        if (!real_create) {
            log_line("sttafix: System-dinput.dll nicht gefunden (%s)", path);
            return E_FAIL;
        }
    }
    return real_create(inst, version, iid, out, outer);
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        install_patches();   /* nur Speicher schreiben, keine weiteren DLLs laden */
    }
    return TRUE;
}
