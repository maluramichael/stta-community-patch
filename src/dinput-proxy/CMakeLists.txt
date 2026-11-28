# Proxy-DINPUT.dll mit Maus-Fix. 32 Bit, weil das Spiel 32 Bit ist:
#   cmake -S src/dinput-proxy -B build/dinput -G "Visual Studio 17 2022" -A Win32
#   cmake --build build/dinput --config Release
#   ctest --test-dir build/dinput -C Release
cmake_minimum_required(VERSION 3.21)
project(sttafix_dinput C)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "32-Bit-Build nötig (-A Win32)")
endif()

add_library(dinput SHARED dinput.c dinput.def)
set_target_properties(dinput PROPERTIES OUTPUT_NAME "dinput" PREFIX "")
target_compile_definitions(dinput PRIVATE _CRT_SECURE_NO_WARNINGS)
target_link_libraries(dinput PRIVATE user32 kernel32)
# statische CRT, damit auf dem Zielrechner kein VC-Redist nötig ist. Für XP (XP-Testrechner) bräuchte es das
# Toolset v141_xp, das mit VS 2022 v143 gebaute Binary läuft erst ab Windows 7 (nicht getestet auf XP).
set_property(TARGET dinput PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
# eigene Ladeadresse, sonst belegt die Proxy-DLL 0x10000000 und die D3D.dll des Spiels wird verschoben
target_link_options(dinput PRIVATE /BASE:0x63000000)

enable_testing()
add_executable(test_cursor_map test_cursor_map.c)
add_test(NAME cursor_map COMMAND test_cursor_map)
