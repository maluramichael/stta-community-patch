/*
 * Kern von Patcher (sttapatch.exe, Konsole) und Setup/Launcher (sttasetup.exe, Fenster): Fassung erkennen,
 * Dateien im Speicher erzeugen und prüfen, Originale sichern, ersetzen, zurückholen.
 *
 * Wer diese Datei einbindet, definiert vorher:
 *   static void say(const wchar_t *fmt, ...);                         Meldung (Konsole bzw. Fenster)
 *   static unsigned char *pkg_load(const wchar_t *name, DWORD *len);  Paketdatei (data\<name> bzw. Ressource),
 *                                                                     Freigabe mit HeapFree
 *
 * Format von sttafix-backup\files.txt (seit 0.1.0, nicht ändern: sttapatch 0.1.0 und dieser Kern müssen
 * gegenseitig deinstallieren können): eine Zeile pro Datei, "B <pfad>" gesichert, "N <pfad>" neu angelegt,
 * Pfade relativ zum Spielordner, ASCII, CRLF.
 */
#ifndef PATCHCORE_H
#define PATCHCORE_H

#include <windows.h>
#include "sha256.h"
#include "delta.h"
#include "patch_table.h"

#define BACKUP_DIR L"sttafix-backup"
#define MANIFEST L"sttafix-backup\\files.txt"
#define MAX_TODO 16
/* Eintrag unter "Apps" bzw. "Software" der Systemsteuerung, angelegt vom Setup */
#define UNINSTALL_KEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\STTACommunityPatch"

static void say(const wchar_t *fmt, ...);
static unsigned char *pkg_load(const wchar_t *name, DWORD *len);

struct todo {
    const wchar_t *rel;
    unsigned char *data;
    DWORD len;
};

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

static int core_is_installed(const wchar_t *game)
{
    wchar_t path[MAX_PATH];
    return join(path, game, MANIFEST) && file_exists(path);
}

/* Fassung erkennen. 0 = bekannt (*out gesetzt), 2 = Fehler (Meldung per say). */
static int core_detect(const wchar_t *game, const struct patch_version **out)
{
    wchar_t path[MAX_PATH];
    unsigned char *exe, *d3d;
    DWORD exe_len, d3d_len;
    char exe_hex[65], d3d_hex[65];
    const struct patch_version *v = NULL;
    int i;

    join(path, game, L"StarshipTroopers.exe");
    exe = read_file(path, &exe_len);
    join(path, game, L"D3D.dll");
    d3d = read_file(path, &d3d_len);
    if (!exe || !d3d) {
        say(L"Cannot read StarshipTroopers.exe or D3D.dll in %s", game);
        if (exe) HeapFree(GetProcessHeap(), 0, exe);
        if (d3d) HeapFree(GetProcessHeap(), 0, d3d);
        return 2;
    }
    sha256_hex(exe, exe_len, exe_hex);
    sha256_hex(d3d, d3d_len, d3d_hex);
    HeapFree(GetProcessHeap(), 0, exe);
    HeapFree(GetProcessHeap(), 0, d3d);
    for (i = 0; i < (int)(sizeof patch_versions / sizeof patch_versions[0]); i++)
        if (lstrcmpA(exe_hex, patch_versions[i].exe_sha) == 0) v = &patch_versions[i];
    if (!v) {
        say(L"Unknown StarshipTroopers.exe (SHA256 %S).", exe_hex);
        say(L"Supported: unmodified 1.0 (CD), patch 1.1 or Nvidia patch.");
        return 2;
    }
    if (lstrcmpA(d3d_hex, v->d3d_sha) != 0) {
        say(L"StarshipTroopers.exe is %s, but D3D.dll does not belong to it (SHA256 %S).", v->name, d3d_hex);
        say(L"Restore the original D3D.dll of that version and try again.");
        return 2;
    }
    *out = v;
    return 0;
}

/* Lizenz und NOTICE für den Spielordner: Apache-2.0 verlangt beide bei jeder Weitergabe. Das Setup bettet sie
   ein (src/patcher/CMakeLists.txt), sie landen als neu angelegte Dateien im Manifest, die Deinstallation
   entfernt sie wieder. Füllt extra und gibt die Zahl der Einträge zurück, 0 wenn das Paket sie nicht enthält. */
static const wchar_t *const license_files[2] = { L"sttafix-LICENSE.txt", L"sttafix-NOTICE.txt" };

