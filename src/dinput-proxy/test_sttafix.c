/* Tests für cursor_map, image_rect, dgVoodoo.conf (dgv_get/dgv_set), locale_fill, cpu_speed_hz und parse_test_input: ctest im Build-Ordner oder test_sttafix.exe direkt. */
#include <stdio.h>
#include <string.h>
#include "input_rules.h"
#include "locale_fill.h"
#include "cpu_speed.h"
#include "test_input.h"
#include "skipintro.h"

static int failures;

static void expect(int cx, int cy, int cw, int ch, int mx, int my, int w, int h, int ex, int ey)
{
    int x, y;
    cursor_map(cx, cy, cw, ch, mx, my, w, h, &x, &y);
    if (x != ex || y != ey) {
        printf("FEHLER: (%d,%d) in %dx%d -> (%d,%d), erwartet (%d,%d)\n", cx, cy, cw, ch, x, y, ex, ey);
        failures++;
    }
}

static void check(int ok, const char *what)
{
    if (!ok) {
        printf("FEHLER: %s\n", what);
        failures++;
    }
}

static void expect_rect(int mode, int gw, int gh, int cw, int ch, int ex, int ey, int ew, int eh)
{
    int x, y, w, h;
    image_rect(mode, gw, gh, cw, ch, &x, &y, &w, &h);
    if (x != ex || y != ey || w != ew || h != eh) {
        printf("FEHLER: image_rect %d, %dx%d in %dx%d -> %d,%d %dx%d, erwartet %d,%d %dx%d\n",
               mode, gw, gh, cw, ch, x, y, w, h, ex, ey, ew, eh);
        failures++;
    }
}

/* Launcher schreibt, dinput.dll liest: mit der ausgelieferten Conf (dist/dgVoodoo.conf) */
static void test_display_modes(void)
{
    static char conf[40000];
    static const int modes[] = { MODE_WINDOW, MODE_BORDERLESS, MODE_FULLSCREEN };
    FILE *f = fopen(STTAFIX_DIST_CONF, "rb");
    unsigned long len = f ? (unsigned long)fread(conf, 1, sizeof conf - 1024, f) : 0;
    int m, sharp;
    char v[64];
    if (f) fclose(f);
    check(len > 0, "dist/dgVoodoo.conf gelesen");
    check(dgv_fit(conf, len) == FIT_INTEGER, "ausgelieferte Conf: scharf, ganzzahlig");
    check(dgv_get(conf, len, "WindowedAttributes", v, sizeof v) && strcmp(v, "borderless,fullscreensize") == 0,
          "ausgelieferte Conf: randlos");
    check(dgv_get(conf, len, "FreeMouse", v, sizeof v) && strcmp(v, "true") == 0,
          "ausgelieferte Conf: dgVoodoo sperrt die Maus nicht auf Spielmodusgröße");
    for (m = 0; m < 3; m++) {
        for (sharp = 0; sharp < 2; sharp++) {
            check(dgv_apply_display(conf, &len, sizeof conf, modes[m], sharp) == 0, "alle Schlüssel stehen in der Conf");
            check(dgv_fit(conf, len) == (sharp ? FIT_INTEGER : FIT_ASPECT), "DLL liest die Skalierung des Launchers");
            check(dgv_get(conf, len, "FullScreenMode", v, sizeof v) &&
                  strcmp(v, modes[m] == MODE_FULLSCREEN ? "true" : "false") == 0, "FullScreenMode");
        }
    }
    dgv_apply_display(conf, &len, sizeof conf, MODE_BORDERLESS, 1);
    dgv_apply_display(conf, &len, sizeof conf, MODE_FULLSCREEN, 1);
    check(dgv_get(conf, len, "WindowedAttributes", v, sizeof v) && strcmp(v, "borderless,fullscreensize") == 0,
          "Vollbild lässt randlos für den Rückweg stehen");
}

