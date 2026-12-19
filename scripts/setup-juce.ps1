# Clone JUCE into third_party/juce for the Windows build.
param(
    [string]$Tag = "9.0.7"
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$dest = Join-Path $root "third_party\juce"

if (Test-Path (Join-Path $dest "CMakeLists.txt")) {
    Write-Host "JUCE already present at $dest"
    exit 0
}

New-Item -ItemType Directory -Force -Path (Join-Path $root "third_party") | Out-Null
git clone --depth 1 --branch $Tag https://github.com/juce-framework/JUCE.git $dest
Write-Host "JUCE $Tag cloned to $dest"
