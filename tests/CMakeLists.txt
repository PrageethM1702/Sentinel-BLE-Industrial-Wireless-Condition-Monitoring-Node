add_executable(sentinel_host_tests
    test_main.c
    ../firmware/common/src/alarm.c
    ../firmware/common/src/config.c
    ../firmware/common/src/link_state.c
    ../firmware/common/src/protocol.c
    ../firmware/common/src/sensor.c
    ../firmware/common/src/sensor_sim.c
)
target_include_directories(sentinel_host_tests PRIVATE ../firmware/common/include)
if(MSVC)
    target_compile_options(sentinel_host_tests PRIVATE /W4)
else()
    target_compile_options(sentinel_host_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME sentinel_host_logic COMMAND sentinel_host_tests)
