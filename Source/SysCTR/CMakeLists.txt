# PSP64 packaging changes Copyright (C) 2026 jorgechavezxyz
add_subdirectory(Debug)
add_subdirectory(Graphics)
add_subdirectory(HLEGraphics)
add_subdirectory(UI)
add_subdirectory(Utility)

install(FILES ${CMAKE_CURRENT_BINARY_DIR}/../psp64.3dsx DESTINATION PSP64)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/../psp64.cia DESTINATION PSP64)
install(DIRECTORY ${PROJECT_BINARY_DIR}/../Data/ DESTINATION PSP64)

list(APPEND sys_libraries "imgui" "picaGL")
set(sys_libraries ${sys_libraries} PARENT_SCOPE)


set(daed_libs ${daed_libs} PARENT_SCOPE)
set(sys_libraries ${sys_libraries} PARENT_SCOPE)

set(plat_main SysCTR/main.cpp PARENT_SCOPE)
