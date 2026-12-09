# Compila o WarlockIron no Windows (Release), roda os testes e gera o zip.
# Uso: powershell -ExecutionPolicy Bypass -File tools\build.ps1 [-Config Release|Debug] [-NoTests] [-Package]
param(
    [ValidateSet('Release', 'Debug')] [string]$Config = 'Release',
    [switch]$NoTests,
    [switch]$Package
)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')

cmake --preset windows
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
cmake --build build/windows --config $Config --parallel
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
if (-not $NoTests) {
    ctest --test-dir build/windows -C $Config --output-on-failure
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
if ($Package) {
    Push-Location build/windows
    cpack -C $Config
    Pop-Location
}
Write-Host "Executável: build/windows/$Config/warlockiron.exe"
