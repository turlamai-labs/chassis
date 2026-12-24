add_executable(chassis_test
    harness.c
    main.c
    stubs/CanIf_Stub.c
    stubs/PduR_Stub.c
    config/CanTp_Cfg.c
    test_crc.c
    test_det.c
    test_cantp.c)

target_include_directories(chassis_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/config ${CMAKE_CURRENT_SOURCE_DIR}/stubs)
target_link_libraries(chassis_test PRIVATE chassis_core)

add_test(NAME chassis_unit_tests COMMAND chassis_test)