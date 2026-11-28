# STTA Community Patch: Proxy-dinput.dll und Patcher. 32 Bit, läuft ab Windows XP SP3.
# Bauen und Paket schnüren: tools/build.ps1 (ruft cmake, ctest, tools/check_xp.py, tools/make_patch.py).
#   cmake -S src -B build/src -G "Visual Studio 17 2022" -A Win32
#   cmake --build build/src --config Release
#   ctest --test-dir build/src -C Release
cmake_minimum_required(VERSION 3.21)
project(sttafix C)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "32-Bit-Build nötig (-A Win32)")
endif()

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")

# XP mit VS 2022 (Toolset v143, ohne v141_xp): Der Code nutzt keine C-Laufzeit, der eigene Einsprungpunkt
# umgeht deren Start (die statische CRT von v143 importiert Vista-Funktionen wie FlsAlloc und
# InitializeCriticalSectionEx). libcmt liefert nur noch Hilfsroutinen ohne Importe (64-Bit-Division).
# Subsystem 5.01 lässt den XP-Lader die Datei annehmen, /arch:IA32 verzichtet auf SSE2 (Pentium III,
# Athlon XP). tools/check_xp.py prüft Subsystem und Importe.
function(sttafix_xp target entry subsystem)
    target_compile_options(${target} PRIVATE /GS- /arch:IA32 /utf-8 /W3)
    target_compile_definitions(${target} PRIVATE WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0501)
    target_link_options(${target} PRIVATE /ENTRY:${entry} /SUBSYSTEM:${subsystem},5.01 /NODEFAULTLIB
        libcmt.lib libvcruntime.lib)
endfunction()

enable_testing()
add_subdirectory(dinput-proxy)
add_subdirectory(patcher)
