/*
 * STTA Community Patch: Setup und Launcher in einer Datei (Fenster, ab Windows XP SP3, ohne C-Laufzeit).
 *
 *   sttasetup.exe                          Setup: Spielordner suchen, Patch einspielen, Launcher anlegen
 *   sttalauncher.exe (im Spielordner)      Launcher: Einstellungen, Spiel starten, Patch entfernen
 *   ... /install "<ordner>" [/noshortcut] [/quiet]
 *   ... /uninstall "<ordner>" [/yes] [/quiet]
 *   sttalauncher.exe -skipintro            Intro-Filme bei diesem Start überspringen
 *
 * Dieselbe Exe ist beides: Liegt sie in einem Spielordner mit installiertem Patch, ist sie der Launcher,
 * sonst das Setup. Das Setup kopiert sich selbst als sttalauncher.exe in den Spielordner (steht im
 * Manifest als neu angelegte Datei, die Deinstallation entfernt sie), legt einen Eintrag unter "Apps"
 * (HKCU\...\Uninstall\STTACommunityPatch) und auf Wunsch eine Desktop-Verknüpfung an.
 *
 * Payload: Deltas und dinput.dll stecken als RCDATA in der Exe (payload.h und payload-<config>.rc erzeugt
 * CMake). Patch-Logik und Sicherung kommen aus patchcore.h, wie bei sttapatch.exe.
 *
 * Rechte: Das Manifest verlangt asInvoker, damit Windows Dateizugriffe nicht virtualisiert. Ist der
 * Spielordner nicht beschreibbar (C:\Program Files), startet sich das Programm mit "runas" neu.
 *
 * Einstellungen des Launchers: die Registry-Werte, die das Konfigurationsprogramm des Spiels schreibt
 * (docs/testaufbau.md). Das Spiel ist 32 Bit ohne Manifest, Windows virtualisiert seine HKLM-Zugriffe:
 * es liest zuerst HKCU\Software\Classes\VirtualStore\MACHINE\SOFTWARE[\WOW6432Node]\BTS, dann HKLM.
 * Der Launcher schreibt deshalb beide Stellen (HKLM nur, wenn er darf).
 *
 * STTAFIX_BACKGROUND=1: Testlauf, Fenster ohne Aktivierung hinter allen anderen (Screenshots per PrintWindow).
 * Ein von dort gestartetes Spiel erbt die Variable.
 *
 * Ausgaben auf Englisch (öffentliches Paket), Kommentare deutsch wie im übrigen Repo.
 */
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commctrl.h>
#include <stdarg.h>
#include "sttasetup_ids.h"

#ifndef STTAFIX_VERSION
#define STTAFIX_VERSION "dev"
#endif
#define WIDEN2(x) L##x
#define WIDEN(x) WIDEN2(x)
#define VERSION_W WIDEN(STTAFIX_VERSION)

#define TITLE L"STTA Community Patch"
#define LAUNCHER_EXE L"sttalauncher.exe"
#define SHORTCUT_NAME L"Starship Troopers (Community Patch).lnk"
#define OWN_KEY L"Software\\STTACommunityPatch"
#define BTS_GENERAL L"SPPD\\v1.00.000\\Display\\General"
#define BTS_PREFS L"SPPD\\v1.00.000\\Display\\{5D81DC88-A7D2-4BFE-AF63-9CA4C08B4BEE}\\Preferences"
#ifndef BCM_SETSHIELD
#define BCM_SETSHIELD 0x160C
#endif

static wchar_t logbuf[16384];
static int loglen, mute, quiet, elevated_run;
static wchar_t lastmsg[1100];
static HWND log_hwnd;
static wchar_t self_path[MAX_PATH], self_dir[MAX_PATH];
static int background, dialog_result;
static int skip_intro_switch;   /* -skipintro: Filme überspringen, ohne die Einstellung zu ändern */

static void say(const wchar_t *fmt, ...)
{
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = wvsprintfW(lastmsg, fmt, ap);
    va_end(ap);
    if (mute || loglen + n + 3 >= (int)(sizeof logbuf / sizeof logbuf[0])) return;
    lstrcpyW(logbuf + loglen, lastmsg);
    loglen += n;
    logbuf[loglen++] = L'\r';
    logbuf[loglen++] = L'\n';
    logbuf[loglen] = 0;
    if (log_hwnd) {
        ShowWindow(log_hwnd, SW_SHOW);
        SetWindowTextW(log_hwnd, logbuf);
        SendMessageW(log_hwnd, EM_LINESCROLL, 0, 0xFFFF);
    }
}

#include "patchcore.h"
#include "dgvconf.h"
#include "skipintro.h"
#include "payload.h"

static unsigned char *pkg_load(const wchar_t *name, DWORD *len)
{
    int i;
    HRSRC r;
    HGLOBAL g;
    unsigned char *buf;
    for (i = 0; i < (int)(sizeof payload / sizeof payload[0]); i++) {
        if (lstrcmpiW(payload[i].name, name)) continue;
        r = FindResourceW(NULL, MAKEINTRESOURCEW(payload[i].id), (LPCWSTR)RT_RCDATA);
        if (!r || !(g = LoadResource(NULL, r))) return NULL;
        *len = SizeofResource(NULL, r);
        buf = HeapAlloc(GetProcessHeap(), 0, *len ? *len : 1);
        if (buf) CopyMemory(buf, LockResource(g), *len);
        return buf;
    }
    return NULL;
}

/* ---------- kleine Helfer ---------- */

static int is_vista(void)
{
    /* GetVersion: ohne Kompatibilitäts-Manifest höchstens 6.2, für ">= Vista" reicht das */
#pragma warning(suppress: 4996)
    return LOBYTE(LOWORD(GetVersion())) >= 6;
}

static void trim_dir(wchar_t *d)
{
    int n = lstrlenW(d);
    while (n > 3 && d[n - 1] == L'\\') d[--n] = 0;
}

static void strip_last(wchar_t *path)
{
    wchar_t *p, *slash = NULL;
    for (p = path; *p; p++) if (*p == L'\\') slash = p;
    if (slash) *slash = 0;
}

static const wchar_t *last_part(const wchar_t *path)
{
    const wchar_t *p, *r = path;
    for (p = path; *p; p++) if (*p == L'\\') r = p + 1;
    return r;
}

static int contains(const wchar_t *hay, const wchar_t *needle)
{
    int i, j;
    for (i = 0; hay[i]; i++) {
        for (j = 0; needle[j] && hay[i + j] == needle[j]; j++) {}
        if (!needle[j]) return 1;
    }
    return 0;
}

