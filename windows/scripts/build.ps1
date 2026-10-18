# Run from a Visual Studio Developer PowerShell with CMake installed.
param([ValidateSet('x64','ARM64')][string]$Architecture = 'x64')
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root "build-$Architecture"
cmake -S $root -B $build -A $Architecture
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed.' }
cmake --build $build --config Release
if ($LASTEXITCODE -ne 0) { throw 'Compilation failed.' }
New-Item -ItemType Directory -Path (Join-Path $root 'dist') -Force | Out-Null
$suffix = $Architecture.ToLowerInvariant()
Copy-Item (Join-Path $build 'Release\XonarU1Controls.exe') (Join-Path $root "dist\XonarU1Controls-$suffix.exe") -Force
