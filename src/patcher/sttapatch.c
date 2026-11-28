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
 *
 * Ausgaben auf Englisch (öffentliches Paket), Kommentare deutsch wie im übrigen Repo.
 */
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <stdarg.h>
#include "sha256.h"
#include "delta.h"
#include "patch_table.h"

#define BACKUP_DIR L"sttafix-backup"
#define MANIFEST L"sttafix-backup\\files.txt"
#define MAX_TODO 16

struct todo {
    const wchar_t *rel;
    unsigned char *data;
    DWORD len;
};

static HANDLE out_h;
static int interactive;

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

/* out = dir + "\" + rel, 0 wenn zu lang */
static int join(wchar_t *out, const wchar_t *dir, const wchar_t *rel)
{
    int n = lstrlenW(dir);
    if (n + 1 + lstrlenW(rel) >= MAX_PATH) return 0;
    lstrcpyW(out, dir);
    if (n > 0 && out[n - 1] != L'\\') lstrcatW(out, L"\\");
    lstrcatW(out, rel);
    return 1;
}

static int file_exists(const wchar_t *path)
{
    DWORD a = GetFileAttributesW(path);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

/* ganze Datei lesen, NULL wenn nicht vorhanden oder nicht lesbar. Freigabe mit HeapFree. */
static unsigned char *read_file(const wchar_t *path, DWORD *len)
{
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    unsigned char *buf;
    DWORD got = 0;
    if (f == INVALID_HANDLE_VALUE) return NULL;
    *len = GetFileSize(f, NULL);
    buf = *len == INVALID_FILE_SIZE ? NULL : HeapAlloc(GetProcessHeap(), 0, *len ? *len : 1);
    if (buf && (!ReadFile(f, buf, *len, &got, NULL) || got != *len)) {
        HeapFree(GetProcessHeap(), 0, buf);
        buf = NULL;
    }
    CloseHandle(f);
    return buf;
}

/* fehlende Ordner auf dem Weg zu path anlegen */
static void make_parent_dirs(const wchar_t *path)
{
    wchar_t dir[MAX_PATH];
    int i;
    lstrcpyW(dir, path);
    for (i = 3; dir[i]; i++) {   /* nach "X:\" bzw. "\\" anfangen */
        if (dir[i] == L'\\') {
            dir[i] = 0;
            CreateDirectoryW(dir, NULL);
            dir[i] = L'\\';
        }
    }
}

/* über eine Zwischendatei schreiben, dann ersetzen. Schreibschutz (CD-Kopien) vorher entfernen. */
static int write_file(const wchar_t *path, const unsigned char *data, DWORD len)
{
    wchar_t tmp[MAX_PATH];
    HANDLE f;
    DWORD done = 0;
    if (lstrlenW(path) + 5 >= MAX_PATH) return 0;
    lstrcpyW(tmp, path);
    lstrcatW(tmp, L".new");
    make_parent_dirs(path);
    f = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    if (!WriteFile(f, data, len, &done, NULL) || done != len) {
        CloseHandle(f);
        DeleteFileW(tmp);
        return 0;
    }
    CloseHandle(f);
    SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL);
    if (!MoveFileExW(tmp, path, MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(tmp);
        return 0;
    }
    return 1;
}

static int same_hash(const unsigned char *data, DWORD len, const char *expect)
{
    char hex[65];
    sha256_hex(data, len, hex);
    return lstrcmpA(hex, expect) == 0;
}

/* Zeile "B <pfad>" bzw. "N <pfad>" an den Manifest-Puffer hängen (Pfade sind ASCII) */
static void manifest_add(char *buf, int *pos, int size, char kind, const wchar_t *rel)
{
    int i;
    if (*pos + lstrlenW(rel) + 4 >= size) return;
    buf[(*pos)++] = kind;
    buf[(*pos)++] = ' ';
    for (i = 0; rel[i]; i++) buf[(*pos)++] = (char)rel[i];
    buf[(*pos)++] = '\r';
    buf[(*pos)++] = '\n';
}

static int install(const wchar_t *game, const wchar_t *pkg)
{
    wchar_t path[MAX_PATH], src_path[MAX_PATH], backup[MAX_PATH], data_dir[MAX_PATH];
    unsigned char *exe, *d3d, *dinput;
    DWORD exe_len, d3d_len, dinput_len;
    char exe_hex[65], d3d_hex[65], manifest[4096];
    const struct patch_version *v = NULL;
    struct todo todo[MAX_TODO];
    int n_todo = 0, i, mpos = 0, ok;

    join(data_dir, pkg, L"data");
    join(path, game, L"StarshipTroopers.exe");
    exe = read_file(path, &exe_len);
    join(path, game, L"D3D.dll");
    d3d = read_file(path, &d3d_len);
    if (!exe || !d3d) {
        say(L"Cannot read StarshipTroopers.exe or D3D.dll in %s", game);
        return 2;
    }
    sha256_hex(exe, exe_len, exe_hex);
    sha256_hex(d3d, d3d_len, d3d_hex);
    for (i = 0; i < (int)(sizeof patch_versions / sizeof patch_versions[0]); i++)
        if (lstrcmpA(exe_hex, patch_versions[i].exe_sha) == 0) v = &patch_versions[i];
    if (!v) {
        say(L"Unknown StarshipTroopers.exe (SHA256 %S).", exe_hex);
        say(L"Supported: unmodified 1.0 (CD), patch 1.1 or Nvidia patch.");
        return 2;
    }
    if (lstrcmpA(d3d_hex, v->d3d_sha) != 0) {
        say(L"StarshipTroopers.exe is %s, but D3D.dll does not belong to it (SHA256 %S).", v->name, d3d_hex);
        say(L"Restore the original D3D.dll of that version and run the patcher again.");
        return 2;
    }
    say(L"Found: Starship Troopers %s in %s", v->name, game);

    /* alles im Speicher erzeugen und prüfen, bevor etwas geschrieben wird */
    for (i = 0; i < v->n_steps; i++) {
        const struct patch_step *s = &v->steps[i];
        unsigned char *old, *delta, *out;
        DWORD old_len, delta_len, out_len, cur_len;
        join(path, game, s->dst);
        if ((out = read_file(path, &cur_len)) != NULL) {
            ok = same_hash(out, cur_len, s->dst_sha);
            HeapFree(GetProcessHeap(), 0, out);
            if (ok) continue;   /* schon im Zielstand */
        }
        join(src_path, game, s->src);
        old = read_file(src_path, &old_len);
        if (!old || !same_hash(old, old_len, s->src_sha)) {
            say(L"%s is missing or modified. Expected the original file of %s.", s->src, v->name);
            return 2;
        }
        join(path, data_dir, s->delta);
        delta = read_file(path, &delta_len);
        out_len = delta ? delta_new_size(delta, delta_len) : 0;
        out = out_len ? HeapAlloc(GetProcessHeap(), 0, out_len) : NULL;
        if (!out || !delta_apply(old, old_len, delta, delta_len, out, out_len) || !same_hash(out, out_len, s->dst_sha)) {
            say(L"Patch data %s is missing or damaged. Extract the whole package again.", s->delta);
            return 2;
        }
        HeapFree(GetProcessHeap(), 0, old);
        HeapFree(GetProcessHeap(), 0, delta);
        todo[n_todo].rel = s->dst;
        todo[n_todo].data = out;
        todo[n_todo].len = out_len;
        n_todo++;
    }
    join(path, pkg, L"data\\dinput.dll");
    dinput = read_file(path, &dinput_len);
    if (!dinput) {
        say(L"data\\dinput.dll is missing. Extract the whole package again.");
        return 2;
    }
    todo[n_todo].rel = L"dinput.dll";
    todo[n_todo].data = dinput;
    todo[n_todo].len = dinput_len;
    n_todo++;

    say(L"Files to write:");
    for (i = 0; i < n_todo; i++) say(L"  %s", todo[i].rel);
    if (interactive && !ask(L"Install the community patch?", 1)) return 1;

    /* Sicherung und Manifest zuerst, dann ersetzen */
    join(backup, game, BACKUP_DIR);
    CreateDirectoryW(backup, NULL);
    for (i = 0; i < n_todo; i++) {
        join(path, game, todo[i].rel);
        if (file_exists(path)) {
            join(src_path, backup, todo[i].rel);
            make_parent_dirs(src_path);
            if (!CopyFileW(path, src_path, FALSE)) {
                say(L"Backup of %s failed (error %lu). Nothing was changed.", todo[i].rel, GetLastError());
                return 2;
            }
            manifest_add(manifest, &mpos, sizeof manifest, 'B', todo[i].rel);
        } else {
            manifest_add(manifest, &mpos, sizeof manifest, 'N', todo[i].rel);
        }
    }
    join(path, game, MANIFEST);
    if (!write_file(path, (unsigned char *)manifest, (DWORD)mpos)) {
        say(L"Cannot write %s (error %lu). Nothing was changed.", MANIFEST, GetLastError());
        return 2;
    }
    for (i = 0; i < n_todo; i++) {
        join(path, game, todo[i].rel);
        if (!write_file(path, todo[i].data, todo[i].len)) {
            say(L"Writing %s failed (error %lu). Run \"sttapatch /undo\" to restore the originals.",
                todo[i].rel, GetLastError());
            return 2;
        }
    }
    say(L"Done. Starship Troopers is now on the Nvidia patch with the community fixes.");
    say(L"Originals are in %s. Run \"sttapatch /undo\" to restore them.", BACKUP_DIR);
    return 0;
}

/* leere Ordner von path aufwärts bis stop entfernen */
static void remove_empty_dirs(const wchar_t *path, int stop_len)
{
    wchar_t dir[MAX_PATH];
    int i;
    lstrcpyW(dir, path);
    for (i = lstrlenW(dir) - 1; i > stop_len; i--) {
        if (dir[i] == L'\\') {
            dir[i] = 0;
            if (!RemoveDirectoryW(dir)) return;
        }
    }
}

static int undo(const wchar_t *game)
{
    wchar_t path[MAX_PATH], saved[MAX_PATH], backup[MAX_PATH], rel[MAX_PATH];
    unsigned char *m;
    DWORD len, i = 0;
    int failed = 0, pass;

    join(path, game, MANIFEST);
    m = read_file(path, &len);
    if (!m) {
        say(L"The community patch is not installed in %s (no %s).", game, MANIFEST);
        return 2;
    }
    join(backup, game, BACKUP_DIR);
    /* 1. Durchgang: zurückholen, 2. Durchgang: Sicherung aufräumen (nur wenn alles geklappt hat) */
    for (pass = 0; pass < 2; pass++) {
        if (pass == 1 && failed) break;
        for (i = 0; i < len;) {
            char kind = (char)m[i];
            int r = 0;
            i += 2;
            while (i < len && m[i] != '\r' && m[i] != '\n' && r < MAX_PATH - 1) rel[r++] = m[i++];
            rel[r] = 0;
            while (i < len && (m[i] == '\r' || m[i] == '\n')) i++;
            if (!r) continue;
            join(path, game, rel);
            join(saved, backup, rel);
            if (pass == 0) {
                SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL);
                if (kind == 'B' && !CopyFileW(saved, path, FALSE)) {
                    say(L"Restoring %s failed (error %lu).", rel, GetLastError());
                    failed = 1;
                } else if (kind == 'N' && !DeleteFileW(path) && GetLastError() != ERROR_FILE_NOT_FOUND) {
                    say(L"Removing %s failed (error %lu).", rel, GetLastError());
                    failed = 1;
                } else {
                    say(L"  %s %s", kind == 'B' ? L"restored" : L"removed ", rel);
                }
            } else if (kind == 'B') {
                SetFileAttributesW(saved, FILE_ATTRIBUTE_NORMAL);   /* CopyFile übernimmt den Schreibschutz */
                DeleteFileW(saved);
                remove_empty_dirs(saved, lstrlenW(backup));
            }
        }
    }
    HeapFree(GetProcessHeap(), 0, m);
    if (failed) {
        say(L"Some files could not be restored. The backup in %s was kept.", BACKUP_DIR);
        return 2;
    }
    join(path, game, MANIFEST);
    DeleteFileW(path);
    RemoveDirectoryW(backup);
    join(path, game, L"sttafix.log");   /* Protokoll der DLL */
    DeleteFileW(path);
    say(L"Done. The original files are back.");
    return 0;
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
            return undo(game);
        say(L"The community patch is already installed. Run \"sttapatch /undo\" to remove it.");
        return interactive ? 0 : 1;
    }
    if (do_undo) return undo(game);
    return install(game, pkg);
}

void __cdecl entry(void)
{
    int rc = run();
    pause_if_interactive();
    ExitProcess((UINT)rc);
}
