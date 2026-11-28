/* Test-Modus: Zeile "x y [wort]" aus sttafix-input.txt lesen, ohne C-Laufzeit (die DLL läuft ohne CRT). */
#ifndef TEST_INPUT_H
#define TEST_INPUT_H

static const char *skip_space(const char *s)
{
    while (*s == ' ' || *s == '\t') s++;
    return s;
}

/* Ganzzahl mit optionalem Minus, NULL wenn keine Ziffer folgt */
static const char *parse_int(const char *s, int *out)
{
    int neg = 0, v = 0, digits = 0;
    s = skip_space(s);
    if (*s == '-') { neg = 1; s++; }
    while (*s >= '0' && *s <= '9' && digits < 9) { v = v * 10 + (*s++ - '0'); digits++; }
    if (!digits) return 0;
    *out = neg ? -v : v;
    return s;
}

/* buf wird verändert: das Wort endet am ersten Leerzeichen oder Zeilenende. 1 bei Erfolg. */
static int parse_test_input(char *buf, int *x, int *y, const char **word)
{
    const char *s = parse_int(buf, x);
    char *w;
    if (!s || !(s = parse_int(s, y))) return 0;
    w = (char *)skip_space(s);
    *word = w;
    while (*w && *w != ' ' && *w != '\t' && *w != '\r' && *w != '\n') w++;
    *w = 0;
    return 1;
}

#endif
