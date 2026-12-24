add_executable(chassis_test
    harness.c
    main.c
    stubs/Dcm_Stub.c
    stubs/CanSm_Stub.c
    ../ports/host/Can_Host.c
    ${CHASSIS_CONFIG_DIR}/Can_Cfg.c
    ${CHASSIS_CONFIG_DIR}/CanIf_Cfg.c
    ${CHASSIS_CONFIG_DIR}/CanTp_Cfg.c
    ${CHASSIS_CONFIG_DIR}/PduR_Cfg.c
    test_crc.c
    test_det.c
    test_cantp.c
    test_canif.c
    test_pdur.c)

target_include_directories(chassis_test PRIVATE ${CHASSIS_CONFIG_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/stubs
    ${CMAKE_CURRENT_SOURCE_DIR}/../ports/host)
target_link_libraries(chassis_test PRIVATE chassis_core)

add_test(NAME chassis_unit_tests COMMAND chassis_test)