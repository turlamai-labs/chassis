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

# Directory holding the <Module>_Cfg.h and <Module>_Cfg.c files the host tests
# are built against. The default is the sample output of casting kept in the
# repository; point it at the output of `casting generate` to prove that the
# generated configuration drives the same tests.
set(CHASSIS_CONFIG_DIR "${CMAKE_SOURCE_DIR}/test/config" CACHE PATH "Directory with the generated <Module>_Cfg files")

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

# Core of the stack: no project configuration is needed to build it, the
# configuration is supplied by the project through <Module>_Cfg.h.
add_library(chassis_core STATIC
    src/core/Crc.c
    src/core/Det.c
    src/core/StbM/StbM.c
    src/core/WdgM/WdgM.c
    src/core/FiM/FiM.c
    src/tp/CanTp/CanTp.c
    src/bus/CanIf/CanIf.c
    src/bus/PduR/PduR.c
    src/bus/Com/Com.c
    src/bus/CanNm/CanNm.c
    src/bus/EthIf/EthIf.c
    src/bus/TcpIp/TcpIp.c
    src/bus/SoAd/SoAd.c
    src/net/DoIP/DoIP.c
    src/net/EthTSyn/EthTSyn.c
    src/tp/CanTp/CanTp_Rx.c
    src/tp/Bridge/Bridge.c
    src/os/Os.c
    src/core/Dem/Dem.c
    src/core/Fee/Fee.c
    src/core/NvM/NvM.c
    src/security/Crypto/Crypto.c
    src/security/SecOC/SecOC.c
    src/security/IdsM/IdsM.c
    src/security/SecCert/SecCert.c
    src/boot/Fbl/Fbl.c
    src/boot/Fbl/Fbl_Prog.c
    src/core/Dcm/Dcm_Dsl.c
    src/core/Dcm/Dcm_Dsp.c)

target_include_directories(chassis_core PUBLIC include)
target_include_directories(chassis_core PRIVATE src src/tp/CanTp src/bus/CanIf src/bus/PduR src/bus/Com src/bus/EthIf src/bus/TcpIp src/bus/SoAd src/net/DoIP src/net/EthTSyn src/core/StbM src/core/WdgM src/core/FiM src/bus/CanNm src/core/Dem src/core/Dcm src/core/Fee src/core/NvM src/security/Crypto src/security/SecOC src/security/IdsM src/security/SecCert src/boot/Fbl)
target_include_directories(chassis_core PRIVATE ${CHASSIS_CONFIG_DIR} ${CMAKE_SOURCE_DIR}/test/config/ethif ${CMAKE_SOURCE_DIR}/test/config/tcpip ${CMAKE_SOURCE_DIR}/test/config/doip)

if(CHASSIS_BUILD_TESTS)
    enable_testing()
    add_subdirectory(test)
endif()