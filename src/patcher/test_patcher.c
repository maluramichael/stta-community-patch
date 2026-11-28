/* Tests für sha256_hex und delta_apply: ctest im Build-Ordner oder test_patcher.exe direkt. */
#include <stdio.h>
#include <string.h>
#include "sha256.h"
#include "delta.h"

static int failures;

static void check(int ok, const char *what)
{
    if (!ok) {
        printf("FEHLER: %s\n", what);
        failures++;
    }
}

static void put32(unsigned char *p, unsigned int v)
{
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24);
}

int main(void)
{
    static unsigned char million[1000000];
    char hex[65];
    /* alt "hello world", neu "hellO world!!": 11 Bytes diff (Byte 4 +0xe0), 2 Bytes extra */
    const unsigned char old[] = "hello world";
    unsigned char d[24 + 12 + 11 + 2], out[13];
    memset(d, 0, sizeof d);
    memcpy(d, "STTADLT1", 8);
    put32(d + 8, 13); put32(d + 12, 1); put32(d + 16, 11); put32(d + 20, 2);
    put32(d + 24, 11); put32(d + 28, 2); put32(d + 32, 0);
    d[36 + 4] = (unsigned char)('O' - 'o');
    d[47] = '!'; d[48] = '!';

    sha256_hex((const unsigned char *)"", 0, hex);
    check(strcmp(hex, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855") == 0, "SHA256 leer");
    sha256_hex((const unsigned char *)"abc", 3, hex);
    check(strcmp(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0, "SHA256 abc");
    sha256_hex((const unsigned char *)"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, hex);
    check(strcmp(hex, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1") == 0, "SHA256 56 Bytes (zwei Blöcke Rest)");
    memset(million, 'a', sizeof million);
    sha256_hex(million, sizeof million, hex);
    check(strcmp(hex, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0") == 0, "SHA256 eine Million a");

    check(delta_new_size(d, sizeof d) == 13, "Kopf gelesen");
    check(delta_apply(old, 11, d, sizeof d, out, 13) && memcmp(out, "hellO world!!", 13) == 0, "Delta angewendet");
    check(!delta_apply(old, 11, d, sizeof d - 1, out, 13), "abgeschnittenes Delta abgelehnt");
    d[24] = 200;
    check(!delta_apply(old, 11, d, sizeof d, out, 13), "Steuerwert über das Ziel hinaus abgelehnt");
    d[0] = 'X';
    check(delta_new_size(d, sizeof d) == 0, "falsche Kennung abgelehnt");

    if (failures == 0) printf("ok\n");
    return failures != 0;
}