static int game_ok(const wchar_t *dir)
{
    wchar_t p[MAX_PATH];
    return dir[0] && join(p, dir, L"StarshipTroopers.exe") && file_exists(p);
}

/* Spielordner nicht beschreibbar und Windows mit UAC: dann muss das Programm mit runas neu starten */
static int needs_elevation(const wchar_t *dir)
{
    wchar_t p[MAX_PATH];
    HANDLE f;
    if (!is_vista() || !join(p, dir, L"sttafix-write-test.tmp")) return 0;
    f = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (f != INVALID_HANDLE_VALUE) {
        CloseHandle(f);
        return 0;
    }
    return GetLastError() == ERROR_ACCESS_DENIED;
}

static int relaunch(const wchar_t *exe, const wchar_t *args, int elevate)
{
    SHELLEXECUTEINFOW sei;
    ZeroMemory(&sei, sizeof sei);
    sei.cbSize = sizeof sei;
    sei.fMask = SEE_MASK_NOASYNC;
    sei.lpVerb = elevate ? L"runas" : NULL;
    sei.lpFile = exe;
    sei.lpParameters = args;
    sei.nShow = SW_SHOWNORMAL;
    return ShellExecuteExW(&sei);
}

static int reg_str(HKEY root, const wchar_t *key, const wchar_t *name, wchar_t *out, DWORD chars)
{
    HKEY k;
    DWORD size = (chars - 1) * sizeof(wchar_t), type;
    int ok = 0;
    if (RegOpenKeyExW(root, key, 0, KEY_READ, &k) != ERROR_SUCCESS) return 0;
    if (RegQueryValueExW(k, name, NULL, &type, (BYTE *)out, &size) == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ)) {
        out[size / sizeof(wchar_t)] = 0;
        ok = 1;
    }
    RegCloseKey(k);
    return ok;
}

static void reg_set_str(HKEY k, const wchar_t *name, const wchar_t *v)
{
    RegSetValueExW(k, name, 0, REG_SZ, (const BYTE *)v, (lstrlenW(v) + 1) * sizeof(wchar_t));
}

static void reg_set_dword(HKEY k, const wchar_t *name, DWORD v)
{
    RegSetValueExW(k, name, 0, REG_DWORD, (const BYTE *)&v, sizeof v);
}

/* ---------- Spielordner finden (Setup) ---------- */

/* Der Original-Installer (InstallShield) nutzt laut value.shl PRODUCT_KEY=StarshipTroopers.exe, also
   vermutlich App Paths\StarshipTroopers.exe. Dazu die Uninstall-Einträge und zwei übliche Ordner.
   auf dem XP-Testrechner (Original-Installer) findet das Setup den Ordner, welcher Weg greift, ist nicht einzeln
   geprüft. Findet sich nichts, wählt der Spieler den Ordner. */
static int find_game(wchar_t *out)
{
    static const wchar_t *guesses[] = { L"\\Hasbro Interactive\\Starship Troopers", L"\\Starship Troopers" };
    const wchar_t *ukey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall";
    wchar_t buf[MAX_PATH], sub[256], key[400];
    HKEY k;
    DWORD i, n;
    int ok = 0;

    if (game_ok(self_dir)) {
        lstrcpyW(out, self_dir);
        return 1;
    }
    if (reg_str(HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\App Paths\\StarshipTroopers.exe", L"Path", buf, MAX_PATH)) {
        trim_dir(buf);
        if (game_ok(buf)) { lstrcpyW(out, buf); return 1; }
    }
    if (reg_str(HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\App Paths\\StarshipTroopers.exe", NULL, buf, MAX_PATH)) {
        wchar_t *p = buf;
        if (*p == L'"') { p++; p[lstrlenW(p) - 1] = 0; }
        strip_last(p);
        if (game_ok(p)) { lstrcpyW(out, p); return 1; }
    }
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, ukey, 0, KEY_READ, &k) == ERROR_SUCCESS) {
        for (i = 0; !ok && (n = 256, RegEnumKeyExW(k, i, sub, &n, NULL, NULL, NULL, NULL)) == ERROR_SUCCESS; i++) {
            wsprintfW(key, L"%s\\%s", ukey, sub);
            if (reg_str(HKEY_LOCAL_MACHINE, key, L"DisplayName", buf, MAX_PATH) && contains(buf, L"Starship Troopers")
                && reg_str(HKEY_LOCAL_MACHINE, key, L"InstallLocation", buf, MAX_PATH)) {
                trim_dir(buf);
                if (game_ok(buf)) { lstrcpyW(out, buf); ok = 1; }
            }
        }
        RegCloseKey(k);
        if (ok) return 1;
    }
    for (i = 0; i < 2; i++) {
        if (SHGetSpecialFolderPathW(NULL, buf, CSIDL_PROGRAM_FILES, FALSE) && lstrlenW(buf) + lstrlenW(guesses[i]) < MAX_PATH) {
            lstrcatW(buf, guesses[i]);
            if (game_ok(buf)) { lstrcpyW(out, buf); return 1; }
        }
    }
    return 0;
}

static int browse_for_game(HWND owner, wchar_t *out)
{
    BROWSEINFOW bi;
    LPITEMIDLIST pidl;
    int ok;
    ZeroMemory(&bi, sizeof bi);
    bi.hwndOwner = owner;
    bi.lpszTitle = L"Select the Starship Troopers game folder";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return 0;
    ok = SHGetPathFromIDListW(pidl, out);
    CoTaskMemFree(pidl);
    return ok;
}

/* ---------- Installieren und Entfernen ---------- */

static int make_shortcut(const wchar_t *dir, wchar_t *lnk)
{
    wchar_t desk[MAX_PATH], target[MAX_PATH];
    IShellLinkW *sl;
    IPersistFile *pf;
    int ok = 0;
    if (!SHGetSpecialFolderPathW(NULL, desk, CSIDL_DESKTOPDIRECTORY, TRUE) || !join(lnk, desk, SHORTCUT_NAME)) return 0;
    join(target, dir, LAUNCHER_EXE);
    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&sl))) return 0;
    sl->lpVtbl->SetPath(sl, target);
    sl->lpVtbl->SetWorkingDirectory(sl, dir);
    sl->lpVtbl->SetIconLocation(sl, target, 0);
    sl->lpVtbl->SetDescription(sl, L"Starship Troopers: Terran Ascendancy with the community patch");
    if (SUCCEEDED(sl->lpVtbl->QueryInterface(sl, &IID_IPersistFile, (void **)&pf))) {
        ok = SUCCEEDED(pf->lpVtbl->Save(pf, lnk, TRUE));
        pf->lpVtbl->Release(pf);
    }
    sl->lpVtbl->Release(sl);
    return ok;
}

