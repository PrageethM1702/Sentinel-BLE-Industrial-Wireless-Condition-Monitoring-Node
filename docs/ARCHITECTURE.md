# Architecture

## System boundary

SENTINEL-BLE is a two-image software product: a BLE peripheral representing an industrial condition monitor and a separate central client. Both target `nrf52840dk/nrf52840` using Zephyr 4.4.0 from nRF Connect SDK 3.4.0. Standard BLE controller selection is left to the Nordic SDK configuration.

The peripheral application consumes a small `sentinel_sensor_t` read interface. The default deterministic provider supplies software-generated profiles. The optional hardware provider reads a Sensirion SHT45 through Zephyr's SHT4x sensor driver and an Analog Devices ADXL1002 through the nRF52840 SAADC. Both return the same validated `sentinel_sample_t`; alarm, protocol, and GATT logic do not depend on the provider.

## Peripheral data flow

1. The selected provider reads temperature, relative humidity, and vibration RMS. The software provider also supplies deterministic fault and alarm profiles.
2. Application logic validates the complete sample against declared ranges.
3. The independent alarm state machine classifies vibration and applies 100 mg hysteresis.
4. A mutex-protected state module exposes consistent configuration, sample, and alarm snapshots to GATT callbacks.
5. The GATT server encodes scalar values in explicit little-endian byte arrays and sends notifications to subscribed clients.
6. Configuration writes are validated as one candidate before state changes. Accepted values are queued for Zephyr Settings/NVS persistence.

## Central data flow

The central scans advertisements for the Sentinel service UUID, connects, discovers the service and characteristics, reads initial values, subscribes to telemetry and alarm characteristics, then writes interval and threshold configuration. Work items serialize GATT operations. Connection loss moves the client through a retry wait before scanning again.

## Hardware sensor wiring target

| Device signal | nRF52840 DK signal | Firmware mapping | Notes |
|---|---|---|---|
| SHT45 SDA | P0.26 | I2C0 SDA | Board pinctrl in the installed DK DTS |
| SHT45 SCL | P0.27 | I2C0 SCL | Board pinctrl in the installed DK DTS |
| SHT45 address | I2C 0x44 | `sht45@44` node | SHT4x fixed address |
| ADXL1002 VOUT | P0.02 / AIN0 | SAADC channel 0, `NRF_SAADC_AIN0` | Use analog filtering and protect the SAADC input range |
| Sensor ground | DK ground | Shared ground | Required for I2C and single-ended ADC |
| Sensor supply | regulated 3.0 V design target | shared sensor supply | Confirm the actual board rail and analog output range before wiring |

The SHT45 wiring and SAADC input are declared in `firmware/peripheral/app_hardware.overlay`; I2C pinctrl uses `i2c0_default` from the nRF52840 DK pinctrl include. This is a GPIO/peripheral pin map, not a shield mapping. The ADC sampling window is 256 samples at a configured 25 µs interval, followed by mean removal and RMS conversion. The ADXL1002 has an 11 kHz bandwidth; use an analog anti-alias filter, and validate the filter, sample timing, and calibrated sensitivity on hardware before relying on measurements. The I2C bus also needs pull-up resistors to a supply compatible with both devices.

## Shared modules

| Module | Responsibility |
|---|---|
| `config` | Defaults, boundary/cross-field checks, stable six-byte config encoding |
| `protocol` | Fixed-width little-endian scalar and alarm encoding/decoding |
| `sensor` | Provider interface and common sample range validation |
| `sensor_sim` | Deterministic normal, warning, critical, fault, and cycling profiles |
| `sensor_nrf52840` | SHT45 reads and ADXL1002 SAADC RMS window |
| `alarm` | Four-state alarm transitions and threshold hysteresis |
| `link_state` | Hardware-independent legal central connection states |
| `ble_uuid.h` | Shared source of truth for the custom GATT UUIDs |

## Persistence

The peripheral uses Zephyr Settings with an NVS backend. The devicetree overlay assigns a 64 KiB flash partition at `0x000F0000` named `sentinel-storage`. The settings subtree stores interval, warning threshold, and critical threshold as separate little-endian 16-bit values. The complete restored configuration is validated before use; invalid stored values are replaced with defaults. Host tests cover portable encoding and restoration logic but do not emulate flash retention.

## Concurrency and error handling

- The state module protects shared configuration, samples, and alarm snapshots with a Zephyr mutex.
- Configuration changes validate all fields together and do not partially apply.
- Settings writes run on delayable work, outside the ATT write callback.
- Sensor I/O errors and invalid samples map to `SENSOR_FAULT`.
- The GATT client validates handles, callback lengths, ATT results, and operation start errors.
- Firmware logs identify the selected sensor backend; battery estimate remains explicitly simulated.

## Reliability scope

No watchdog is enabled. The project does not define a watchdog health contract or have board reset-recovery results. The code uses Zephyr work queues, bounded BLE operation flows, validation, and error logging; a watchdog policy should be added with a board-specific reset test.

## Official references

- [Nordic nRF52840 Product Specification: pin assignments](https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/pin.html?contentId=hMpuE~dcsjrrIlIt8ErcrQ) describes the device GPIO and analog pin assignments.
- [Nordic nRF52840 DK connector interface](https://docs.nordicsemi.com/r/bundle/ug_nrf52840_dk/page/ug/dk/connector_if.html) documents access to the DK GPIO signals.
- [Zephyr GATT API](https://docs.zephyrproject.org/latest/services/connectivity/bluetooth/api/gatt.html) documents server/client, discovery, reads, writes, notifications, and subscriptions.
- [Zephyr Settings subsystem](https://docs.zephyrproject.org/latest/services/storage/settings/index.html) documents settings loading and storage backends including NVS.
- [Zephyr ADC API](https://docs.zephyrproject.org/latest/hardware/peripherals/adc.html) documents the devicetree-backed ADC API used by the SAADC provider.
