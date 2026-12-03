# Build and Run

## Inspected environment report

Inspection was read-only. No package was installed, and no global environment variables or unrelated SDK projects were modified.

| Component | Observed on this workspace | Selection |
|---|---|---|
| Host OS and shell | Windows, PowerShell | Native Windows build script |
| WSL2 | Distribution enumeration was denied by the host | Not used by these commands |
| VS Code | 1.143.1 | Workspace tasks included |
| nRF Connect SDK | v3.4.0 at `C:\ncs\v3.4.0` | Selected |
| Zephyr | 4.4.0 in that SDK tree | Selected |
| Toolchain | Matching bundle at `C:\ncs\toolchains\dcbdc366a1` | Selected |
| ARM compiler | `arm-zephyr-eabi-gcc` 14.3.0 | Firmware builds |
| Zephyr SDK bundle | 1.0.1 reported by toolchain | Firmware builds |
| Python | System 3.13.1; bundled 3.12.4 | Bundled Python used for Zephyr |
| CMake | System 3.29.2; bundled 4.2.1 | Bundled CMake used for firmware |
| Ninja | System 1.12; toolchain Ninja available | Bundled Ninja used for firmware |
| Git | 2.46.2 | SDK safe-directory settings are process-local |
| west | No usable system `west`; SDK-bundled Python module exists | CMake build avoids modifying installed SDK workspace |
| Host C compiler | GCC 13.2.0 / MinGW | Host-native tests |

## Standard simulated firmware build

The default peripheral selects the deterministic software sensor provider. The build script uses the observed SDK/toolchain paths, a temporary Zephyr junction, and short workspace paths because the checkout path contains a space. Environment overrides are scoped to the child PowerShell process.

```powershell
.\tools\build.ps1 -App peripheral
.\tools\build.ps1 -App central
```

Expected ELF locations:

```text
build/ncs-v3.4.0/peripheral/zephyr/zephyr.elf
build/ncs-v3.4.0/central/zephyr/zephyr.elf
```

## Optional hardware-provider compile

Compile the hardware sensor variant separately from the simulated image:

```powershell
.\tools\build.ps1 -App peripheral -Sensors hardware
```

Its ELF is `build/ncs-v3.4.0/hardware/peripheral/zephyr/zephyr.elf`. The target overlay binds the SHT45 I2C address to 0x44, I2C0 to P0.26/P0.27, and ADXL1002 analog output to P0.02/AIN0. This is a compile check only until a board and sensors are wired. For a real setup, use a regulated 3.0 V sensor supply target, shared ground, confirm the DK rail, add an analog anti-alias filter, then verify the ADC input range and sensitivity calibration. The firmware does not control or measure physical sensor accuracy.

The optional ADXL1002 sensitivity defaults to 24,000 µV/g, calculated from the datasheet's typical 40 mV/g at 5 V by supply-ratio scaling for a 3.0 V design target. It is a configurable starting parameter, not a calibrated value. If your actual sensor supply differs, configure `CONFIG_SENTINEL_ADXL1002_SENSITIVITY_UV_PER_G` accordingly based on the datasheet and physical calibration.

## Process-local SDK path overrides

If the matching SDK/toolchain lives elsewhere, set these variables in the current PowerShell session:

```powershell
$env:SENTINEL_NCS_ROOT = 'D:\sdk\v3.4.0'
$env:SENTINEL_TOOLCHAIN_ROOT = 'D:\toolchains\matching-bundle'
.\tools\build.ps1 -App peripheral
```

## Host-native tests

```powershell
cmake -S . -B build\host-tests -GNinja
cmake --build build\host-tests
ctest --test-dir build\host-tests --output-on-failure
```

## Install on a clean Windows machine

Install nRF Connect SDK v3.4.0 and its matching toolchain using Nordic's official [nRF Util SDK Manager guide](https://docs.nordicsemi.com/r/bundle/nrfutil/page/nrfutil-sdk-manager/nrfutil-sdk-manager.html) or [VS Code setup](https://docs.nordicsemi.com/r/bundle/nrf-connect-vscode/page/get_started/quick_setup.html/installing-sdk-and-toolchain-for-the-first-time). If using CLI, the official command is `nrfutil sdk-manager install v3.4.0`; it is not run automatically by this project.

For a fresh isolated west workspace, use the pinned manifest:

```powershell
New-Item -ItemType Directory -Force C:\ncs\workspaces\sentinel
Set-Location C:\ncs\workspaces\sentinel
git clone https://github.com/PrageethM1702/Sentinel-BLE-Industrial-Wireless-Condition-Monitoring-Node.git sentinel-ble
west init -l .\sentinel-ble
west update
west zephyr-export
```

Do not run `west update` inside an existing SDK installation shared with other projects. The currently installed NCS tree did not expose full import metadata to `west list`, so this project passed installed SDK module paths directly to CMake instead.

## Dashboard

Open `dashboard/index.html` in a browser, or run:

```powershell
python -m http.server 8000 --directory dashboard
```

Then open `http://127.0.0.1:8000`. Select **Preview software profile** to see deterministic normal, warning, critical, and sensor-fault states generated in the browser, or select **Load UART log** to import an unmodified firmware trace. The software profile is identified as generated data and does not show a BLE connection. Imported logs are parsed in the browser and are not uploaded; the dashboard supports the `simulated telemetry` and `SHT45+ADXL1002 telemetry` peripheral log markers.

## Troubleshooting

- **SDK/toolchain path not found:** set `SENTINEL_NCS_ROOT` and `SENTINEL_TOOLCHAIN_ROOT` in the current PowerShell session.
- **Zephyr uses system Python or CMake:** run `tools/build.ps1`; it prepends the matching toolchain's bundled tools.
- **Git dubious ownership:** the build script configures safe-directory exceptions only in the child build process.
- **Hardware provider can't find `sht45`:** ensure `-Sensors hardware` is used; the build script includes the sensor overlay and configuration.
- **Hardware sample returns a fault:** verify I2C address/pins, shared ground, sensor rail, analog filtering, ADC mapping, and that all devices are physically connected. This software build does not run without the sensors.
- **Path behavior under WSL:** these scripts use Windows PowerShell and Windows paths. A Linux WSL build requires a separate Linux Zephyr/toolchain setup and Linux CMake build directory.
- **NVS retention:** host codec round-trip is not a flash-retention test. Verify persistence on a powered nRF52840 target before claiming it.