static void register_uninstall(const wchar_t *dir, const wchar_t *lnk)
{
    HKEY k;
    wchar_t buf[2 * MAX_PATH + 40];
    if (RegCreateKeyExW(HKEY_CURRENT_USER, UNINSTALL_KEY, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) != ERROR_SUCCESS) {
        say(L"Could not add the entry to the installed programs list.");
        return;
    }
    reg_set_str(k, L"DisplayName", L"Starship Troopers Community Patch");
    reg_set_str(k, L"DisplayVersion", VERSION_W);
    reg_set_str(k, L"Publisher", L"STTA Community Patch");
    reg_set_str(k, L"URLInfoAbout", L"https://github.com/maluramichael/stta-community-patch");
    reg_set_str(k, L"InstallLocation", dir);
    wsprintfW(buf, L"\"%s\\%s\" /uninstall \"%s\"", dir, LAUNCHER_EXE, dir);
    reg_set_str(k, L"UninstallString", buf);
    wsprintfW(buf, L"%s\\%s,0", dir, LAUNCHER_EXE);
    reg_set_str(k, L"DisplayIcon", buf);
    if (lnk) reg_set_str(k, L"Shortcut", lnk);
    reg_set_dword(k, L"NoModify", 1);
    reg_set_dword(k, L"NoRepair", 1);
    RegCloseKey(k);
}

/* Windows 8 und neuer: Dort startet das Spiel nur mit einem DirectDraw-Wrapper (docs/testaufbau.md).
   GetVersion meldet ohne Kompatibilitäts-Manifest höchstens 6.2, das ist genau Windows 8. */
static int needs_wrapper(void)
{
#pragma warning(suppress: 4996)
    DWORD v = GetVersion();
    return LOBYTE(LOWORD(v)) > 6 || (LOBYTE(LOWORD(v)) == 6 && HIBYTE(LOWORD(v)) >= 2);
}

/* dgVoodoo2 (unveränderte DDraw.dll, D3DImm.dll und unsere dgVoodoo.conf) dazulegen, wenn das Setup es
   enthält, Windows es braucht und im Spielordner noch kein Wrapper liegt. Ein vorhandener Wrapper des
   Spielers bleibt unangetastet. Die Dateien stehen im Manifest als neu, die Deinstallation entfernt sie. */
static int add_wrapper(const wchar_t *dir, struct todo *extra)
{
    static const wchar_t *files[] = { L"DDraw.dll", L"D3DImm.dll", L"dgVoodoo.conf" };
    wchar_t path[MAX_PATH];
    int i, n = 0;
    if (!needs_wrapper()) return 0;
    if (join(path, dir, L"DDraw.dll") && file_exists(path)) {
        say(L"DDraw.dll is already in the game folder, keeping it (no dgVoodoo2 from the setup).");
        return 0;
    }
    for (i = 0; i < 3; i++) {
        extra[n].rel = files[i];
        extra[n].data = pkg_load(files[i], &extra[n].len);
        if (!extra[n].data) return 0;   /* Setup ohne dgVoodoo gebaut */
        n++;
    }
    say(L"Adding dgVoodoo2 (DirectDraw wrapper by Dege, dege.fw.hu) for this Windows version.");
    return n;
}

static int do_install(const wchar_t *dir, int shortcut)
{
    struct todo extra[6];   /* Launcher, Lizenz und NOTICE, dgVoodoo2 (3) */
    wchar_t lnk[MAX_PATH];
    int rc, n;
    if (core_is_installed(dir)) {
        say(L"Removing the installed community patch first.");
        if (core_undo(dir, NULL)) return 2;
    }
    extra[0].rel = LAUNCHER_EXE;
    extra[0].data = read_file(self_path, &extra[0].len);
    if (!extra[0].data) {
        say(L"Cannot read %s.", self_path);
        return 2;
    }
    n = 1 + core_license_files(extra + 1);
    n += add_wrapper(dir, extra + n);
    rc = core_install(dir, extra, n, NULL);
    if (rc) return rc;
    if (shortcut && !make_shortcut(dir, lnk)) {
        say(L"Could not create the desktop shortcut.");
        shortcut = 0;
    }
    register_uninstall(dir, shortcut ? lnk : NULL);
    return 0;
}

static int run_uninstall(const wchar_t *dir, DWORD wait_pid, int yes)
{
    wchar_t tmp[MAX_PATH], exe[MAX_PATH], args[MAX_PATH + 64];
    int rc;
    if (!core_is_installed(dir)) {
        if (!quiet) MessageBoxW(NULL, L"The community patch is not installed in this folder.", TITLE, MB_ICONINFORMATION);
        return 2;
    }
    if (!yes && !quiet && MessageBoxW(NULL, L"Remove the community patch and restore the original game files?",
                                       TITLE, MB_YESNO | MB_ICONQUESTION) != IDYES)
        return 1;
    /* Eine laufende Exe lässt sich nicht löschen: aus dem Spielordner heraus über eine Kopie im Temp-Ordner */
    if (!wait_pid && !lstrcmpiW(self_dir, dir)) {
        GetTempPathW(MAX_PATH, tmp);
        if (!join(exe, tmp, L"sttafix-uninstall.exe") || !CopyFileW(self_path, exe, FALSE)) {
            say(L"Cannot copy the uninstaller to %s (error %lu).", tmp, GetLastError());
            if (!quiet) MessageBoxW(NULL, logbuf, TITLE, MB_ICONERROR);
            return 2;
        }
        wsprintfW(args, L"/uninstall \"%s\" /yes /wait %lu%s", dir, GetCurrentProcessId(), quiet ? L" /quiet" : L"");
        return relaunch(exe, args, needs_elevation(dir)) ? 0 : 2;
    }
    if (wait_pid) {
        HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, wait_pid);
        if (p) {
            WaitForSingleObject(p, 15000);
            CloseHandle(p);
        }
    }
    if (!elevated_run && needs_elevation(dir)) {
        wsprintfW(args, L"/uninstall \"%s\" /yes /elevated%s", dir, quiet ? L" /quiet" : L"");
        return relaunch(self_path, args, 1) ? 0 : 2;
    }
    rc = core_undo(dir, LAUNCHER_EXE);
    if (wait_pid) MoveFileExW(self_path, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);   /* Temp-Kopie, klappt nur als Admin */
    if (!quiet) {
        if (rc) MessageBoxW(NULL, logbuf, TITLE L": uninstall failed", MB_ICONERROR);
        else MessageBoxW(NULL, L"The community patch was removed. The original game files are back.", TITLE, MB_ICONINFORMATION);
    }
    return rc;
}

