# Probe Anzeige/Maus mit dgVoodoo (Karte 3322): Conf setzen, Spiel in D:\Games\stta\nvidia-dgv starten,
# Cursor an Bildschirmpunkte setzen, DIAG-Zeilen aus sttafix.log lesen, Screenshot, optional Alt+Enter/Alt+Tab.
# Übernimmt Bildschirm und Maus: nur starten, wenn niemand am Rechner arbeitet. Vorher den BTS-Zweig des
# VirtualStore exportieren und die unveränderte Conf als work\dgVoodoo.conf.orig ablegen.
# Die DIAG-Zeilen schreibt nur eine dinput.dll mit eingebauter Diagnose (Cursor, Client, Clip, Vordergrund).
param([string]$Name, [string]$Conf = '', [int]$Full = 0, [string]$Points = '', [int]$Wait = 14, [string]$Keys = '', [int]$W = 1024, [int]$H = 768)
$dir = 'D:\Games\stta\nvidia-dgv'
$shots = "$HOME\.claude\screenshots\stta-community-patch\kanboard-3322"
New-Item -ItemType Directory -Force $shots | Out-Null
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Text; using System.Runtime.InteropServices;
public static class P {
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc p, IntPtr l);
  [DllImport("user32.dll")] public static extern int GetWindowThreadProcessId(IntPtr h, out int pid);
  [DllImport("user32.dll")] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern int GetWindowLong(IntPtr h, int i);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte sc, int f, IntPtr e);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
}
'@
function Set-Conf([string]$spec) {
  $text = Get-Content "$dir\dgVoodoo.conf" -Raw
  foreach ($kv in ($spec -split ';' | Where-Object { $_ })) {
    $k, $v = $kv -split '=', 2
    $text = [regex]::Replace($text, "(?m)^($k\s*=)[^\r\n]*", "`${1} $v")
  }
  Set-Content "$dir\dgVoodoo.conf" $text -NoNewline
}
function Get-Win([int]$procId) {
  $script:found = $null
  [P]::EnumWindows({ param($h, $l) $wp = 0; [void][P]::GetWindowThreadProcessId($h, [ref]$wp)
    if ($wp -eq $procId -and [P]::IsWindowVisible($h)) { $c = [Text.StringBuilder]::new(64); [void][P]::GetClassName($h, $c, 64)
      if ("$c" -ne '#32770' -and -not $script:found) { $script:found = $h } }; $true }, [IntPtr]::Zero) | Out-Null
  $script:found
}
function Shot([IntPtr]$h, [string]$file) {
  $r = [P+RECT]::new(); [void][P]::GetWindowRect($h, [ref]$r)
  $bmp = [Drawing.Bitmap]::new([Math]::Max(1,$r.R-$r.L), [Math]::Max(1,$r.B-$r.T)); $g = [Drawing.Graphics]::FromImage($bmp)
  $g.CopyFromScreen($r.L, $r.T, 0, 0, $bmp.Size); $bmp.Save("$shots\$file.png"); $g.Dispose(); $bmp.Dispose()
  "shot $file rect $($r.L),$($r.T)-$($r.R),$($r.B) style 0x{0:X8} fg {1}" -f [P]::GetWindowLong($h, -16), ([P]::GetForegroundWindow() -eq $h)
}
Copy-Item "$PSScriptRoot\..\work\dgVoodoo.conf.orig" "$dir\dgVoodoo.conf" -Force
Set-Conf $Conf
$vs = 'HKCU:\Software\Classes\VirtualStore\MACHINE\SOFTWARE\WOW6432Node\BTS\SPPD\v1.00.000\Display\{5D81DC88-A7D2-4BFE-AF63-9CA4C08B4BEE}\Preferences'
Set-ItemProperty $vs 'Full Screen' $Full -Type DWord; Set-ItemProperty $vs Width $W -Type DWord; Set-ItemProperty $vs Height $H -Type DWord
Remove-Item "$dir\sttafix.log" -ErrorAction SilentlyContinue
$p = Start-Process "$dir\StarshipTroopers.exe" -ArgumentList 'nomovies' -WorkingDirectory $dir -PassThru
"PID $($p.Id)"
Start-Sleep $Wait
$h = Get-Win $p.Id
if (-not $h) { 'kein Fenster'; Stop-Process -Id $p.Id -Force; exit 1 }
Shot $h "$Name-start"
$i = 0
foreach ($pt in ($Points -split ';' | Where-Object { $_ })) {
  $x, $y = $pt -split ','; [void][P]::SetCursorPos([int]$x, [int]$y); Start-Sleep -Milliseconds 1200; $i++
  "set $x,$y"; Get-Content "$dir\sttafix.log" | Select-String DIAG | Select-Object -Last 1
}
if ($Keys -eq 'altenter') {
  [P]::keybd_event(0x12,0,0,0); [P]::keybd_event(0x0D,0,0,0); [P]::keybd_event(0x0D,0,2,0); [P]::keybd_event(0x12,0,2,0)
  Start-Sleep 4; Shot $h "$Name-altenter"
  Get-Content "$dir\sttafix.log" | Select-String DIAG | Select-Object -Last 1
  [P]::keybd_event(0x12,0,0,0); [P]::keybd_event(0x0D,0,0,0); [P]::keybd_event(0x0D,0,2,0); [P]::keybd_event(0x12,0,2,0)
  Start-Sleep 4; Shot $h "$Name-altenter2"
  Get-Content "$dir\sttafix.log" | Select-String DIAG | Select-Object -Last 1
}
if ($Keys -eq 'alttab') {
  [P]::keybd_event(0x12,0,0,0); [P]::keybd_event(0x09,0,0,0); [P]::keybd_event(0x09,0,2,0); [P]::keybd_event(0x12,0,2,0)
  Start-Sleep 3; "nach Alt+Tab fg-Spiel: $([P]::GetForegroundWindow() -eq $h)"
  Get-Content "$dir\sttafix.log" | Select-String DIAG | Select-Object -Last 1
  Add-Type -AssemblyName System.Windows.Forms; "Clip global jetzt: $([System.Windows.Forms.Cursor]::Clip)"
}
Stop-Process -Id $p.Id -Force
