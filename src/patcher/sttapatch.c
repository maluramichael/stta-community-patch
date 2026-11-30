/*
 * STTA Community Patch: Installer und Deinstaller (Konsole, ab Windows XP SP3, ohne C-Laufzeit).
 *
 *   sttapatch.exe [Spielordner]          Patch einspielen (ohne Ordner: Ordner des Patchers, wenn dort
 *                                        StarshipTroopers.exe liegt, sonst Auswahl-Dialog)
 *   sttapatch.exe /undo [Spielordner]    Originaldateien zurückholen
 *
 * Erkennt die Fassung über SHA256 von StarshipTroopers.exe und D3D.dll (1.0 CD, Patch 1.1,
 * Nvidia-Patch), baut daraus per Byte-Delta (data/*.dlt, tools/make_patch.py) den Stand des
 * Nvidia-Patches und legt data/dinput.dll in den Spielordner. Alles wird vorher im Speicher erzeugt und
 * per SHA256 geprüft, erst dann werden die Originale nach sttafix-backup/ gesichert und ersetzt.
 * sttafix-backup/files.txt merkt sich, was gesichert (B) und was neu angelegt (N) wurde.
 * Die Logik dafür steht in patchcore.h und wird mit sttasetup.exe (Setup und Launcher) geteilt.
 *
 * Ausgaben auf Englisch (öffentliches Paket), Kommentare deutsch wie im übrigen Repo.
 */
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdarg.h>

static HANDLE out_h;
static int interactive;

static void say(const wchar_t *fmt, ...);
#include "patchcore.h"

static void say(const wchar_t *fmt, ...)
{
    wchar_t buf[1100];
    char utf8[3300];
    DWORD n, mode;
    va_list ap;
    va_start(ap, fmt);
    n = (DWORD)wvsprintfW(buf, fmt, ap);
    va_end(ap);
    buf[n++] = L'\r';
    buf[n++] = L'\n';
    if (GetConsoleMode(out_h, &mode)) {
        WriteConsoleW(out_h, buf, n, &n, NULL);
    } else {
        n = (DWORD)WideCharToMultiByte(CP_UTF8, 0, buf, (int)n, utf8, sizeof utf8, NULL, NULL);
        WriteFile(out_h, utf8, n, &n, NULL);
    }
}

/* Antwort von der Konsole, 1 = ja. def gilt bei leerer Eingabe. */
static int ask(const wchar_t *question, int def)
{
    wchar_t buf[16];
    DWORD n = 0;
    say(L"%s %s", question, def ? L"[Y/n]" : L"[y/N]");
    if (!ReadConsoleW(GetStdHandle(STD_INPUT_HANDLE), buf, 15, &n, NULL) || n == 0) return def;
    if (buf[0] == L'\r' || buf[0] == L'\n') return def;
    return buf[0] == L'y' || buf[0] == L'Y' || buf[0] == L'j' || buf[0] == L'J';
}

static void pause_if_interactive(void)
{
    wchar_t buf[16];
    DWORD n;
    if (!interactive) return;
    say(L"Press Enter to close.");
    ReadConsoleW(GetStdHandle(STD_INPUT_HANDLE), buf, 15, &n, NULL);
}

static wchar_t data_dir[MAX_PATH];

static unsigned char *pkg_load(const wchar_t *name, DWORD *len)
{
    wchar_t path[MAX_PATH];
    return join(path, data_dir, name) ? read_file(path, len) : NULL;
}

static int confirm_install(void)
{
    return !interactive || ask(L"Install the community patch?", 1);
}

static int browse_for_game(wchar_t *out)
{
    BROWSEINFOW bi;
    LPITEMIDLIST pidl;
    int ok;
    CoInitialize(NULL);
    ZeroMemory(&bi, sizeof bi);
    bi.lpszTitle = L"Select the Starship Troopers game folder";
    bi.ulFlags = BIF_RETURNONLYFSDIRS;
    pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return 0;
    ok = SHGetPathFromIDListW(pidl, out);
    CoTaskMemFree(pidl);
    return ok;
}

static int run(void)
{
    wchar_t pkg[MAX_PATH], game[MAX_PATH], path[MAX_PATH];
    wchar_t **argv;
    int argc, i, do_undo = 0, have_game = 0;
    wchar_t *slash = NULL, *p;

    out_h = GetStdHandle(STD_OUTPUT_HANDLE);
    argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    interactive = argc <= 1;
    say(L"STTA Community Patch for Starship Troopers: Terran Ascendancy");
    for (i = 1; argv && i < argc; i++) {
        if (!lstrcmpiW(argv[i], L"/undo") || !lstrcmpiW(argv[i], L"-undo") || !lstrcmpiW(argv[i], L"--undo")) {
            do_undo = 1;
        } else if (argv[i][0] == L'/' && argv[i][1] && !argv[i][2]) {
            say(L"Usage: sttapatch [/undo] [game folder]");
            return 1;
        } else if (lstrlenW(argv[i]) < MAX_PATH) {
            lstrcpyW(game, argv[i]);
            have_game = 1;
        } else {
            say(L"Path too long.");
            return 2;
        }
    }
    GetModuleFileNameW(NULL, pkg, MAX_PATH);
    for (p = pkg; *p; p++) if (*p == L'\\') slash = p;
    if (slash) *slash = 0;
    if (lstrlenW(pkg) > MAX_PATH - 64) {
        say(L"The patcher folder path is too long. Extract the package to a shorter path.");
        return 2;
    }
    if (!have_game) {
        join(path, pkg, L"StarshipTroopers.exe");
        if (file_exists(path)) {
            lstrcpyW(game, pkg);
        } else if (!browse_for_game(game)) {
            say(L"No folder selected.");
            return 1;
        }
    }
    i = lstrlenW(game);
    while (i > 3 && game[i - 1] == L'\\') game[--i] = 0;
    /* Platz für den längsten Pfad darunter (sttafix-backup\FONTS\Textures\verdana.ppm.new), sonst
       schlägt join() fehl und ließe einen alten Pfad im Puffer stehen */
    if (i > MAX_PATH - 64) {
        say(L"Path too long: %s", game);
        return 2;
    }
    join(path, game, L"StarshipTroopers.exe");
    if (!file_exists(path)) {
        say(L"No StarshipTroopers.exe in %s", game);
        return 2;
    }
    join(path, game, MANIFEST);
    if (file_exists(path)) {
        if (do_undo || (interactive && ask(L"The community patch is installed. Remove it and restore the originals?", 0)))
            return core_undo(game, NULL);
        say(L"The community patch is already installed. Run \"sttapatch /undo\" to remove it.");
        return interactive ? 0 : 1;
    }
    if (do_undo) return core_undo(game, NULL);
    join(data_dir, pkg, L"data");
    i = core_install(game, NULL, 0, confirm_install);
    if (i == 0) say(L"Run \"sttapatch /undo\" to restore them.");
    return i;
}

void __cdecl entry(void)
{
    int rc = run();
    pause_if_interactive();
    ExitProcess((UINT)rc);
}
