# Read-only dump of the beginning of the microSD (the part covered by galaxys-sd-ios6.img).
# Run in an elevated PowerShell:  powershell -ExecutionPolicy Bypass -File tools\windows\dump-sdcard.ps1 -Disk 3
# Only reads \\.\PhysicalDriveN; refuses any disk that is not ~31 GB removable USB with an MBR.
param(
    [Parameter(Mandatory = $true)][int]$Disk,
    [long]$Bytes = 2449473536,
    [string]$Out = ""
)
$ErrorActionPreference = 'Stop'
# $PSScriptRoot is empty inside param() defaults in Windows PowerShell 5.1
if (-not $Out) { $Out = Join-Path (Split-Path -Parent $MyInvocation.MyCommand.Path) '..\..\local\flash\card-dump.img' }
$d = Get-Disk -Number $Disk
if ($d.BusType -ne 'USB' -or $d.PartitionStyle -ne 'MBR' -or $d.Size -lt 28GB -or $d.Size -gt 31GB) {
    throw "Disk $Disk ($($d.FriendlyName), $($d.Size) bytes, $($d.BusType), $($d.PartitionStyle)) does not look like the 32 GB microSD"
}
$in = [System.IO.File]::Open("\\.\PhysicalDrive$Disk", 'Open', 'Read', 'ReadWrite')
$outPath = [System.IO.Path]::GetFullPath($Out)
$o = [System.IO.File]::Create($outPath)
$buf = New-Object byte[] (4MB)
$done = 0L
while ($done -lt $Bytes) {
    $want = [int][Math]::Min([long]$buf.Length, [long]($Bytes - $done))
    $n = $in.Read($buf, 0, $want)
    if ($n -le 0) { break }
    $o.Write($buf, 0, $n); $done += $n
    if (($done % 256MB) -eq 0) { Write-Host ("{0} MiB" -f ($done / 1MB)) }
}
$in.Close(); $o.Close()
Write-Host "read $done bytes -> $outPath"
