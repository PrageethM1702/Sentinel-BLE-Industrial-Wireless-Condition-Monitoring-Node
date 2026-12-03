# Design Decisions

## NCS 3.4.0 and Zephyr 4.4.0

The environment already contained a matching nRF Connect SDK and toolchain, so the project uses them rather than downloading or replacing dependencies. The build script selects the bundled Python 3.12, CMake, Ninja, and ARM GNU compiler. Global Python and CMake settings are untouched. SDK paths can be overridden per PowerShell process.

The installed SDK did not provide complete west import metadata to `west list`; running `west update` would modify an existing SDK workspace. The build script passes the installed NCS module directories directly to CMake. `west.yml` records the compatible NCS release for a new isolated workspace.

## Board target and BLE controller

The installed Zephyr board target is `nrf52840dk/nrf52840`. The applications rely on the Nordic SDK's normal controller selection; no simulation-only software BLE controller override remains.

## Sensor component selection

The optional hardware design uses:

- **Sensirion SHT45** for digital temperature and relative humidity over I2C. The installed Zephyr 4.4 tree provides a `sensirion,sht4x` driver and devicetree binding.
- **Analog Devices ADXL1002** for single-axis vibration sensing. ADI lists it for industrial condition monitoring and specifies an analog output, ±50 g range, 11 kHz bandwidth, and typical sensitivity of 40 mV/g at 5 V. The firmware computes windowed RMS after removing the measured mean.

The ADXL1002 sensitivity is ratiometric to its supply. The firmware default, 24,000 µV/g, is a nominal starting point derived from 40 mV/g at 5 V scaled to a 3.0 V supply target. Confirm the supply and calibrate on hardware; this project makes no sensor accuracy claim. The 11 kHz sensor bandwidth requires an external anti-alias filter for sampling. Its design and the RMS window behavior require hardware validation for the actual machine and mounting.

## Pin assignment

The hardware variant sets I2C0 to the nRF52840 DK pinctrl definition P0.26 SDA and P0.27 SCL. ADXL1002 VOUT is mapped to SAADC AIN0/P0.02 (`NRF_SAADC_AIN0`). This mapping is expressed in `firmware/peripheral/app_hardware.overlay` and is based on the installed Nordic board DTS and product pin assignments. It does not use Arduino header mapping. The actual DK header connection and electrical rail must be confirmed against the official board guide before wiring.

## Portable wire protocol

All values use explicit fixed-width byte encoders rather than transmitting compiler-dependent C structures. This avoids padding, alignment, and endianness dependencies. UUIDs, permissions, units, valid ranges, and ATT behavior are documented in `BLE_GATT_PROTOCOL.md`.

## Alarm behavior

The alarm engine monitors vibration RMS in mg. Defaults are a 1500 mg warning threshold and a 2500 mg critical threshold, with 100 mg hysteresis for clearing. It has no Zephyr or BLE dependency and reports SENSOR_FAULT for invalid samples or configuration.

## Configuration persistence

Zephyr Settings backed by NVS was selected because it is supported by the installed SDK and nRF52840 flash. The application assigns a final 64 KiB partition. Validated configuration is saved asynchronously after an accepted write so ATT callbacks do not block on flash. An ATT success means runtime acceptance; a later settings log indicates that the storage API reported success.

## Dashboard

The dashboard is a static local HTML/CSS/JavaScript page with an inline SVG chart. It uses no build chain, remote assets, or backend. It parses imported UART files in the browser and does not establish calibration, measurement validity, or battery life.

## Official references

- [nRF52840 Product Specification: pin assignments](https://docs.nordicsemi.com/r/bundle/ps_nrf52840/page/pin.html?contentId=hMpuE~dcsjrrIlIt8ErcrQ)
- [nRF52840 DK connector interface](https://docs.nordicsemi.com/r/bundle/ug_nrf52840_dk/page/ug/dk/connector_if.html)
- [Sensirion SHT45 product page](https://sensirion.com/products/catalog/SHT45)
- [Analog Devices ADXL1001/ADXL1002 datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/ADXL1001-1002.pdf)
- [Analog Devices condition-monitoring design article](https://www.analog.com/en/resources/technical-articles/condition-monitoring-system-design-choices.html)
- [Zephyr SHT4x binding in the selected source release](https://github.com/zephyrproject-rtos/zephyr/blob/v4.4.0/dts/bindings/sensor/sensirion%2Csht4x.yaml)
- [Zephyr ADC API](https://docs.zephyrproject.org/latest/hardware/peripherals/adc.html)
