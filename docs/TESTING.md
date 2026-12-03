# Testing

## Test architecture

`tests/test_main.c` links platform-independent C modules also used by firmware. It runs with the installed Windows host compiler and CMake/Ninja without Zephyr or a board.

Coverage includes:

- Fixed-width little-endian 16-bit, signed 16-bit, and 32-bit encoding/decoding.
- Alarm boolean decoding and malformed payload lengths/values.
- Default configuration, interval and threshold bounds, invalid threshold gaps, and rejection without partial mutation.
- Stable configuration serialization/restoration and malformed encoded values.
- Sensor validity bounds for temperature, humidity, vibration, battery estimate, and validity state.
- Deterministic sensor profiles and sequence progression.
- NORMAL, WARNING, CRITICAL, and SENSOR_FAULT alarm transitions and hysteresis boundaries.
- Legal and illegal BLE link-state transitions including retry after link loss.

The host suite does not emulate Zephyr flash, BLE GATT callbacks, scheduler timing, SAADC, I2C, or physical sensors. The optional hardware provider is validated by compiling the Zephyr image; compilation is not a driver runtime test.

## Commands

```powershell
cmake -S . -B build\host-tests -GNinja
cmake --build build\host-tests
ctest --test-dir build\host-tests --output-on-failure
```

Build both standard firmware images:

```powershell
.\tools\build.ps1 -App peripheral
.\tools\build.ps1 -App central
```

Compile the optional sensor driver provider:

```powershell
.\tools\build.ps1 -App peripheral -Sensors hardware
```

## Results record

Verified on 2026-12-03 with nRF Connect SDK 3.4.0 / Zephyr 4.4.0 and the installed host compiler:

- Host CTest: 1/1 test executable passed; direct test output reported 71 assertions and 0 failures.
- Standard nRF52840 DK peripheral: build succeeded; Nordic SoftDevice Controller and Zephyr Settings/NVS configuration were selected.
- Standard nRF52840 DK central: build succeeded; Nordic SoftDevice Controller was selected.
- Optional SHT45/ADXL1002 peripheral variant: build succeeded with the Zephyr SHT4x driver, I2C0 pin map, and SAADC overlay. This validates compilation and devicetree integration only.
- Dashboard JavaScript syntax: `node --check dashboard/app.js` succeeded. No physical UART trace or BLE session was available for interaction testing.

No physical hardware results are claimed.

## Remaining unverified cases

- Runtime reads from SHT45 and ADXL1002 on physical wiring.
- ADXL1002 filter design, calibration, mounting, sample-window coverage, and sensor fault behavior.
- NVS retention across actual power loss and flash wear behavior.
- BLE connection, GATT discovery, notifications, configuration writes, and reconnection on a physical central/peripheral pair.
- Invalid ATT write response behavior through an independent BLE client.
- Physical RF coexistence/range, power consumption, battery life, and Bluetooth qualification.
