add_executable(chassis_test
    harness.c
    main.c
    test_crc.c
    test_det.c)

target_link_libraries(chassis_test PRIVATE chassis_core)

add_test(NAME chassis_unit_tests COMMAND chassis_test)
