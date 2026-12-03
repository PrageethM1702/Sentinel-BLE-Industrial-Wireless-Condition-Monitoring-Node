$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $PSScriptRoot
Push-Location $repoRoot
try {
    & cmake -S . -B build\host-tests -GNinja
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & cmake --build build\host-tests
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & ctest --test-dir build\host-tests --output-on-failure
    exit $LASTEXITCODE
} finally {
    Pop-Location
}
