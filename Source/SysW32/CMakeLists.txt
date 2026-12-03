# PSP64 packaging changes Copyright (C) 2026 jorgechavezxyz
add_subdirectory(Debug)
add_subdirectory(Utility)

install(FILES ${PROJECT_BINARY_DIR}/../Data/roms.ini DESTINATION PSP64)
install(FILES ${PROJECT_BINARY_DIR}/../Data/readme.txt DESTINATION PSP64)
install(FILES ${PROJECT_BINARY_DIR}/../Data/copying.txt DESTINATION PSP64)

#MSVC adds some extra paths for the executable, need to cater for them (for now, we'll be able to use Clang later)
if(MSVC)
if(DEBUG)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/../Debug/psp64.exe DESTINATION PSP64)
else()
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/../Release/psp64.exe DESTINATION PSP64)
endif()
else()
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/../psp64.exe DESTINATION PSP64)
endif()
list(APPEND daed_libs)
set(daed_libs ${daed_libs} shlwapi dsound xinput uuid PARENT_SCOPE)
set(plat_main SysPosix/main.cpp PARENT_SCOPE)

file(GLOB DYNAMIC_LIBRARIES "${CMAKE_CURRENT_BINARY_DIR}/../*.dll")

install(FILES ${DYNAMIC_LIBRARIES} DESTINATION PSP64)
