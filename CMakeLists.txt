cmake_minimum_required(VERSION 3.20)
project(sentinel_ble_host_logic C)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
