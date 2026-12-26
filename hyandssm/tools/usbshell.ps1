# SPDX-License-Identifier: GPL-2.0
#
# HyAndSSM: runs commands on the 6.18 test kernel through its USB serial shell
# (hyandssm/test-init/usbshell.sh), from Windows. The gadget is VID 1d6b PID 0104; Windows binds its
# inbox CDC ACM driver and gives it a COM port.
#
#   powershell -NoProfile -File usbshell.ps1 -Command "dmesg | tail -n 20" [-Timeout 20] [-Port COM5]
#   powershell -NoProfile -File usbshell.ps1 -Wait 180        # wait for the port, print its name
#
# Each command is followed by an end marker, so the script returns as soon as the output is complete
# (or after -Timeout seconds). The shell echoes the typed line; the echo is dropped from the output.
param(
    [string]$Command = '',
    [int]$Timeout = 20,
    [int]$Wait = 0,
    [string]$Port = ''
)
$ErrorActionPreference = 'Stop'

function Find-Port {
    $dev = Get-CimInstance Win32_PnPEntity -ErrorAction SilentlyContinue |
        Where-Object { $_.PNPDeviceID -like 'USB\VID_1D6B&PID_0104*' -and $_.Name -match '\((COM\d+)\)' } |
        Select-Object -First 1
    if ($dev -and $dev.Name -match '\((COM\d+)\)') { return $Matches[1] }
    return ''
}

if (-not $Port) {
    $deadline = (Get-Date).AddSeconds([Math]::Max($Wait, 0))
    do {
        $Port = Find-Port
        if ($Port -or (Get-Date) -ge $deadline) { break }
        Start-Sleep -Seconds 2
    } while ($true)
}
if (-not $Port) { Write-Error 'No HyAndSSM USB serial port (VID 1D6B, PID 0104) found.'; exit 2 }
if (-not $Command) { Write-Output $Port; exit 0 }

$sp = New-Object System.IO.Ports.SerialPort $Port, 115200, 'None', 8, 'One'
$sp.NewLine = "`n"
$sp.ReadTimeout = 500
$sp.DtrEnable = $true
$sp.RtsEnable = $true
$sp.Open()
try {
    $marker = '__HYANDSSM_END_' + [Guid]::NewGuid().ToString('N').Substring(0, 8) + '__'
    $sp.DiscardInBuffer()
    # The marker is built from two halves, so the echo of the typed line does not match it.
    $half = $marker.Length / 2
    $sp.Write("$Command; echo `"$($marker.Substring(0, $half))`"`"$($marker.Substring($half))`"`n")
    $out = New-Object System.Text.StringBuilder
    $deadline = (Get-Date).AddSeconds($Timeout)
    while ((Get-Date) -lt $deadline) {
        try { [void]$out.Append($sp.ReadExisting()) } catch { }
        if ($out.ToString().Contains($marker)) { break }
        Start-Sleep -Milliseconds 100
    }
    $text = $out.ToString() -replace "`r", ''
    $lines = $text -split "`n"
    $result = @()
    foreach ($line in $lines) {
        if ($line.Contains($marker)) { break }
        if ($line.Contains($Command) -and $line.Contains('echo')) { continue }   # the echoed command line
        $result += $line
    }
    $result -join "`n"
    if (-not $text.Contains($marker)) { Write-Warning "no end marker within $Timeout s (output may be cut)"; exit 1 }
} finally {
    $sp.Close()
}
