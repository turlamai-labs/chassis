add_executable(chassis_test
    harness.c
    main.c
    stubs/Dcm_Stub.c
    stubs/CanSm_Stub.c
    ../ports/host/Can_Host.c
    ../ports/host/Fls_Host.c
    ../ports/host/Crypto_Sw.c
    ../ports/host/Crypto_Sw_P256.c
    ${CHASSIS_CONFIG_DIR}/Can_Cfg.c
    ${CHASSIS_CONFIG_DIR}/CanIf_Cfg.c
    ${CHASSIS_CONFIG_DIR}/CanTp_Cfg.c
    ${CHASSIS_CONFIG_DIR}/PduR_Cfg.c
    ../test/config/Dem_Cfg.c
    ../test/config/Fee_Cfg.c
    ../test/config/NvM_Cfg.c
    test_crc.c
    test_det.c
    test_cantp.c
    test_canif.c
    test_pdur.c
    test_mem.c
    test_dem.c
    test_crypto.c
    test_idsm.c
    test_fbl.c
    ../test/config/IdsM_Cfg.c)

target_include_directories(chassis_test PRIVATE ${CHASSIS_CONFIG_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/stubs
    ${CMAKE_CURRENT_SOURCE_DIR}/../ports/host)
target_link_libraries(chassis_test PRIVATE chassis_core)

add_test(NAME chassis_unit_tests COMMAND chassis_test)

# The diagnostic manager replaces the diagnostic stub of the first test program;
# both define the same router callbacks and can not share one program.
add_executable(chassis_dcm_test
    harness.c
    main_dcm.c
    stubs/CanSm_Stub.c
    stubs/Dcm_Cbk_Stub.c
    ../ports/host/Can_Host.c
    ../ports/host/Fls_Host.c
    ../ports/host/Crypto_Sw.c
    ../ports/host/Crypto_Sw_P256.c
    ${CHASSIS_CONFIG_DIR}/Can_Cfg.c
    ${CHASSIS_CONFIG_DIR}/CanIf_Cfg.c
    ${CHASSIS_CONFIG_DIR}/CanTp_Cfg.c
# Dcm_Cfg.c and Dcm_Cfg.h are the output of casting for test/config/dcm.rkt
# (the header comment of dcm.rkt says how to regenerate them).
    ${CHASSIS_CONFIG_DIR}/PduR_Cfg.c
    ../test/config/Dcm_Cfg.c
    ../test/config/Dem_Cfg.c
    ../test/config/Fee_Cfg.c
    ../test/config/NvM_Cfg.c
    test_dcm.c
    test_fbl.c)

target_include_directories(chassis_dcm_test PRIVATE ../src/core/Dcm ${CMAKE_CURRENT_SOURCE_DIR}/config ${CHASSIS_CONFIG_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/stubs
    ${CMAKE_CURRENT_SOURCE_DIR}/../ports/host)
target_link_libraries(chassis_dcm_test PRIVATE chassis_core)

add_test(NAME chassis_dcm_tests COMMAND chassis_dcm_test)
# The secure onboard communication has its own small configuration: one
# secured receive PDU, one secured transmit PDU and one gateway transmit PDU.
add_executable(chassis_secoc_test
    harness.c
    main_secoc.c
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
