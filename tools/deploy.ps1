# deploy.ps1 - copy the contents of boot/ to an SD card (FAT32)
#
# Usage (PowerShell):
#   .\tools\deploy.ps1 D:
#
# The SD card must already be formatted as FAT32.

param(
    [Parameter(Mandatory=$true)]
    [string]$Drive
)

$ErrorActionPreference = 'Stop'

$bootDir = Join-Path $PSScriptRoot '..\boot'
$bootDir = (Resolve-Path $bootDir).Path

if (-not (Test-Path $Drive)) {
    Write-Error "Drive '$Drive' not found."
    exit 1
}

$files = Get-ChildItem -File $bootDir
if ($files.Count -eq 0) {
    Write-Error "No files found in $bootDir"
    exit 1
}

foreach ($f in $files) {
    Copy-Item $f.FullName -Destination $Drive -Force
    Write-Output ("  copied {0}" -f $f.Name)
}

Write-Output ""
Write-Output "Done. Safely eject the SD card and boot the Raspberry Pi."