/* ---------- Dialoge starten und schließen ---------- */

/* Im Hintergrundmodus nicht modal: DialogBox würde das Fenster aktivieren. Dort wirkt EndDialog nicht. */
static int run_dialog(int id, DLGPROC proc, LPARAM param)
{
    HWND dlg;
    MSG msg;
    if (!background) return (int)DialogBoxParamW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(id), NULL, proc, param);
    dlg = CreateDialogParamW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(id), NULL, proc, param);
    if (!dlg) return 2;
    SetWindowPos(dlg, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    while (GetMessageW(&msg, NULL, 0, 0) > 0)
        if (!IsDialogMessageW(dlg, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    return dialog_result;
}

static void close_dialog(HWND dlg, int rc)
{
    if (!background) {
        EndDialog(dlg, rc);
        return;
    }
    dialog_result = rc;
    DestroyWindow(dlg);
    PostQuitMessage(0);
}

/* ---------- Kopfzeile beider Fenster ---------- */

static HFONT title_font, sub_font;
static HICON header_icon;

static HFONT make_font(HDC dc, int pt, int weight)
{
    LOGFONTW lf;
    ZeroMemory(&lf, sizeof lf);
    lf.lfHeight = -MulDiv(pt, GetDeviceCaps(dc, LOGPIXELSY), 72);
    lf.lfWeight = weight;
    lf.lfQuality = CLEARTYPE_QUALITY;
    lstrcpyW(lf.lfFaceName, L"Segoe UI");
    return CreateFontIndirectW(&lf);
}

static void header_paint(HWND dlg, const wchar_t *title, const wchar_t *sub)
{
    PAINTSTRUCT ps;
    RECT band = { 0, 0, 300, 44 }, client, line;
    HDC dc = BeginPaint(dlg, &ps);
    HBRUSH b;
    int x;
    MapDialogRect(dlg, &band);
    GetClientRect(dlg, &client);
    band.right = client.right;
    if (!title_font) {
        title_font = make_font(dc, 16, FW_BOLD);
        sub_font = make_font(dc, 9, FW_NORMAL);
    }
    b = CreateSolidBrush(RGB(22, 26, 34));
    FillRect(dc, &band, b);
    DeleteObject(b);
    line = band;
    line.top = band.bottom - (band.bottom / 22 + 1);
    b = CreateSolidBrush(RGB(204, 112, 32));
    FillRect(dc, &line, b);
    DeleteObject(b);
    x = band.bottom / 4;
    if (header_icon) {
        int size = band.bottom * 3 / 5 / 32 * 32;   /* ganzzahlig vergrößern, das Spiel-Icon hat nur 32x32 */
        if (size < 32) size = 32;
        DrawIconEx(dc, x, (band.bottom - size) / 2, header_icon, size, size, 0, NULL, DI_NORMAL);
        x += size + band.bottom / 4;
    }
    SetBkMode(dc, TRANSPARENT);
    SelectObject(dc, title_font);
    SetTextColor(dc, RGB(255, 255, 255));
    TextOutW(dc, x, band.bottom / 6, title, lstrlenW(title));
    SelectObject(dc, sub_font);
    SetTextColor(dc, RGB(165, 175, 190));
    TextOutW(dc, x, band.bottom * 3 / 5, sub, lstrlenW(sub));
    EndPaint(dlg, &ps);
}

/* Fenster und Taskleiste: unser Icon (Ressource 1), damit man den Patch vom Original unterscheidet */
static void use_own_icon(HWND dlg)
{
    HINSTANCE inst = GetModuleHandleW(NULL);
    SendMessageW(dlg, WM_SETICON, ICON_BIG, (LPARAM)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON,
                 GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0));
    SendMessageW(dlg, WM_SETICON, ICON_SMALL, (LPARAM)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON,
                 GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
}

/* Kopfzeile des Launchers: das Icon aus der Exe des Spielers, zur Laufzeit gelesen */
static void use_game_icon(const wchar_t *dir)
{
    wchar_t exe[MAX_PATH];
    join(exe, dir, L"StarshipTroopers.exe");
    ExtractIconExW(exe, 0, &header_icon, NULL, 1);
}

/* ---------- Setup-Fenster ---------- */

static int setup_done;
static wchar_t game_dir[MAX_PATH];   /* Spielordner des Launchers bzw. der Deinstallation aus einem Fenster */
#define RUN_UNINSTALL 100            /* Rückgabe eines Fensters: danach deinstallieren */

struct setup_args {
    const wchar_t *dir;   /* "" = suchen */
    int noshortcut, autostart;
};

static void setup_refresh(HWND dlg)
{
    wchar_t dir[MAX_PATH], status[1400];
    const struct patch_version *v;
    int can = 0, installed = 0;
    GetDlgItemTextW(dlg, IDC_DIR, dir, MAX_PATH);
    trim_dir(dir);
    if (!game_ok(dir)) {
        lstrcpyW(status, L"Choose the folder where Starship Troopers is installed (the one with StarshipTroopers.exe).");
    } else if (core_is_installed(dir)) {
        lstrcpyW(status, L"The community patch is installed in this folder. Reinstall it, or uninstall it to get the original files back.");
        can = installed = 1;
    } else {
        mute = 1;
        if (core_detect(dir, &v)) {
            wsprintfW(status, L"This game version is not supported. %s", lastmsg);
        } else {
            wsprintfW(status, L"Found Starship Troopers %s. Setup updates it to the Nvidia patch, adds the community fixes and keeps a backup of the original files.", v->name);
            can = 1;
        }
        mute = 0;
    }
    if (game_ok(dir) && contains(last_part(dir), L"."))
        lstrcatW(status, L" Warning: the game does not start from a folder with a dot in its name. Rename the folder first.");
    SetDlgItemTextW(dlg, IDC_STATUS, status);
    SetDlgItemTextW(dlg, IDOK, installed ? L"Reinstall" : L"Install");
    EnableWindow(GetDlgItem(dlg, IDOK), can);
    ShowWindow(GetDlgItem(dlg, IDC_UNINSTALL), installed ? SW_SHOW : SW_HIDE);
    SendDlgItemMessageW(dlg, IDOK, BCM_SETSHIELD, 0, can && needs_elevation(dir));
}

static void setup_install(HWND dlg)
{
    wchar_t dir[MAX_PATH], args[MAX_PATH + 40], exe[MAX_PATH];
    int shortcut = IsDlgButtonChecked(dlg, IDC_SHORTCUT) == BST_CHECKED, rc;
    GetDlgItemTextW(dlg, IDC_DIR, dir, MAX_PATH);
    trim_dir(dir);
    if (setup_done) {
        join(exe, dir, LAUNCHER_EXE);
        relaunch(exe, NULL, 0);
        close_dialog(dlg, 0);
        return;
    }
    if (!elevated_run && needs_elevation(dir)) {
        wsprintfW(args, L"/install \"%s\"%s", dir, shortcut ? L"" : L" /noshortcut");
        if (relaunch(self_path, args, 1)) close_dialog(dlg, 0);
        return;
    }
    EnableWindow(GetDlgItem(dlg, IDOK), FALSE);
    SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_WAIT));
    rc = do_install(dir, shortcut);
    if (rc == 0) {
        SetDlgItemTextW(dlg, IDC_STATUS, L"Installed. Start the game with the launcher, from the desktop shortcut or sttalauncher.exe in the game folder.");
        SetDlgItemTextW(dlg, IDOK, L"Start launcher");
        ShowWindow(GetDlgItem(dlg, IDC_UNINSTALL), SW_HIDE);
        EnableWindow(GetDlgItem(dlg, IDC_DIR), FALSE);
        EnableWindow(GetDlgItem(dlg, IDC_BROWSE), FALSE);
        setup_done = 1;
    } else {
        SetDlgItemTextW(dlg, IDC_STATUS, L"Installation failed, see the details below.");
    }
    SendDlgItemMessageW(dlg, IDOK, BCM_SETSHIELD, 0, FALSE);
    EnableWindow(GetDlgItem(dlg, IDOK), TRUE);
}

