cmake_minimum_required(VERSION 3.20)

project(chassis
    VERSION 0.1.0
    LANGUAGES C)

# ---------------------------------------------------------------------------
# Language baseline
# C99 is the only accepted dialect. Every compiler warning that can be made an
# error is an error. See docs/coding-standard.md.
# ---------------------------------------------------------------------------
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(CHASSIS_BUILD_TESTS "Build the host unit tests" ON)

if(CMAKE_C_COMPILER_ID MATCHES "Clang|AppleClang|GNU")
    add_compile_options(
        -Wall
        -Wextra
        -Wpedantic
        -Wconversion
        -Wshadow
        -Wstrict-prototypes
        -Wmissing-prototypes
        -Wundef
        -Werror)
elseif(CMAKE_C_COMPILER_ID MATCHES "MSVC")
    add_compile_options(/W4 /WX)
endif()

add_library(chassis_core STATIC
    src/core/Crc.c
    src/core/Det.c
    src/tp/Tpm/Core/s_tpm.c
    src/tp/Tpm/Core/s_tpm_sm.c
    src/tp/Tpm/Core/s_tpm_pdu.c
    src/tp/Tpm/Core/s_tpm_rx.c
    src/tp/Tpm/Core/s_tpm_para.c
    src/tp/Tpm/Core/s_tpm_tx.c
    src/tp/Tpm/Core/s_tpm_txsm.c
    src/tp/Tpm/Core/s_tpm_verify.c
    src/tp/Tpm/Port/Tpm_Cfg.c)

target_include_directories(chassis_core PUBLIC include)
target_include_directories(chassis_core PRIVATE src src/tp/Tpm src/tp/Tpm/Core src/tp/Tpm/Port)

if(CHASSIS_BUILD_TESTS)
    enable_testing()
    add_subdirectory(test)
endif()
