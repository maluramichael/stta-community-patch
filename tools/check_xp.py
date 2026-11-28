# /// script
# requires-python = ">=3.10"
# dependencies = ["pefile==2024.8.26"]
# ///
"""Prüft, ob gebaute Binaries unter Windows XP SP3 laden: Subsystem-/OS-Version höchstens 5.1 und nur
Importe aus der Liste unten. Jede Funktion der Liste gibt es laut Microsoft-Doku seit Windows 2000 oder XP.
Kommt ein neuer Import dazu, die Mindestversion in der Doku nachsehen und erst dann eintragen.

    uv run tools/check_xp.py build/src/dinput-proxy/Release/dinput.dll build/src/patcher/Release/sttapatch.exe
"""
import sys

import pefile

XP_IMPORTS = {
    "kernel32.dll": {
        "CloseHandle", "CopyFileW", "CreateDirectoryW", "CreateFileA", "CreateFileW", "DeleteFileA", "DeleteFileW",
        "DisableThreadLibraryCalls", "ExitProcess", "FlushInstructionCache", "GetCommandLineW", "GetConsoleMode",
        "GetCurrentProcess", "GetEnvironmentVariableA", "GetFileAttributesW", "GetFileSize", "GetLastError",
        "GetModuleFileNameA", "GetModuleFileNameW", "GetModuleHandleA", "GetProcAddress", "GetProcessHeap",
        "GetStdHandle", "GetSystemDirectoryA", "GetTickCount", "HeapAlloc", "HeapFree", "IsBadReadPtr",
        "LoadLibraryA", "MoveFileExW", "QueryPerformanceCounter", "QueryPerformanceFrequency", "ReadConsoleW",
        "ReadFile", "RemoveDirectoryW", "SetFileAttributesW", "Sleep", "VirtualProtect", "WideCharToMultiByte",
        "WriteConsoleW", "WriteFile", "lstrcatA", "lstrcatW", "lstrcmpA", "lstrcmpiW", "lstrcpyA", "lstrcpyW",
        "lstrlenA", "lstrlenW",
    },
    "user32.dll": {"GetClientRect", "GetCursorPos", "ScreenToClient", "wvsprintfA", "wvsprintfW"},
    "shell32.dll": {"CommandLineToArgvW", "SHBrowseForFolderW", "SHGetPathFromIDListW"},
    "ole32.dll": {"CoInitialize", "CoTaskMemFree"},
}


def check(path: str) -> list[str]:
    pe = pefile.PE(path)
    o = pe.OPTIONAL_HEADER
    errors = []
    if (o.MajorSubsystemVersion, o.MinorSubsystemVersion) > (5, 1):
        errors.append(f"Subsystem-Version {o.MajorSubsystemVersion}.{o.MinorSubsystemVersion} (XP braucht 5.1)")
    if (o.MajorOperatingSystemVersion, o.MinorOperatingSystemVersion) > (5, 1):
        errors.append(f"OS-Version {o.MajorOperatingSystemVersion}.{o.MinorOperatingSystemVersion} (XP braucht 5.1)")
    for entry in getattr(pe, "DIRECTORY_ENTRY_IMPORT", []):
        dll = entry.dll.decode().lower()
        allowed = XP_IMPORTS.get(dll)
        if allowed is None:
            errors.append(f"DLL {dll} nicht geprüft")
            continue
        for imp in entry.imports:
            name = imp.name.decode() if imp.name else f"#{imp.ordinal}"
            if name not in allowed:
                errors.append(f"{dll}!{name} nicht geprüft")
    return errors


def main() -> int:
    failed = False
    for path in sys.argv[1:]:
        errors = check(path)
        print(f"{path}: {'XP ok' if not errors else 'FEHLER'}")
        for e in errors:
            print(f"  {e}")
        failed |= bool(errors)
    return 1 if failed or len(sys.argv) < 2 else 0


if __name__ == "__main__":
    sys.exit(main())
