/* Tests für cursor_map und locale_fill: ctest im Build-Ordner oder test_sttafix.exe direkt. */
#include <stdio.h>
#include <string.h>
#include "cursor_map.h"
#include "locale_fill.h"
#include "cpu_speed.h"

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

int main(void)
{
    expect(0, 0, 640, 480, 0, 0, 640, 480, 0, 0);            /* Ecke oben links */
    expect(320, 240, 640, 480, 0, 0, 640, 480, 320, 240);    /* 1:1 */
    expect(639, 479, 640, 480, 0, 0, 640, 480, 639, 479);    /* Ecke unten rechts */
    expect(640, 480, 1280, 960, 0, 0, 640, 480, 320, 240);   /* Fenster doppelt so groß */
    expect(-50, -10, 640, 480, 0, 0, 640, 480, 0, 0);        /* links/oberhalb: geklemmt */
    expect(5000, 5000, 640, 480, 0, 0, 640, 480, 639, 479);  /* rechts/unterhalb: geklemmt */
    expect(100, 100, 640, 480, 10, 20, 640, 480, 110, 120);  /* Bereich mit Versatz */
    expect(100, 100, 0, 0, 0, 0, 640, 480, 639, 479);        /* leere Client-Fläche: kein Absturz */
    if (failures == 0) printf("ok\n");
    return failures != 0;
}
