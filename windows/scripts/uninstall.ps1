# SPDX-License-Identifier: GPL-3.0-or-later
$ErrorActionPreference = 'Stop'
$destination = Join-Path $env:LOCALAPPDATA 'Programs\Xonar U1 Controls'
$target = Join-Path $destination 'XonarU1Controls.exe'
Remove-ItemProperty -Path 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' -Name 'XonarU1Controls' -ErrorAction SilentlyContinue
if (Test-Path -LiteralPath $target) {
    & $target --quit
    $processes = Get-Process -Name XonarU1Controls -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $target }
    foreach ($process in $processes) {
        if (-not $process.WaitForExit(5000)) { Stop-Process -Id $process.Id -Force }
    }
}
$shortcut = Join-Path ([Environment]::GetFolderPath('Programs')) 'Xonar U1 Controls.lnk'
Remove-Item -LiteralPath $shortcut -ErrorAction SilentlyContinue
foreach ($name in @('XonarU1Controls.exe','LICENSE','README-Windows.md')) {
    $item = Join-Path $destination $name
    if (Test-Path -LiteralPath $item) { Remove-Item -LiteralPath $item -Force }
}
Write-Host 'Xonar U1 Controls removed. Audio drivers and diagnostic logs were retained.'