static void test_capture_rules(void)
{
    RECT full = { 0, 0, 1920, 1080 }, over = { -10, -10, 1930, 1090 }, win = { 100, 100, 740, 580 };
    RECT second = { 1920, 0, 4480, 1440 };
    LPARAM alt = 1 << 29, repeat = 1 << 30;
    int bg, fg, iconic, armed, covers;

    check(covers_rect(&full, &full) && covers_rect(&over, &full) && covers_rect(&second, &second), "randlos deckt seinen Monitor");
    check(!covers_rect(&win, &full) && !covers_rect(&full, &second), "Fenster deckt ihn nicht");
    for (bg = 0; bg < 2; bg++) for (fg = 0; fg < 2; fg++) for (iconic = 0; iconic < 2; iconic++)
        for (armed = 0; armed < 2; armed++) for (covers = 0; covers < 2; covers++)
            check(capture_wanted(bg, fg, iconic, armed, covers) == (bg == 0 && fg == 1 && iconic == 0 && (armed || covers)),
                  "Mausfang nur vorn, nicht minimiert, nie im Hintergrund, im Fenster erst nach Klick");
    check(releases_capture(WM_ACTIVATEAPP, 0) && releases_capture(WM_KILLFOCUS, 0) &&
          releases_capture(WM_ACTIVATE, WA_INACTIVE) && releases_capture(WM_ENTERSIZEMOVE, 0), "Freigabe bei Fokusverlust");
    check(!releases_capture(WM_ACTIVATEAPP, 1) && !releases_capture(WM_ACTIVATE, WA_ACTIVE) &&
          !releases_capture(WM_MOUSEMOVE, 0), "keine Freigabe beim Aktivieren");
    check(is_alt_enter(WM_SYSKEYDOWN, VK_RETURN, alt), "Alt+Enter");
    check(!is_alt_enter(WM_SYSKEYDOWN, VK_RETURN, alt | repeat), "gehaltenes Alt+Enter zählt einmal");
    check(!is_alt_enter(WM_KEYDOWN, VK_RETURN, 0) && !is_alt_enter(WM_SYSKEYDOWN, VK_RETURN, 0), "Enter allein ist kein Umschalten");
}

static void test_skip_intro(void)
{
    int clicked = 0;
    check(skip_intro_wanted(0, 0, 0), "nichts gespeichert: Filme überspringen (Vorgabe an)");
    check(!skip_intro_wanted(1, 0, 0), "Haken weg: Filme laufen");
    check(skip_intro_wanted(1, 1, 0) && skip_intro_wanted(1, 0, 1), "Haken oder -skipintro überspringt");
    check(has_skip_intro("StarshipTroopers.exe -skipintro") && !has_skip_intro("StarshipTroopers.exe nomovies"), "-skipintro erkennen");

    clicked = 1;
    check(!movie_click_skips(1, &clicked) && !movie_click_skips(8, &clicked), "Klick von vor dem Film zählt nicht");
    clicked = 1;
    check(movie_click_skips(8, &clicked), "Klick im Film bricht ab");
    check(!movie_click_skips(8, &clicked), "ein Klick wirkt einmal");
    clicked = 1;
    check(!movie_click_skips(7, &clicked) && clicked, "andere Nachrichten lassen den Klick stehen");
}

