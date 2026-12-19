# Build FAT//SAT (JUCE edition) for Windows x64.
# Run from the repository root: scripts\build-windows.ps1
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot

if (-not (Test-Path (Join-Path $root "third_party\juce\CMakeLists.txt"))) {
    & (Join-Path $PSScriptRoot "setup-juce.ps1")
}

$build = Join-Path $root "build"
cmake -S $root -B $build -G "Visual Studio 17 2022" -A x64
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

cmake --build $build --config Release --target FatSat_VST3 FatSat_Standalone
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host ""
Write-Host "Built:"
Get-ChildItem -Recurse -Path $build -Filter "FatSat*.vst3" -ErrorAction SilentlyContinue | Select-Object -ExpandProperty FullName
Get-ChildItem -Recurse -Path $build -Filter "FatSat*.exe" -ErrorAction SilentlyContinue | Select-Object -ExpandProperty FullName
