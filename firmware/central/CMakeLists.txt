cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(sentinel_ble_central)

target_include_directories(app PRIVATE ../common/include src)

target_sources(app PRIVATE
    src/main.c
    ../common/src/link_state.c
    ../common/src/config.c
    ../common/src/protocol.c
)
