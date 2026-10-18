# SPDX-License-Identifier: GPL-3.0-or-later
$ErrorActionPreference = 'Stop'
$nativeArch = if ($env:PROCESSOR_ARCHITEW6432) { $env:PROCESSOR_ARCHITEW6432 } else { $env:PROCESSOR_ARCHITECTURE }
$suffix = if ($nativeArch -eq 'ARM64') { 'arm64' } elseif ($nativeArch -eq 'AMD64') { 'x64' } else { throw 'Windows 11 x64 or ARM64 is required.' }
$source = Join-Path $PSScriptRoot "XonarU1Controls-$suffix.exe"
if (-not (Test-Path -LiteralPath $source)) { throw "Missing executable: $source. Extract the entire ZIP first." }
$destination = Join-Path $env:LOCALAPPDATA 'Programs\Xonar U1 Controls'
$target = Join-Path $destination 'XonarU1Controls.exe'
if (Test-Path -LiteralPath $target) {
    & $target --quit
    $processes = Get-Process -Name XonarU1Controls -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $target }
    foreach ($process in $processes) {
        if (-not $process.WaitForExit(5000)) { Stop-Process -Id $process.Id -Force }
    }
}
New-Item -ItemType Directory -Path $destination -Force | Out-Null
Copy-Item -LiteralPath $source -Destination $target -Force
foreach ($name in @('LICENSE','README-Windows.md','uninstall.ps1','THIRD_PARTY_NOTICES.md','RELEASE_NOTES.md','SECURITY.md','VERSION')) {
    $item = Join-Path $PSScriptRoot $name
    if (Test-Path -LiteralPath $item) { Copy-Item -LiteralPath $item -Destination $destination -Force }
}
$licenses = Join-Path $PSScriptRoot 'third_party'
if (Test-Path -LiteralPath $licenses) { Copy-Item -LiteralPath $licenses -Destination $destination -Recurse -Force }
$runKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
if (-not (Test-Path -LiteralPath $runKey)) { New-Item -Path $runKey | Out-Null }
New-ItemProperty -Path $runKey -Name 'XonarU1Controls' -PropertyType String -Value ('"' + $target + '"') -Force | Out-Null
$shell = New-Object -ComObject WScript.Shell
$shortcut = $shell.CreateShortcut((Join-Path ([Environment]::GetFolderPath('Programs')) 'Xonar U1 Controls.lnk'))
$shortcut.TargetPath = $target
$shortcut.WorkingDirectory = $destination
$shortcut.Save()
Start-Process -FilePath $target
Write-Host 'Xonar U1 Controls installed and started. It starts automatically after you sign in.'
Write-Host 'Connect the Xonar U1; choose any default playback device in Windows Sound settings.'
Write-Host 'Log file: %LOCALAPPDATA%\Xonar U1\controls.log'
