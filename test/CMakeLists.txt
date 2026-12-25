# Every <Module>_Cfg file of CHASSIS_CONFIG_DIR (test/config by default) is
# the output of casting for test/config/chassis-test.rkt; the header comment
# of that file says how to regenerate them.
# The host tests use the C library; MSVC warns about the names it deems unsafe.
if(MSVC)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()
add_executable(chassis_test
    harness.c
    main.c
    stubs/Dcm_Stub.c
    stubs/CanSm_Stub.c
    stubs/NvM_Test_Cbk.c
    ../ports/host/Can_Host.c
    ../ports/host/Eth_Host.c
    config/ethif/Eth_Cfg.c
    config/ethif/EthIf_Cfg.c
    config/tcpip/TcpIp_Cfg.c
    config/tcpip/SoAd_Cfg.c
    ../ports/host/TcpIp_Loopback.c
    ../ports/host/Fls_Host.c
    ../ports/host/Crypto_Sw.c
    ../ports/host/Crypto_Sw_P256.c
    ${CHASSIS_CONFIG_DIR}/Can_Cfg.c
    ${CHASSIS_CONFIG_DIR}/CanIf_Cfg.c
    ${CHASSIS_CONFIG_DIR}/CanTp_Cfg.c
    ${CHASSIS_CONFIG_DIR}/PduR_Cfg.c
    ${CHASSIS_CONFIG_DIR}/Dem_Cfg.c
    ${CHASSIS_CONFIG_DIR}/Fee_Cfg.c
    ${CHASSIS_CONFIG_DIR}/NvM_Cfg.c
    test_crc.c
    test_det.c
    test_cantp.c
    test_canif.c
    test_pdur.c
    test_com.c
    config/Com_Cfg.c
    test_stbm.c
    config/StbM_Cfg.c
    ../ports/host/StbM_Host.c
    test_cannm.c
    config/CanNm_Cfg.c
    test_wdgm.c
    config/WdgM_Cfg.c
    ../ports/host/WdgM_Host.c
    test_fim.c
    config/FiM_Cfg.c
    test_ethtsyn.c
    config/EthTSyn_Cfg.c
    ../ports/host/EthTSyn_Host.c
    test_ethif.c
    test_tcpip.c
    test_mem.c
    test_dem.c
    test_crypto.c
    test_os.c
    ${CHASSIS_CONFIG_DIR}/Os_Cfg.c
    test_idsm.c
    test_fbl.c
    ${CHASSIS_CONFIG_DIR}/IdsM_Cfg.c)

# The host transport of the Bridge over UDP needs poll and the BSD socket
# structures; the Bridge tests run on POSIX hosts only.
if(NOT WIN32)
    target_sources(chassis_test PRIVATE
        test_bridge.c
        ${CHASSIS_CONFIG_DIR}/Bridge_Cfg.c
        ../ports/host/Bridge_Udp.c)
endif()

target_include_directories(chassis_test PRIVATE ${CHASSIS_CONFIG_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/config/ethif ${CMAKE_CURRENT_SOURCE_DIR}/config/tcpip ${CMAKE_CURRENT_SOURCE_DIR}/stubs
    ${CMAKE_CURRENT_SOURCE_DIR}/../ports/host)
target_link_libraries(chassis_test PRIVATE chassis_core)

add_test(NAME chassis_unit_tests COMMAND chassis_test)

# The diagnostic manager replaces the diagnostic stub of the first test program;
# both define the same router callbacks and can not share one program.
add_executable(chassis_dcm_test
    harness.c
    main_dcm.c
    stubs/Com_Cbk_Stub.c
    stubs/CanSm_Stub.c
    stubs/Dcm_Cbk_Stub.c
    stubs/NvM_Test_Cbk.c
    ../ports/host/Can_Host.c
    ../ports/host/Fls_Host.c
    ../ports/host/Crypto_Sw.c
    ../ports/host/Crypto_Sw_P256.c
    ${CHASSIS_CONFIG_DIR}/Can_Cfg.c
    ${CHASSIS_CONFIG_DIR}/CanIf_Cfg.c
    ${CHASSIS_CONFIG_DIR}/CanTp_Cfg.c
    ${CHASSIS_CONFIG_DIR}/PduR_Cfg.c
    ${CHASSIS_CONFIG_DIR}/Dcm_Cfg.c
    config/tcpip/TcpIp_Cfg.c
    config/tcpip/SoAd_Cfg.c
    config/doip/DoIP_Cfg.c
    ../ports/host/TcpIp_Loopback.c
    ${CHASSIS_CONFIG_DIR}/Dem_Cfg.c
    ${CHASSIS_CONFIG_DIR}/Fee_Cfg.c
    ${CHASSIS_CONFIG_DIR}/NvM_Cfg.c
    test_dcm.c
    test_tcpip.c
    test_doip.c
    test_fbl.c)

target_include_directories(chassis_dcm_test PRIVATE ../src/core/Dcm ${CMAKE_CURRENT_SOURCE_DIR}/config/tcpip ${CMAKE_CURRENT_SOURCE_DIR}/config/doip ${CMAKE_CURRENT_SOURCE_DIR}/config ${CHASSIS_CONFIG_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/stubs
    ${CMAKE_CURRENT_SOURCE_DIR}/../ports/host)
target_link_libraries(chassis_dcm_test PRIVATE chassis_core)

add_test(NAME chassis_dcm_tests COMMAND chassis_dcm_test)
# The secure onboard communication has its own small configuration: one
# secured receive PDU, one secured transmit PDU and one gateway transmit PDU.
add_executable(chassis_secoc_test
    harness.c
    main_secoc.c
    stubs/Com_Cbk_Stub.c
    stubs/CanSm_Stub.c
    stubs/Dcm_Stub.c
    ../ports/host/Can_Host.c
    ../ports/host/Crypto_Sw.c
    ../ports/host/Crypto_Sw_P256.c
    config/secoc/Can_Cfg.c
    config/secoc/CanIf_Cfg.c
    config/secoc/PduR_Cfg.c
    config/secoc/SecOC_Cfg.c
    ${CHASSIS_CONFIG_DIR}/CanTp_Cfg.c
    test_secoc.c)

target_include_directories(chassis_secoc_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/config/secoc ${CMAKE_CURRENT_SOURCE_DIR}/config
    ${CMAKE_CURRENT_SOURCE_DIR}/stubs ${CMAKE_CURRENT_SOURCE_DIR}/../ports/host)
target_link_libraries(chassis_secoc_test PRIVATE chassis_core)

add_test(NAME chassis_secoc_tests COMMAND chassis_secoc_test)
