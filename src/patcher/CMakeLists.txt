# Patcher (Konsole) und Setup/Launcher (Fenster). Wird über src/CMakeLists.txt gebaut, das Paket schnürt
# tools/build.ps1.
set(STTAFIX_VERSION "dev" CACHE STRING "Versionsnummer in Setup, Launcher und Apps-Eintrag")
set(STTAFIX_DATA_DIR "" CACHE PATH "Ordner mit den Deltas (*.dlt) von tools/make_patch.py, leer = Setup nur mit dinput.dll")

add_executable(sttapatch sttapatch.c)
target_link_libraries(sttapatch PRIVATE kernel32 user32 shell32 ole32 advapi32)
sttafix_xp(sttapatch entry CONSOLE)

# Payload des Setups: dinput.dll und alle Deltas als RCDATA ab ID 2000. payload.h ordnet Namen zu.
set(payload_h "/* Erzeugt von src/patcher/CMakeLists.txt */\nstatic const struct { const wchar_t *name; int id; } payload[] = {\n    { L\"dinput.dll\", 2000 },\n")
set(payload_rc "2000 RCDATA \"$<TARGET_FILE:dinput>\"\n")
set(id 2001)
if(STTAFIX_DATA_DIR)
    file(GLOB deltas "${STTAFIX_DATA_DIR}/*.dlt")
    list(SORT deltas)
    foreach(d ${deltas})
        get_filename_component(name "${d}" NAME)
        string(APPEND payload_h "    { L\"${name}\", ${id} },\n")
        string(APPEND payload_rc "${id} RCDATA \"${d}\"\n")
        math(EXPR id "${id} + 1")
    endforeach()
endif()
string(APPEND payload_h "};\n")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/payload.h" "${payload_h}")
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/payload-$<CONFIG>.rc" CONTENT "${payload_rc}")

add_executable(sttasetup WIN32 sttasetup.c sttasetup.rc "${CMAKE_CURRENT_BINARY_DIR}/payload-$<CONFIG>.rc")
add_dependencies(sttasetup dinput)
target_include_directories(sttasetup PRIVATE "${CMAKE_CURRENT_BINARY_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_definitions(sttasetup PRIVATE STTAFIX_VERSION="${STTAFIX_VERSION}")
target_link_libraries(sttasetup PRIVATE kernel32 user32 gdi32 shell32 ole32 advapi32 comctl32 uuid)
sttafix_xp(sttasetup entry WINDOWS)
# eigenes Manifest steckt in sttasetup.rc (asInvoker, Common Controls 6, dpiAware)
target_link_options(sttasetup PRIVATE /MANIFEST:NO)

add_executable(test_patcher test_patcher.c)
target_compile_options(test_patcher PRIVATE /utf-8)
add_test(NAME patcher COMMAND test_patcher)

add_executable(test_patchcore test_patchcore.c)
target_compile_options(test_patchcore PRIVATE /utf-8)
target_link_libraries(test_patchcore PRIVATE advapi32 user32)
add_test(NAME patchcore COMMAND test_patchcore)
