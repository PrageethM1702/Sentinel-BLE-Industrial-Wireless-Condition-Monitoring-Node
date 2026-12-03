param(
    [Parameter(Mandatory = $true)]
    [ValidateSet('peripheral', 'central')]
    [string]$App,
    [ValidateSet('simulated', 'hardware')]
    [string]$Sensors = 'simulated'
)

$ErrorActionPreference = 'Stop'
$sdkRoot = if ($env:SENTINEL_NCS_ROOT) { $env:SENTINEL_NCS_ROOT } else { 'C:\ncs\v3.4.0' }
$toolchainRoot = if ($env:SENTINEL_TOOLCHAIN_ROOT) { $env:SENTINEL_TOOLCHAIN_ROOT } else { 'C:\ncs\toolchains\dcbdc366a1' }
$zephyr = Join-Path $sdkRoot 'zephyr'
$python = Join-Path $toolchainRoot 'opt\bin\python.exe'
$cmake = Join-Path $toolchainRoot 'opt\bin\cmake.exe'
$ninja = Join-Path $toolchainRoot 'opt\bin\ninja.exe'
$sdkInstall = Join-Path $toolchainRoot 'opt\zephyr-sdk'
$alias = Join-Path $env:TEMP 'sentinel-ble-zephyr-4.4.0'

foreach ($required in @($zephyr, $python, $cmake, $ninja, $sdkInstall)) {
    if (-not (Test-Path -LiteralPath $required)) {
        throw "Required Zephyr/NCS component not found: $required. Set SENTINEL_NCS_ROOT and SENTINEL_TOOLCHAIN_ROOT."
    }
}

if (-not (Test-Path -LiteralPath $alias)) {
    New-Item -ItemType Junction -Path $alias -Target $zephyr | Out-Null
} else {
    $aliasItem = Get-Item -LiteralPath $alias -Force
    if (-not ($aliasItem.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "Expected the temporary Zephyr alias to be a junction: $alias"
    }
}

if (-not ('SentinelPathNative' -as [type])) {
    Add-Type @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class SentinelPathNative {
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    public static extern uint GetShortPathName(string longPath, StringBuilder shortPath, uint bufferLength);
}
'@
}

function Get-ShortPath([string]$Path) {
    $buffer = New-Object System.Text.StringBuilder 1024
    $length = [SentinelPathNative]::GetShortPathName([IO.Path]::GetFullPath($Path), $buffer, $buffer.Capacity)
    if ($length -eq 0 -or $length -ge $buffer.Capacity) {
        throw "Could not resolve an 8.3 path for: $Path"
    }
    return $buffer.ToString()
}

$repoRoot = Split-Path -Parent $PSScriptRoot
$repoShort = Get-ShortPath $repoRoot
$source = Join-Path $repoShort "firmware\$App"
$buildFlavor = if ($App -eq 'peripheral' -and $Sensors -eq 'hardware') { 'hardware\' } else { '' }
$build = Join-Path $repoShort "build\ncs-v3.4.0\$buildFlavor$App"
$cache = Join-Path $repoShort 'build\ncs-v3.4.0\zephyr-cache'
$modules = (@(
    (Join-Path $sdkRoot 'nrf'),
    (Join-Path $sdkRoot 'nrfxlib'),
    (Join-Path $sdkRoot 'modules\hal\nordic'),
    (Join-Path $sdkRoot 'modules\hal\cmsis'),
    (Join-Path $sdkRoot 'modules\hal\cmsis_6')
) | ForEach-Object { $_.Replace('\', '/') }) -join ';'

New-Item -ItemType Directory -Force -Path $cache | Out-Null
$zephyrAliasCmake = $alias.Replace('\', '/')
$env:ZEPHYR_BASE = $zephyrAliasCmake
$env:ZEPHYR_TOOLCHAIN_VARIANT = 'zephyr'
$env:ZEPHYR_SDK_INSTALL_DIR = $sdkInstall.Replace('\', '/')
$env:ZEPHYR_MODULES = $modules
$env:USER_CACHE_DIR = $cache.Replace('\', '/')
$env:CCACHE_DISABLE = '1'
$env:PATH = (Join-Path $toolchainRoot 'opt\bin') + ';' + $env:PATH
$env:GIT_CONFIG_COUNT = '2'
$env:GIT_CONFIG_KEY_0 = 'safe.directory'
$env:GIT_CONFIG_VALUE_0 = (Join-Path $sdkRoot 'nrf').Replace('\', '/')
$env:GIT_CONFIG_KEY_1 = 'safe.directory'
$env:GIT_CONFIG_VALUE_1 = $zephyr.Replace('\', '/')

$pythonCmake = $python.Replace('\', '/')
$arguments = @(
    '-S', $source,
    '-B', $build,
    '-GNinja',
    '-DBOARD=nrf52840dk/nrf52840',
    "-DCMAKE_MAKE_PROGRAM=$ninja",
    "-DPython3_EXECUTABLE=$pythonCmake",
    "-DPYTHON_EXECUTABLE=$pythonCmake",
    "-DZEPHYR_BASE=$zephyrAliasCmake",
    "-DZEPHYR_MODULES=$modules",
    "-DZEPHYR_TOOLCHAIN_VARIANT=zephyr",
    "-DZEPHYR_SDK_INSTALL_DIR=$($sdkInstall.Replace('\', '/'))",
    "-DUSER_CACHE_DIR=$($cache.Replace('\', '/'))",
    '-DUSE_CCACHE=0'
)
if ($App -eq 'central') {
    # Clear any cached controller overlay left by an earlier workspace build.
    $arguments += '-DDTC_OVERLAY_FILE='
}
if ($App -eq 'peripheral' -and $Sensors -eq 'hardware') {
    $hardwareConfig = (Join-Path $source 'prj_hardware.conf').Replace('\', '/')
    $baseOverlay = (Join-Path $source 'app.overlay').Replace('\', '/')
    $hardwareOverlay = (Join-Path $source 'app_hardware.overlay').Replace('\', '/')
    $arguments += "-DEXTRA_CONF_FILE=$hardwareConfig"
    $arguments += "-DDTC_OVERLAY_FILE=$baseOverlay;$hardwareOverlay"
}

Write-Host "Configuring Sentinel-BLE $App for nrf52840dk/nrf52840 (NCS v3.4.0 / Zephyr 4.4.0; sensor backend: $Sensors)..."
& $cmake @arguments
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Host "Building $App..."
& $cmake --build $build --parallel 1
exit $LASTEXITCODE
