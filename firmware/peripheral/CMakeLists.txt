cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(sentinel_ble_peripheral)

target_include_directories(app PRIVATE
    ../common/include
    src
)

target_sources(app PRIVATE
    src/main.c
    src/app_state.c
    src/gatt_service.c
    src/settings_store.c
    ../common/src/alarm.c
    ../common/src/config.c
    ../common/src/protocol.c
    ../common/src/sensor.c
)

if(CONFIG_SENTINEL_SENSOR_BACKEND_NRF52840)
    target_sources(app PRIVATE src/sensor_nrf52840.c)
else()
    target_sources(app PRIVATE ../common/src/sensor_sim.c)
endif()