static INT_PTR CALLBACK setup_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    wchar_t dir[MAX_PATH];
    switch (msg) {
    case WM_INITDIALOG: {
        const struct setup_args *a = (const struct setup_args *)lp;
        use_own_icon(dlg);
        log_hwnd = GetDlgItem(dlg, IDC_LOG);
        ShowWindow(log_hwnd, SW_HIDE);   /* erscheint mit der ersten Meldung */
        CheckDlgButton(dlg, IDC_SHORTCUT, a->noshortcut ? BST_UNCHECKED : BST_CHECKED);
        if (a->dir[0]) lstrcpyW(dir, a->dir);
        else if (!find_game(dir)) dir[0] = 0;
        SetDlgItemTextW(dlg, IDC_DIR, dir);   /* löst EN_CHANGE und damit setup_refresh aus */
        setup_refresh(dlg);
        if (a->autostart) PostMessageW(dlg, WM_COMMAND, IDOK, 0);
        return !background;   /* FALSE: Windows setzt keinen Fokus */
    }
    case WM_PAINT:
        header_paint(dlg, L"Starship Troopers", L"Terran Ascendancy  \x00b7  Community Patch " VERSION_W L"  \x00b7  Setup");
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_DIR:
            if (HIWORD(wp) == EN_CHANGE) setup_refresh(dlg);
            return TRUE;
        case IDC_BROWSE:
            if (browse_for_game(dlg, dir)) SetDlgItemTextW(dlg, IDC_DIR, dir);
            return TRUE;
        case IDOK:
            setup_install(dlg);
            return TRUE;
        case IDC_UNINSTALL:
            GetDlgItemTextW(dlg, IDC_DIR, game_dir, MAX_PATH);
            trim_dir(game_dir);
            close_dialog(dlg, RUN_UNINSTALL);   /* run() deinstalliert, wenn das Fenster zu ist */
            return TRUE;
        case IDCANCEL:
            close_dialog(dlg, setup_done ? 0 : 1);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* ---------- Launcher ---------- */

static DWORD modes[64];   /* Breite << 16 | Höhe, aufsteigend */
static int n_modes;
static const wchar_t *lang_code[] = { L"eng", L"ger", L"fre", L"spa" };
static const wchar_t *lang_name[] = { L"English", L"Deutsch", L"Fran\x00e7" L"ais", L"Espa\x00f1" L"ol" };

/* i = 0: VirtualStore des Spiels (ab Vista), i = 1: HKLM\SOFTWARE\BTS (unter 64 Bit WOW6432Node) */
static int bts_open(int i, const wchar_t *sub, int write, HKEY *k)
{
    wchar_t path[300];
    BOOL wow = FALSE;
    if (i == 0) {
        if (!is_vista()) return 0;
        IsWow64Process(GetCurrentProcess(), &wow);
        wsprintfW(path, L"Software\\Classes\\VirtualStore\\MACHINE\\SOFTWARE\\%sBTS\\%s", wow ? L"WOW6432Node\\" : L"", sub);
    } else {
        wsprintfW(path, L"SOFTWARE\\BTS\\%s", sub);
    }
    if (write)
        return RegCreateKeyExW(i ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER, path, 0, NULL, 0, KEY_WRITE, NULL, k, NULL) == ERROR_SUCCESS;
    return RegOpenKeyExW(i ? HKEY_LOCAL_MACHINE : HKEY_CURRENT_USER, path, 0, KEY_READ, k) == ERROR_SUCCESS;
}

/* Wert so lesen, wie das Spiel ihn sieht: erst VirtualStore, dann HKLM. 1 = gefunden. */
static int bts_read(const wchar_t *sub, const wchar_t *name, void *out, DWORD size)
{
    HKEY k;
    int i, ok = 0;
    for (i = 0; i < 2 && !ok; i++) {
        DWORD s = size;
        if (!bts_open(i, sub, 0, &k)) continue;
        ok = RegQueryValueExW(k, name, NULL, NULL, (BYTE *)out, &s) == ERROR_SUCCESS;
        RegCloseKey(k);
    }
    return ok;
}

static DWORD bts_dword(const wchar_t *sub, const wchar_t *name, DWORD def)
{
    DWORD v;
    return bts_read(sub, name, &v, sizeof v) ? v : def;
}

struct bts_value {
    const wchar_t *sub, *name;
    DWORD type, dword;
    const wchar_t *str;
};

static void bts_add(struct bts_value *v, int *n, const wchar_t *sub, const wchar_t *name, DWORD dword, const wchar_t *str)
{
    v[*n].sub = sub;
    v[*n].name = name;
    v[*n].type = str ? REG_SZ : REG_DWORD;
    v[*n].dword = dword;
    v[*n].str = str;
    (*n)++;
}

/* an beide Stellen schreiben, 1 wenn mindestens eine ganz geklappt hat */
static int bts_write(const struct bts_value *v, int n)
{
    HKEY k;
    int i, j, ok = 0;
    for (i = 0; i < 2; i++) {
        for (j = 0; j < n; j++) {
            if (!bts_open(i, v[j].sub, 1, &k)) break;
            if (v[j].type == REG_DWORD) reg_set_dword(k, v[j].name, v[j].dword);
            else reg_set_str(k, v[j].name, v[j].str);
            RegCloseKey(k);
        }
        if (j == n) ok = 1;
    }
    return ok;
}

/* 1, wenn mindestens eine Zeile "lineN=<text>" nicht leer ist */
static int locale_has_text(const wchar_t *path)
{
    DWORD len, i;
    unsigned char *d = read_file(path, &len);
    int found = 0;
    if (!d) return 0;
    for (i = 0; i + 5 < len && !found; i++) {
        if ((i == 0 || d[i - 1] == '\n') && d[i] == 'l' && d[i + 1] == 'i' && d[i + 2] == 'n' && d[i + 3] == 'e') {
            DWORD j = i + 4;
            while (j < len && d[j] >= '0' && d[j] <= '9') j++;
            found = j + 1 < len && d[j] == '=' && d[j + 1] != '\r' && d[j + 1] != '\n';
        }
    }
    HeapFree(GetProcessHeap(), 0, d);
    return found;
}

static void collect_modes(void)
{
    DEVMODEW dm;
    DWORD i, m;
    int j, k;
    ZeroMemory(&dm, sizeof dm);
    dm.dmSize = sizeof dm;
    for (i = 0; EnumDisplaySettingsW(NULL, i, &dm) && n_modes < 64; i++) {
        if (dm.dmPelsWidth < 640 || dm.dmPelsHeight < 480 || (dm.dmBitsPerPel != 16 && dm.dmBitsPerPel != 32)) continue;
        m = dm.dmPelsWidth << 16 | dm.dmPelsHeight;
        for (j = 0; j < n_modes && modes[j] != m; j++) {}
        if (j < n_modes) continue;
        for (k = n_modes++; k > 0 && modes[k - 1] > m; k--) modes[k] = modes[k - 1];   /* sortiert einfügen */
        modes[k] = m;
    }
}

/* Anzeige über dgVoodoo2 (Windows 10/11): liegen DDraw.dll und dgVoodoo.conf im Spielordner, schreibt der
   Launcher Modus und Skalierung in die Conf. Ohne dgVoodoo (XP nativ) gibt es nur Fenster und Vollbild
   über den Registry-Wert des Spiels. */
static const wchar_t *mode_name[] = { L"Window", L"Borderless", L"Full screen" };
static int has_dgv;

static unsigned char *dgv_load(DWORD *len)
{
    wchar_t path[MAX_PATH];
    return join(path, game_dir, L"dgVoodoo.conf") ? read_file(path, len) : NULL;
}

static void dgv_detect(void)
{
    wchar_t path[MAX_PATH];
    has_dgv = join(path, game_dir, L"DDraw.dll") && file_exists(path) && join(path, game_dir, L"dgVoodoo.conf") && file_exists(path);
}

static int dgv_save(int mode, int sharp)
{
    wchar_t path[MAX_PATH];
    DWORD len = 0;
    unsigned long n;
    unsigned char *old = dgv_load(&len);
    char *buf;
    int ok;
    if (!old) return 0;
    buf = HeapAlloc(GetProcessHeap(), 0, len + 1024);
    if (!buf) {
        HeapFree(GetProcessHeap(), 0, old);
        return 0;
    }
    CopyMemory(buf, old, len);
    HeapFree(GetProcessHeap(), 0, old);
    n = len;
    dgv_apply_display(buf, &n, len + 1024, mode, sharp);
    ok = join(path, game_dir, L"dgVoodoo.conf") && write_file(path, (unsigned char *)buf, n);
    HeapFree(GetProcessHeap(), 0, buf);
    return ok;
}

static void launcher_init(HWND dlg)
{
    wchar_t buf[64], path[MAX_PATH], cur[8];
    DWORD w = bts_dword(BTS_PREFS, L"Width", 1024), h = bts_dword(BTS_PREFS, L"Height", 768);
    DWORD bpp = bts_dword(BTS_PREFS, L"BPP", 32), want = w << 16 | h, skip = 0, size = sizeof skip;
    int stored = 0;
    HKEY k;
    int i, sel = -1, fallback = 0;

    collect_modes();
    for (i = 0; i < n_modes; i++) {
        wsprintfW(buf, L"%lu x %lu", modes[i] >> 16, modes[i] & 0xffff);
        SendDlgItemMessageW(dlg, IDC_RES, CB_ADDSTRING, 0, (LPARAM)buf);
        if (modes[i] == want) sel = i;
        if (modes[i] == (1024 << 16 | 768)) fallback = i;
    }
    SendDlgItemMessageW(dlg, IDC_RES, CB_SETCURSEL, sel >= 0 ? sel : fallback, 0);
    SendDlgItemMessageW(dlg, IDC_BPP, CB_ADDSTRING, 0, (LPARAM)L"16-bit");
    SendDlgItemMessageW(dlg, IDC_BPP, CB_ADDSTRING, 0, (LPARAM)L"32-bit");
    SendDlgItemMessageW(dlg, IDC_BPP, CB_SETCURSEL, bpp == 16 ? 0 : 1, 0);
    {
        /* Modus: Registry-Wert des Spiels, randlos erkennt man an der dgVoodoo.conf */
        DWORD len = 0;
        unsigned char *conf;
        char v[64];
        DWORD fs = bts_dword(BTS_PREFS, L"Full Screen", 2);
        int mode = fs ? MODE_FULLSCREEN : MODE_WINDOW, sharp = 1;
        dgv_detect();
        if (fs == 2 && has_dgv) mode = MODE_BORDERLESS;   /* erster Start: randlos ist die Vorgabe */
        if (has_dgv && (conf = dgv_load(&len)) != NULL) {
            if (mode == MODE_WINDOW && dgv_get((char *)conf, len, "WindowedAttributes", v, sizeof v) && lstrlenA(v) > 0)
                mode = MODE_BORDERLESS;
            sharp = dgv_get((char *)conf, len, "ScalingMode", v, sizeof v) && !lstrcmpA(v, "centered") &&
                    dgv_get((char *)conf, len, "ImageScaleFactor", v, sizeof v) && !lstrcmpA(v, "0");
            HeapFree(GetProcessHeap(), 0, conf);
        }
        for (i = 0; i < 3; i++) {
            LRESULT item;
            if (i == MODE_BORDERLESS && !has_dgv) continue;
            item = SendDlgItemMessageW(dlg, IDC_MODE, CB_ADDSTRING, 0, (LPARAM)mode_name[i]);
            SendDlgItemMessageW(dlg, IDC_MODE, CB_SETITEMDATA, item, i);
            if (i == mode) SendDlgItemMessageW(dlg, IDC_MODE, CB_SETCURSEL, item, 0);
        }
        SendDlgItemMessageW(dlg, IDC_SCALE, CB_ADDSTRING, 0, (LPARAM)L"Sharp");
        SendDlgItemMessageW(dlg, IDC_SCALE, CB_ADDSTRING, 0, (LPARAM)L"Smooth");
        SendDlgItemMessageW(dlg, IDC_SCALE, CB_SETCURSEL, sharp ? 0 : 1, 0);
        EnableWindow(GetDlgItem(dlg, IDC_SCALE), has_dgv);
    }

    /* nur Sprachen anbieten, deren localedata-Datei Text enthält: Die englische CD bringt ger, fre und spa
       als leere Vorlagen mit (1002 Zeilen "lineN=" ohne Text), damit hätte das Spiel keine Menütexte */
    ZeroMemory(cur, sizeof cur);
    if (!bts_read(L"Locale", L"CurrentLocale", cur, sizeof cur - sizeof(wchar_t))) lstrcpyW(cur, L"eng");
    cur[3] = 0;
    sel = 0;
    for (i = 0; i < 4; i++) {
        LRESULT item;
        wsprintfW(buf, L"locale\\localedata.%s", lang_code[i]);
        if (!join(path, game_dir, buf) || !locale_has_text(path)) continue;
        item = SendDlgItemMessageW(dlg, IDC_LANG, CB_ADDSTRING, 0, (LPARAM)lang_name[i]);
        SendDlgItemMessageW(dlg, IDC_LANG, CB_SETITEMDATA, item, i);
        if (!lstrcmpiW(cur, lang_code[i])) sel = (int)item;
    }
    EnableWindow(GetDlgItem(dlg, IDC_LANG), SendDlgItemMessageW(dlg, IDC_LANG, CB_GETCOUNT, 0, 0) > 1);
    SendDlgItemMessageW(dlg, IDC_LANG, CB_SETCURSEL, sel, 0);

    /* "SkipIntro" statt "NoMovies" (bis 0.2.0): Der alte Launcher hat NoMovies = 0 bei jedem Speichern
       geschrieben, ob gewählt oder nicht. Mit dem neuen Namen gilt die Vorgabe "an" auch nach einem Update. */
    if (RegOpenKeyExW(HKEY_CURRENT_USER, OWN_KEY, 0, KEY_READ, &k) == ERROR_SUCCESS) {
        stored = RegQueryValueExW(k, L"SkipIntro", NULL, NULL, (BYTE *)&skip, &size) == ERROR_SUCCESS;
        RegCloseKey(k);
    }
    CheckDlgButton(dlg, IDC_NOMOVIES, skip_intro_wanted(stored, skip, 0) ? BST_CHECKED : BST_UNCHECKED);
}

static int launcher_save(HWND dlg)
{
    int r = (int)SendDlgItemMessageW(dlg, IDC_RES, CB_GETCURSEL, 0, 0);
    int l = (int)SendDlgItemMessageW(dlg, IDC_LANG, CB_GETCURSEL, 0, 0);
    DWORD m = r >= 0 && r < n_modes ? modes[r] : (1024 << 16 | 768);
    DWORD bpp = SendDlgItemMessageW(dlg, IDC_BPP, CB_GETCURSEL, 0, 0) == 0 ? 16 : 32;
    DWORD skip = IsDlgButtonChecked(dlg, IDC_NOMOVIES) == BST_CHECKED;
    int mi = (int)SendDlgItemMessageW(dlg, IDC_MODE, CB_GETCURSEL, 0, 0);
    int mode = mi >= 0 ? (int)SendDlgItemMessageW(dlg, IDC_MODE, CB_GETITEMDATA, mi, 0) : MODE_FULLSCREEN;
    struct bts_value v[16];
    wchar_t s[80];
    HKEY k;
    int n = 0;
    bts_add(v, &n, BTS_PREFS, L"Width", m >> 16, NULL);
    bts_add(v, &n, BTS_PREFS, L"Height", m & 0xffff, NULL);
    bts_add(v, &n, BTS_PREFS, L"BPP", bpp, NULL);
    bts_add(v, &n, BTS_PREFS, L"TBPP", bpp, NULL);
    bts_add(v, &n, BTS_PREFS, L"Full Screen", mode == MODE_FULLSCREEN, NULL);
    if (l >= 0)
        bts_add(v, &n, L"Locale", L"CurrentLocale", 0, lang_code[SendDlgItemMessageW(dlg, IDC_LANG, CB_GETITEMDATA, l, 0)]);
    /* Werte, die sonst nur das Konfigurationsprogramm des Spiels anlegt. Fehlen sie, meldet das Spiel
       "Reinstall Required" (docs/testaufbau.md). Vorhandene Werte bleiben, wie sie sind. */
    if (!bts_read(BTS_GENERAL, L"Driver", s, sizeof s))
        bts_add(v, &n, BTS_GENERAL, L"Driver", 0, L"{5D81DC88-A7D2-4BFE-AF63-9CA4C08B4BEE}");
    if (!bts_read(BTS_PREFS, L"DirectDraw", s, sizeof s))
        bts_add(v, &n, BTS_PREFS, L"DirectDraw", 0, L"{246C510F-1813-11D3-A1CE-000001219738}");
    if (!bts_read(BTS_PREFS, L"D3D Driver", s, sizeof s))
        bts_add(v, &n, BTS_PREFS, L"D3D Driver", 0, L"{84E63DE0-46AA-11CF-816F-0000C020156E}");
    if (!bts_read(BTS_PREFS, L"Z Depth", s, sizeof s)) {
        bts_add(v, &n, BTS_PREFS, L"Z Depth", 16, NULL);
        bts_add(v, &n, BTS_PREFS, L"Palette", 0, NULL);
        bts_add(v, &n, BTS_PREFS, L"AutoMipMap", 1, NULL);
    }
    if (RegCreateKeyExW(HKEY_CURRENT_USER, OWN_KEY, 0, NULL, 0, KEY_WRITE, NULL, &k, NULL) == ERROR_SUCCESS) {
        reg_set_dword(k, L"SkipIntro", skip);
        RegCloseKey(k);
    }
    if (has_dgv && !dgv_save(mode, SendDlgItemMessageW(dlg, IDC_SCALE, CB_GETCURSEL, 0, 0) == 0))
        MessageBoxW(dlg, L"Could not update dgVoodoo.conf in the game folder.", TITLE, MB_ICONWARNING);
    if (bts_write(v, n)) return 1;
    MessageBoxW(dlg, L"Could not save the settings. On Windows XP this needs an administrator account.", TITLE, MB_ICONERROR);
    return 0;
}

static int launcher_play(HWND dlg)
{
    wchar_t exe[MAX_PATH], cmd[MAX_PATH + 32];
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    join(exe, game_dir, L"StarshipTroopers.exe");
    wsprintfW(cmd, L"\"%s\"%s", exe,
              skip_intro_wanted(1, IsDlgButtonChecked(dlg, IDC_NOMOVIES) == BST_CHECKED, skip_intro_switch) ? L" nomovies" : L"");
    ZeroMemory(&si, sizeof si);
    si.cb = sizeof si;
    if (!CreateProcessW(exe, cmd, NULL, NULL, FALSE, 0, NULL, game_dir, &si, &pi)) {
        wsprintfW(cmd, L"Could not start the game (error %lu).", GetLastError());
        MessageBoxW(dlg, cmd, TITLE, MB_ICONERROR);
        return 0;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 1;
}

static INT_PTR CALLBACK launcher_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)lp;
    switch (msg) {
    case WM_INITDIALOG:
        use_own_icon(dlg);
        use_game_icon(game_dir);
        launcher_init(dlg);
        return !background;
    case WM_PAINT:
        header_paint(dlg, L"Starship Troopers", L"Terran Ascendancy  \x00b7  Community Patch " VERSION_W);
        return TRUE;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDOK:
            if (launcher_save(dlg) && launcher_play(dlg)) close_dialog(dlg, 0);
            return TRUE;
        case IDC_UNINSTALL:
            close_dialog(dlg, RUN_UNINSTALL);
            return TRUE;
        case IDCANCEL:
            launcher_save(dlg);
            close_dialog(dlg, 0);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

/* ---------- Start ---------- */

static void write_quiet_log(void)
{
    static char utf8[3 * sizeof logbuf / sizeof logbuf[0]];
    wchar_t tmp[MAX_PATH], path[MAX_PATH];
    HANDLE f;
    DWORD n;
    GetTempPathW(MAX_PATH, tmp);
    if (!join(path, tmp, L"sttasetup.log")) return;
    f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    n = (DWORD)WideCharToMultiByte(CP_UTF8, 0, logbuf, loglen, utf8, sizeof utf8, NULL, NULL);
    WriteFile(f, utf8, n, &n, NULL);
    CloseHandle(f);
}

static int run(void)
{
    wchar_t **argv, dir[MAX_PATH];
    int argc, i, mode = 0, yes = 0, rc;
    DWORD wait_pid = 0;
    struct setup_args a;

    GetModuleFileNameW(NULL, self_path, MAX_PATH);
    lstrcpyW(self_dir, self_path);
    strip_last(self_dir);
    dir[0] = 0;
    ZeroMemory(&a, sizeof a);
    argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (i = 1; argv && i < argc; i++) {
        const wchar_t *s = argv[i];
        if (!lstrcmpiW(s, L"/install")) mode = 1;
        else if (!lstrcmpiW(s, L"/uninstall")) mode = 2;
        else if (!lstrcmpiW(s, L"/quiet")) quiet = 1;
        else if (!lstrcmpiW(s, L"-skipintro") || !lstrcmpiW(s, L"/skipintro")) skip_intro_switch = 1;
        else if (!lstrcmpiW(s, L"/yes")) yes = 1;
        else if (!lstrcmpiW(s, L"/noshortcut")) a.noshortcut = 1;
        else if (!lstrcmpiW(s, L"/elevated")) elevated_run = 1;
        else if (!lstrcmpiW(s, L"/wait") && i + 1 < argc) {
            const wchar_t *p;
            for (p = argv[++i]; *p >= L'0' && *p <= L'9'; p++) wait_pid = wait_pid * 10 + (DWORD)(*p - L'0');
        } else if (s[0] != L'/' && lstrlenW(s) < MAX_PATH) {
            lstrcpyW(dir, s);
            trim_dir(dir);
        }
    }
    if (mode == 1 && !game_ok(dir)) mode = 0;   /* ungültiger Ordner: normales Setup-Fenster */
    if (mode == 1) elevated_run = 1;             /* /install kommt vom Setup selbst, nicht noch einmal runas */
    {
        wchar_t v[8];
        v[0] = 0;
        background = GetEnvironmentVariableW(L"STTAFIX_BACKGROUND", v, 8) > 0 && lstrcmpW(v, L"0") != 0;
    }
    InitCommonControls();
    CoInitialize(NULL);

    if (mode == 2) {
        if (!dir[0]) lstrcpyW(dir, self_dir);
        rc = run_uninstall(dir, wait_pid, yes);
    } else if (mode == 1 && quiet) {
        rc = do_install(dir, !a.noshortcut);
    } else if (mode == 0 && game_ok(self_dir) && core_is_installed(self_dir)) {
        lstrcpyW(game_dir, self_dir);
        rc = run_dialog(IDD_LAUNCHER, launcher_proc, 0);
    } else {
        a.dir = dir;
        a.autostart = mode == 1;
        rc = run_dialog(IDD_SETUP, setup_proc, (LPARAM)&a);
    }
    if (rc == RUN_UNINSTALL) rc = run_uninstall(game_dir, 0, 0);
    if (quiet) write_quiet_log();
    return rc;
}

void __cdecl entry(void)
{
    ExitProcess((UINT)run());
}
