add_executable(chassis_test
    harness.c
    main.c
    stubs/Dcm_Stub.c
    stubs/CanSm_Stub.c
    ../ports/host/Can_Host.c
    config/Can_Cfg.c
    config/CanIf_Cfg.c
    config/CanTp_Cfg.c
    config/PduR_Cfg.c
    test_crc.c
    test_det.c
    test_cantp.c
    test_canif.c
    test_pdur.c)

target_include_directories(chassis_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/config ${CMAKE_CURRENT_SOURCE_DIR}/stubs
    ${CMAKE_CURRENT_SOURCE_DIR}/../ports/host)
target_link_libraries(chassis_test PRIVATE chassis_core)

add_test(NAME chassis_unit_tests COMMAND chassis_test)