int main(void)
{
    char in1[] = "320 240 klick\r\n", in2[] = "-5 7", in3[] = "abc", in4[] = "12";
    int x = 0, y = 0;
    const char *w = 0;

    expect(0, 0, 640, 480, 0, 0, 640, 480, 0, 0);            /* Ecke oben links */
    expect(320, 240, 640, 480, 0, 0, 640, 480, 320, 240);    /* 1:1 */
    expect(639, 479, 640, 480, 0, 0, 640, 480, 639, 479);    /* Ecke unten rechts */
    expect(640, 480, 1280, 960, 0, 0, 640, 480, 320, 240);   /* Fenster doppelt so groß */
    expect(-50, -10, 640, 480, 0, 0, 640, 480, 0, 0);        /* links/oberhalb: geklemmt */
    expect(5000, 5000, 640, 480, 0, 0, 640, 480, 639, 479);  /* rechts/unterhalb: geklemmt */
    expect(100, 100, 640, 480, 10, 20, 640, 480, 110, 120);  /* Bereich mit Versatz */
    expect(100, 100, 0, 0, 0, 0, 640, 480, 639, 479);        /* leere Client-Fläche: kein Absturz */

    expect_rect(FIT_STRETCH, 640, 480, 2560, 1440, 0, 0, 2560, 1440);
    expect_rect(FIT_ASPECT, 640, 480, 2560, 1440, 320, 0, 1920, 1440);   /* 16:9, Ränder links/rechts */
    expect_rect(FIT_ASPECT, 640, 480, 1280, 1024, 0, 32, 1280, 960);     /* 5:4, Ränder oben/unten */
    expect_rect(FIT_INTEGER, 640, 480, 1920, 1080, 320, 60, 1280, 960);  /* 2,25 abgerundet auf 2 */
    expect_rect(FIT_INTEGER, 640, 480, 3840, 2160, 640, 120, 2560, 1920);/* 4,5 abgerundet auf 4 */
    expect_rect(FIT_INTEGER, 1024, 768, 800, 600, -112, -84, 1024, 768); /* passt nicht: Faktor 1 */
    expect_rect(FIT_CENTER, 640, 480, 1920, 1080, 640, 300, 640, 480);
    expect_rect(FIT_INTEGER, 640, 480, 1280, 960, 0, 0, 1280, 960);      /* Fenster mit Faktor 2 */
    expect_rect(FIT_ASPECT, 0, 0, 800, 600, 0, 0, 800, 600);             /* Spielgröße unbekannt */

    {
        char conf[256] = "[General]\nScalingMode     = unspecified\nCaptureMouse = true\n"
                         "; WindowedAttributes: Kommentar\nWindowedAttributes   = \nImageScaleFactor = 1\n";
        unsigned long len = (unsigned long)strlen(conf);
        char v[32];
        check(dgv_get(conf, len, "ScalingMode", v, sizeof v) && strcmp(v, "unspecified") == 0, "dgv_get liest Wert");
        check(dgv_get(conf, len, "WindowedAttributes", v, sizeof v) && v[0] == 0, "dgv_get: leerer Wert, Kommentar übersprungen");
        check(!dgv_get(conf, len, "Scaling", v, sizeof v), "dgv_get: Präfix eines Schlüssels zählt nicht");
        check(dgv_set(conf, &len, sizeof conf, "WindowedAttributes", "borderless,fullscreensize"), "dgv_set länger");
        check(dgv_set(conf, &len, sizeof conf, "ScalingMode", "centered"), "dgv_set kürzer");
        check(!dgv_set(conf, &len, sizeof conf, "FreeMouse", "true"), "dgv_set: fehlender Schlüssel wird nicht angehängt");
        check(!dgv_set(conf, &len, 40, "CaptureMouse", "false"), "dgv_set: zu wenig Platz");
        conf[len] = 0;
        check(strcmp(conf, "[General]\nScalingMode     = centered\nCaptureMouse = true\n"
                           "; WindowedAttributes: Kommentar\nWindowedAttributes   = borderless,fullscreensize\n"
                           "ImageScaleFactor = 1\n") == 0, "dgv_set: Ergebnis");
    }

    check(strcmp(locale_fill("Datei", 1018), "Datei") == 0, "Text aus der Datei hat Vorrang");
    check(strcmp(locale_fill("", 1018), "Yes") == 0, "leere Zeile 1018 wird Yes");
    check(strcmp(locale_fill(NULL, 1077), "Xenograph") == 0, "fehlende Zeile 1077 wird Xenograph");
    check(locale_fill("", 500)[0] == 0, "Zeile unter 1002 bleibt leer");
    check(locale_fill("", 1002)[0] == 0, "Zeile 1002 hat keinen Ersatz");

    /* TSC 3,39 GHz, 10 ms gemessen */
    check(cpu_speed_hz(33900000ULL, 10000000ULL, 100000ULL) == 3390000000u, "QPC 10 MHz (Windows 10/11)");
    check(cpu_speed_hz(32000000ULL, 3200000000ULL, 32000000ULL) == 3200000000u, "QPC 3,2 GHz (XP, TSC als QPC)");
    check(cpu_speed_hz(32000000ULL, 3579545ULL, 35795ULL) / 1000000u == 3200u, "PM-Timer 3,579545 MHz");
    check(cpu_speed_hz(50000000ULL, 10000000ULL, 100000ULL) == 0xFFFFFFFFu, "TSC 5 GHz begrenzt");
    check(cpu_speed_hz(1000ULL, 10000000ULL, 0ULL) == 0, "keine QPC-Differenz");

    check(parse_test_input(in1, &x, &y, &w) && x == 320 && y == 240 && strcmp(w, "klick") == 0, "x y klick");
    check(parse_test_input(in2, &x, &y, &w) && x == -5 && y == 7 && w[0] == 0, "negative Zahl ohne Wort");
    check(!parse_test_input(in3, &x, &y, &w), "keine Zahl");
    check(!parse_test_input(in4, &x, &y, &w), "nur eine Zahl");

    test_display_modes();
    test_capture_rules();
    test_skip_intro();

    if (failures == 0) printf("ok\n");
    return failures != 0;
}