static int core_license_files(struct todo *extra)
{
    int i;
    for (i = 0; i < 2; i++) {
        extra[i].rel = license_files[i];
        extra[i].data = pkg_load(license_files[i], &extra[i].len);
        if (!extra[i].data) {
            if (i) HeapFree(GetProcessHeap(), 0, extra[0].data);
            return 0;
        }
    }
    return 2;
}

/*
 * Patch einspielen. extra: zusätzliche Dateien für den Spielordner (z. B. der Launcher), landen wie
 * dinput.dll im Manifest. confirm: Rückfrage vor dem Schreiben (NULL = ohne). 0 ok, 1 abgebrochen, 2 Fehler.
 */
static int core_install(const wchar_t *game, const struct todo *extra, int n_extra, int (*confirm)(void))
{
    wchar_t path[MAX_PATH], src_path[MAX_PATH], backup[MAX_PATH];
    unsigned char *dinput;
    DWORD dinput_len;
    char manifest[4096];
    const struct patch_version *v;
    struct todo todo[MAX_TODO];
    int n_todo = 0, i, mpos = 0, ok;

    if (core_detect(game, &v)) return 2;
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
        delta = pkg_load(s->delta, &delta_len);
        out_len = delta ? delta_new_size(delta, delta_len) : 0;
        out = out_len ? HeapAlloc(GetProcessHeap(), 0, out_len) : NULL;
        if (!out || !delta_apply(old, old_len, delta, delta_len, out, out_len) || !same_hash(out, out_len, s->dst_sha)) {
            say(L"Patch data %s is missing or damaged. Download the package again.", s->delta);
            return 2;
        }
        HeapFree(GetProcessHeap(), 0, old);
        HeapFree(GetProcessHeap(), 0, delta);
        todo[n_todo].rel = s->dst;
        todo[n_todo].data = out;
        todo[n_todo].len = out_len;
        n_todo++;
    }
    dinput = pkg_load(L"dinput.dll", &dinput_len);
    if (!dinput) {
        say(L"dinput.dll is missing in the package. Download the package again.");
        return 2;
    }
    todo[n_todo].rel = L"dinput.dll";
    todo[n_todo].data = dinput;
    todo[n_todo].len = dinput_len;
    n_todo++;
    for (i = 0; i < n_extra && n_todo < MAX_TODO; i++) todo[n_todo++] = extra[i];

    say(L"Files to write:");
    for (i = 0; i < n_todo; i++) say(L"  %s", todo[i].rel);
    if (confirm && !confirm()) return 1;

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
            say(L"Writing %s failed (error %lu). Uninstall the patch to restore the originals.",
                todo[i].rel, GetLastError());
            return 2;
        }
    }
    say(L"Done. Starship Troopers is now on the Nvidia patch with the community fixes.");
    say(L"Originals are in %s.", BACKUP_DIR);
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

/* Eintrag in "Apps" und Desktop-Verknüpfung des Setups entfernen, falls sie zu diesem Spielordner gehören */
static void remove_setup_traces(const wchar_t *game)
{
    HKEY k;
    wchar_t loc[MAX_PATH], lnk[MAX_PATH];
    DWORD size = sizeof loc, type;
    int mine;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, UNINSTALL_KEY, 0, KEY_READ, &k) != ERROR_SUCCESS) return;
    mine = RegQueryValueExW(k, L"InstallLocation", NULL, &type, (BYTE *)loc, &size) == ERROR_SUCCESS
        && type == REG_SZ && size < sizeof loc && (loc[size / sizeof(wchar_t)] = 0, !lstrcmpiW(loc, game));
    size = sizeof lnk;
    if (mine && RegQueryValueExW(k, L"Shortcut", NULL, &type, (BYTE *)lnk, &size) == ERROR_SUCCESS
        && type == REG_SZ && size < sizeof lnk) {
        lnk[size / sizeof(wchar_t)] = 0;
        DeleteFileW(lnk);
    }
    RegCloseKey(k);
    if (mine) RegDeleteKeyW(HKEY_CURRENT_USER, UNINSTALL_KEY);
}

/* Originale zurückholen. skip: Datei, die nicht gelöscht werden kann, weil sie gerade läuft (NULL = keine),
   bleibt stehen und wird beim nächsten Neustart gelöscht. 0 ok, 2 Fehler. */
static int core_undo(const wchar_t *game, const wchar_t *skip)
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
                if (kind == 'N' && skip && !lstrcmpiW(rel, skip)) {
                    if (!DeleteFileW(path)) MoveFileExW(path, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
                    say(L"  removed  %s", rel);
                } else if (kind == 'B' && !CopyFileW(saved, path, FALSE)) {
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
    remove_setup_traces(game);
    say(L"Done. The original files are back.");
    return 0;
}

#endif
