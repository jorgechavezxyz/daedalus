cmake_minimum_required(VERSION 3.20)
project (PSP64 VERSION 1.0.0 LANGUAGES C CXX ASM)
# PSP64 build identity changes Copyright (C) 2026 jorgechavezxyz

execute_process(
    COMMAND git rev-parse --short=7 HEAD
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
    OUTPUT_VARIABLE PSP64_GIT_HASH
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)
if(NOT PSP64_GIT_HASH)
    set(PSP64_GIT_HASH "unknown")
endif()
execute_process(
    COMMAND git status --porcelain
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
    OUTPUT_VARIABLE PSP64_GIT_STATUS
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)
if(PSP64_GIT_STATUS)
    set(PSP64_GIT_HASH "${PSP64_GIT_HASH}-dirty")
endif()
add_compile_definitions(PSP64_GIT_HASH="${PSP64_GIT_HASH}")

message(${CMAKE_SYSTEM_PROCESSOR} " Detected") 

INCLUDE(FindPkgConfig)

add_subdirectory(Source)
