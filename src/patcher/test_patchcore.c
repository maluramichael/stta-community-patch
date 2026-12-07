/* Test für core_undo aus patchcore.h: Ein Spielordner im Zustand nach einer Installation (Manifest im
   Format von 0.1.0, gesicherte und neu angelegte Dateien) wird zurückgesetzt. Dazu core_license_files:
   Lizenz und NOTICE kommen aus dem Paket und verschwinden mit der Deinstallation. ctest oder direkt starten. */
#include <stdio.h>
#include <string.h>
#include <windows.h>

static void say(const wchar_t *fmt, ...) { (void)fmt; }
static int pkg_has_license = 1;   /* 0: Paket ohne Lizenztexte, wie ein altes Setup */
static unsigned char *pkg_load(const wchar_t *name, DWORD *len)
{
    unsigned char *d;
    if (!pkg_has_license || (lstrcmpiW(name, L"sttafix-LICENSE.txt") && lstrcmpiW(name, L"sttafix-NOTICE.txt")))
        return NULL;
    *len = (DWORD)lstrlenW(name);
    d = HeapAlloc(GetProcessHeap(), 0, *len);
    if (d) WideCharToMultiByte(CP_ACP, 0, name, (int)*len, (char *)d, (int)*len, NULL, NULL);
    return d;
}
#include "patchcore.h"

static int failures;

static void check(int ok, const char *what)
{
    if (!ok) {
        printf("FEHLER: %s\n", what);
        failures++;
    }
}

static void put(const wchar_t *dir, const wchar_t *rel, const char *text)
{
    wchar_t p[MAX_PATH];
    join(p, dir, rel);
    check(write_file(p, (const unsigned char *)text, (DWORD)strlen(text)), "Testdatei schreiben");
}

static int has(const wchar_t *dir, const wchar_t *rel, const char *text)
{
    wchar_t p[MAX_PATH];
    DWORD len;
    unsigned char *d;
    int ok;
    join(p, dir, rel);
    d = read_file(p, &len);
    if (!d) return 0;
    ok = len == strlen(text) && !memcmp(d, text, len);
    HeapFree(GetProcessHeap(), 0, d);
    return ok;
}

int main(void)
{
    wchar_t tmp[MAX_PATH], game[MAX_PATH], p[MAX_PATH];
    const struct patch_version *v;
    struct todo lic[2];
    GetTempPathW(MAX_PATH, tmp);
    wsprintfW(game, L"%ssttafix-test-%lu", tmp, GetCurrentProcessId());

    put(game, L"StarshipTroopers.exe", "patched exe");
    put(game, L"FONTS\\Textures\\font.ppm", "patched font");
    put(game, L"dinput.dll", "our dll");
    put(game, L"sttalauncher.exe", "launcher");
    put(game, L"D3D.dll", "d3d");
    put(game, L"sttafix-backup\\StarshipTroopers.exe", "original exe");
    put(game, L"sttafix-backup\\FONTS\\Textures\\font.ppm", "original font");
    check(core_license_files(lic) == 2, "Lizenz und NOTICE im Paket gefunden");
    check(!lstrcmpW(lic[0].rel, L"sttafix-LICENSE.txt") && !lstrcmpW(lic[1].rel, L"sttafix-NOTICE.txt"), "Namen der Lizenztexte");
    check(lic[1].len == 18 && !memcmp(lic[1].data, "sttafix-NOTICE.txt", 18), "Inhalt aus dem Paket");
    put(game, L"sttafix-LICENSE.txt", "license");
    put(game, L"sttafix-NOTICE.txt", "notice");
    put(game, MANIFEST, "B StarshipTroopers.exe\r\nB FONTS\\Textures\\font.ppm\r\nN dinput.dll\r\nN sttalauncher.exe\r\n"
                        "N sttafix-LICENSE.txt\r\nN sttafix-NOTICE.txt\r\n");
    join(p, game, L"sttafix-backup\\StarshipTroopers.exe");
    SetFileAttributesW(p, FILE_ATTRIBUTE_READONLY);   /* wie eine Kopie von der CD */

    check(core_is_installed(game), "Manifest erkannt");
    check(core_detect(game, &v) == 2, "unbekannte Exe abgelehnt");
    check(core_undo(game, L"sttalauncher.exe") == 0, "core_undo meldet Erfolg");
    check(has(game, L"StarshipTroopers.exe", "original exe"), "Exe zurück");
    check(has(game, L"FONTS\\Textures\\font.ppm", "original font"), "Unterordner-Datei zurück");
    check(has(game, L"D3D.dll", "d3d"), "nicht betroffene Datei unverändert");
    join(p, game, L"dinput.dll");
    check(!file_exists(p), "neue Datei entfernt");
    join(p, game, L"sttalauncher.exe");
    check(!file_exists(p), "Launcher entfernt");
    join(p, game, L"sttafix-LICENSE.txt");
    check(!file_exists(p), "Lizenz entfernt");
    join(p, game, L"sttafix-NOTICE.txt");
    check(!file_exists(p), "NOTICE entfernt");
    join(p, game, BACKUP_DIR);
    check(GetFileAttributesW(p) == INVALID_FILE_ATTRIBUTES, "Sicherung entfernt");
    check(!core_is_installed(game), "nicht mehr installiert");
    check(core_undo(game, NULL) == 2, "zweites Undo meldet: nicht installiert");
    pkg_has_license = 0;
    check(core_license_files(lic) == 0, "Paket ohne Lizenztexte: keine Einträge");

    /* aufräumen */
    join(p, game, L"StarshipTroopers.exe"); SetFileAttributesW(p, FILE_ATTRIBUTE_NORMAL); DeleteFileW(p);
    join(p, game, L"FONTS\\Textures\\font.ppm"); DeleteFileW(p);
    join(p, game, L"D3D.dll"); DeleteFileW(p);
    join(p, game, L"FONTS\\Textures"); RemoveDirectoryW(p);
    join(p, game, L"FONTS"); RemoveDirectoryW(p);
    RemoveDirectoryW(game);

    if (failures) return 1;
    printf("patchcore ok\n");
    return 0;
}
