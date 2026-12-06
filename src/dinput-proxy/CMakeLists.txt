# Proxy-DINPUT.dll (Maus, Menütexte, Zeitmessung). Wird über src/CMakeLists.txt gebaut.
add_library(dinput SHARED dinput.c dinput.def)
target_include_directories(dinput PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../patcher")
set_target_properties(dinput PROPERTIES OUTPUT_NAME "dinput" PREFIX "")
target_link_libraries(dinput PRIVATE user32 kernel32 advapi32)
sttafix_xp(dinput DllMain WINDOWS)
# eigene Ladeadresse, sonst belegt die Proxy-DLL 0x10000000 und die D3D.dll des Spiels wird verschoben
target_link_options(dinput PRIVATE /BASE:0x63000000)

add_executable(test_sttafix test_sttafix.c)
target_compile_options(test_sttafix PRIVATE /utf-8)
target_include_directories(test_sttafix PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../patcher")
target_compile_definitions(test_sttafix PRIVATE STTAFIX_DIST_CONF="${CMAKE_CURRENT_SOURCE_DIR}/../../dist/dgVoodoo.conf")
add_test(NAME sttafix COMMAND test_sttafix)
