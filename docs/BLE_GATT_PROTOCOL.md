# BLE GATT protocol, version 1

## Service identity

Protocol version 1 uses the 128-bit service UUID `7f510000-1b15-4aee-9a22-5e7f5c01a001`. The device advertises the complete local name `SENTINEL-BLE-01` and this service UUID. The central selects the device by UUID, not by name alone. Scalar fields are fixed-width and little-endian; the firmware never sends a compiler-dependent C structure over BLE.

The service uses the UUID family `7f5100xx-1b15-4aee-9a22-5e7f5c01a001`:

| UUID | Characteristic | Properties | ATT permission | Encoding, unit, and valid range | Notify behavior |
|---|---|---|---|---|---|
| `7f510001-1b15-4aee-9a22-5e7f5c01a001` | Temperature | Read, Notify | Read | signed `int16`, LE; centi-degrees Celsius; −4000…12500 (−40.00…125.00 °C) | Each valid telemetry cycle |
| `7f510002-1b15-4aee-9a22-5e7f5c01a001` | Relative humidity | Read, Notify | Read | unsigned `uint16`, LE; centi-percent RH; 0…10000 (0.00…100.00 %RH) | Each valid telemetry cycle |
| `7f510003-1b15-4aee-9a22-5e7f5c01a001` | Vibration RMS | Read, Notify | Read | unsigned `uint16`, LE; milligravity (mg); 0…20000 mg | Each valid telemetry cycle |
| `7f510004-1b15-4aee-9a22-5e7f5c01a001` | Device status | Read, Notify | Read | `uint8`: 0 NORMAL, 1 WARNING, 2 CRITICAL, 3 SENSOR_FAULT | Each measurement cycle, including sensor-fault state |
| `7f510005-1b15-4aee-9a22-5e7f5c01a001` | Battery estimate (simulated) | Read, Notify | Read | `uint8`, percent; 0…100; explicitly simulated | Each valid telemetry cycle |
| `7f510006-1b15-4aee-9a22-5e7f5c01a001` | Warning alarm | Read, Notify | Read | `uint8` boolean; 1 for WARNING or CRITICAL, otherwise 0 | Each measurement cycle |
| `7f510007-1b15-4aee-9a22-5e7f5c01a001` | Critical alarm | Read, Notify | Read | `uint8` boolean; 1 only for CRITICAL, otherwise 0 | Each measurement cycle |
| `7f510008-1b15-4aee-9a22-5e7f5c01a001` | Measurement interval | Read, Write | Read, Write | unsigned `uint16`, LE; milliseconds; 100…60000 | No notification; ATT write response is the acknowledgement |
| `7f510009-1b15-4aee-9a22-5e7f5c01a001` | Warning vibration threshold | Read, Write | Read, Write | unsigned `uint16`, LE; mg; 100…20000 subject to cross-field validation | No notification; ATT write response is the acknowledgement |
| `7f51000a-1b15-4aee-9a22-5e7f5c01a001` | Critical vibration threshold | Read, Write | Read, Write | unsigned `uint16`, LE; mg; 100…20000 subject to cross-field validation | No notification; ATT write response is the acknowledgement |
| `7f51000b-1b15-4aee-9a22-5e7f5c01a001` | Firmware version | Read | Read | UTF-8/ASCII bytes without trailing NUL; current value `1.0.0` | None |
| `7f51000c-1b15-4aee-9a22-5e7f5c01a001` | Uptime | Read | Read | unsigned `uint32`, LE; seconds since boot; wraps at `2^32` | None; the current application exposes uptime for read |

Every notifying characteristic has its own Client Characteristic Configuration Descriptor (CCCD). A client must enable notifications using the CCCD before the server sends them. The central discovers each CCCD and subscribes individually.

## Configuration validation

The interval range is 100 to 60000 ms. The warning threshold must be at least 100 mg. The critical threshold may not exceed 20000 mg, must be greater than warning, and must be at least 100 mg above warning. Defaults are 1000 ms, 1500 mg warning, and 2500 mg critical. The alarm engine uses a 100 mg clear hysteresis.

Each write is exactly two bytes, little-endian, at offset zero. The peripheral forms a candidate from the existing configuration and rejects any candidate that violates any bound. Because warning and critical values are separate characteristics, a client changing both thresholds must choose an order whose intermediate configuration is valid. The included central writes warning 1400 mg, then critical 2400 mg; both are valid intermediate updates from defaults.

## ATT errors

| Condition | ATT response |
|---|---|
| Configuration write not exactly two bytes | Invalid Attribute Value Length (`0x0D`) |
| Write offset is nonzero | Invalid Offset (`0x07`) |
| Invalid interval or threshold combination | Value Not Allowed (`0x13`) |
| Attempt to write a non-writable attribute | Write Not Permitted (`0x03`) |
| Telemetry read while the current sensor sample is invalid | Unlikely Error (`0x0E`) |

The central logs failed operations and skips unavailable handles rather than decoding absent or malformed values.

## Examples

Temperature `24.80 °C` is represented as signed integer 2480, bytes `B0 09` (little-endian `0x09B0`). Humidity `45.20 %RH` is 4520, bytes `A8 11`. Vibration `1500 mg` is bytes `DC 05`. Writing warning threshold `1400 mg` sends bytes `78 05`.

## Security and compatibility

Protocol version is included in the UART startup banner and documented here. Version 1 does not enable BLE pairing, encryption, authenticated writes, or authorization; configuration is writable by a connected client. A production deployment requires an approved security policy and authenticated access to writable configuration. Future protocol changes should add a versioned characteristic or service revision and specify backward-compatible behavior before field use.

## Source references

The implementation follows Zephyr's documented [GATT server and client APIs](https://docs.zephyrproject.org/latest/services/connectivity/bluetooth/api/gatt.html) and [Zephyr GAP APIs](https://docs.zephyrproject.org/latest/services/connectivity/bluetooth/api/gap.html).
