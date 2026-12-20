<#
Run the Saturn disc in Ymir and print what it reports (S4-1, D-S4-12).

  powershell -ExecutionPolicy Bypass -File tools\saturn_run.ps1

Uses a private emulator profile in build-saturn\ymir-profile, so the owner's
Ymir settings and saves are not touched. The marker and the command bytes are
placed in that profile's backup RAM; the disc writes its report there
(platforms\saturn\sat_host.c). BIOS files stay where they are.

  -Command  up to 8 bytes for the disc, for example -Command 1,0,2
  -Seconds  give up after this long
  -Shot     save a picture of the emulator window (.png) when the disc is done
  -ShotAt   also save one at these seconds after the start
  -NoCache  run without SH-2 cache emulation
  -NoMarker leave the marker out, like a real console: after -Seconds, check
            that the disc did not touch the backup RAM
#>
param(
    [string]$Command = '',
    [int]$Seconds = 90,
    [string]$Shot = '',
    [string]$ShotAt = '',
    [switch]$NoCache,
    [switch]$NoMarker,
    [string]$Disc = '',
    [string]$Ymir = 'C:\Users\admin\tools\ymir-0.4.3'
)
$ErrorActionPreference = 'Stop'
# Lists arrive as text: powershell -File does not split "1,0,2".
$commandBytes = @($Command -split ',' | Where-Object { $_ } | ForEach-Object { [byte]$_ })
$shotTimes = @($ShotAt -split ',' | Where-Object { $_ } | ForEach-Object { [int]$_ })

$root = Split-Path -Parent $PSScriptRoot
$out = Join-Path $root 'build-saturn'
if (-not $Disc) { $Disc = Join-Path $out 'vrx.cue' }
if (-not (Test-Path $Disc)) { throw "No disc image: $Disc (run tools/saturn_build.sh)" }

# --- Private profile -------------------------------------------------------
$prof = Join-Path $out 'ymir-profile'
$state = Join-Path $prof 'state'
New-Item -ItemType Directory -Force $state | Out-Null
$toml = Get-Content (Join-Path $Ymir 'Ymir.toml') -Raw
$ipl = (Join-Path $Ymir 'roms\ipl')
$cache = if ($NoCache) { 'false' } else { 'true' }
$toml = $toml -replace "IPLROMImages = '[^']*'", "IPLROMImages = '$ipl'"
$toml = $toml -replace 'EmulateSH2Cache = \w+', "EmulateSH2Cache = $cache"
$toml = $toml -replace '(?m)^Mute = \w+', 'Mute = true'
$toml = $toml -replace 'PauseWhenUnfocused = \w+', 'PauseWhenUnfocused = false'
$toml = $toml -replace "VideoStandard = '\w+'", "VideoStandard = 'NTSC'"
[IO.File]::WriteAllText((Join-Path $prof 'Ymir.toml'), $toml)
foreach ($f in 'bup-int.bin', 'smpc-us_eu.bin', 'imgui.ini') {
    $src = Join-Path $Ymir "state\$f"
    if (Test-Path $src) { Copy-Item -Force $src (Join-Path $state $f) }
}
New-Item -ItemType Directory -Force (Join-Path $state 'updates') | Out-Null
[IO.File]::WriteAllText((Join-Path $state 'updates\.onboarded'), '') # no update question
[IO.File]::WriteAllText((Join-Path $state 'window.txt'), '60 60 980 764')

# Record layout: platforms\saturn\sat_host.c.
$bup = Join-Path $state 'bup-int.bin'
$bytes = [IO.File]::ReadAllBytes($bup)
if ($bytes.Length -ne 32768) { throw "Unexpected backup RAM size $($bytes.Length)" }
for ($i = 0x6000; $i -lt 0x8000; $i++) { $bytes[$i] = 0 }
if (-not $NoMarker) { [Text.Encoding]::ASCII.GetBytes('VRXHOST1').CopyTo($bytes, 0x6000) }
for ($i = 0; $i -lt [Math]::Min($commandBytes.Length, 8); $i++) { $bytes[0x6008 + $i] = $commandBytes[$i] }
[IO.File]::WriteAllBytes($bup, $bytes)

function Read-Report {
    $fs = [IO.File]::Open($bup, 'Open', 'Read', 'ReadWrite, Delete')
    try {
        $b = New-Object byte[] 32768
        [void]$fs.Read($b, 0, $b.Length)
    } finally { $fs.Close() }
    $len = $b[0x6011] * 256 + $b[0x6012]
    [pscustomobject]@{
        Status = $b[0x6010]
        Text = [Text.Encoding]::ASCII.GetString($b, 0x6013, [Math]::Min($len, 0x8000 - 0x6013))
    }
}

# --- Window picture --------------------------------------------------------
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class SatWin {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
}
'@
[void][SatWin]::SetProcessDPIAware()
function Save-Window($proc, $path) {
    $proc.Refresh()
    $r = New-Object SatWin+RECT
    if (-not [SatWin]::GetClientRect($proc.MainWindowHandle, [ref]$r) -or $r.R -le 0) {
        Write-Warning 'no window to picture'; return
    }
    $bmp = New-Object Drawing.Bitmap $r.R, $r.B
    $g = [Drawing.Graphics]::FromImage($bmp)
    $dc = $g.GetHdc()
    [void][SatWin]::PrintWindow($proc.MainWindowHandle, $dc, 3) # client area, composited
    $g.ReleaseHdc($dc); $g.Dispose()
    $full = if ([IO.Path]::IsPathRooted($path)) { $path } else { Join-Path (Get-Location) $path }
    $bmp.Save($full, [Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
}

# --- Run -------------------------------------------------------------------
$proc = Start-Process (Join-Path $Ymir 'ymir-sdl3.exe') -PassThru -ArgumentList @('-p', "`"$prof`"", "`"$Disc`"")
$clock = [Diagnostics.Stopwatch]::StartNew()
$pending = @($shotTimes | Sort-Object)
$report = $null
try {
    while ($clock.Elapsed.TotalSeconds -lt $Seconds -and -not $proc.HasExited) {
        Start-Sleep -Milliseconds 200
        if ($pending.Count -and $clock.Elapsed.TotalSeconds -ge $pending[0]) {
            $name = if ($Shot) { $Shot -replace '\.png$', '' } else { Join-Path $out 'shot' }
            Save-Window $proc "$name-$($pending[0])s.png"
            $pending = @($pending | Select-Object -Skip 1)
        }
        $report = Read-Report
        if ($report.Status -eq 2 -and -not $pending.Count) { break }
    }
    if ($Shot -and -not $proc.HasExited) { Start-Sleep -Milliseconds 400; Save-Window $proc $Shot }
} finally {
    if (-not $proc.HasExited) { $proc.Kill(); [void]$proc.WaitForExit(5000) } # only the emulator started above
}
if ($NoMarker) {
    $same = [Convert]::ToBase64String([IO.File]::ReadAllBytes($bup)) -eq [Convert]::ToBase64String($bytes)
    Write-Output "backup RAM untouched: $same"
    exit [int](-not $same)
}
if ($report) { $report.Text }
if (-not $report -or $report.Status -ne 2) {
    Write-Output "NOT FINISHED after $([int]$clock.Elapsed.TotalSeconds) s (status $($report.Status))"
    exit 1
}
