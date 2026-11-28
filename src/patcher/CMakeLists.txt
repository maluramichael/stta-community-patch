# Patcher (Konsole). Wird über src/CMakeLists.txt gebaut, das Paket schnürt tools/build.ps1.
add_executable(sttapatch sttapatch.c)
target_link_libraries(sttapatch PRIVATE kernel32 user32 shell32 ole32)
sttafix_xp(sttapatch entry CONSOLE)

add_executable(test_patcher test_patcher.c)
target_compile_options(test_patcher PRIVATE /utf-8)
add_test(NAME patcher COMMAND test_patcher)
