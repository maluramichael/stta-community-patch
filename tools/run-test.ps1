# Startet einen STTA-Stand im Hintergrund, bestätigt Dialoge des Spiels gezielt, macht Fenster-Screenshots und
# beendet das Spiel.
#   pwsh tools/run-test.ps1 -Dir <Testordner>\nvidia-dgv -Name menu -Shots '8,15,25'
#   pwsh tools/run-test.ps1 -Dir ... -Name mission -Clicks '12:320,240,klick;18:100,200,klick' -Shots '16,40'
# Hintergrund (Vorgabe): Fenster hinten ohne Fokus (STTAFIX_BACKGROUND), ohne Ton (Startschalter "sound 0"), und
# am Ende steht, wie oft das Spiel in den Stichproben vorn war. -Visible schaltet das ab. Der Registry-Zweig des
# Spiels (VirtualStore) wird vorher gesichert und nachher zurückgespielt.
# Es werden keine Tasten an das Vordergrundfenster geschickt: Dialoge des Spielprozesses werden per
# VK_RETURN direkt an das Dialogfenster bestätigt, Screenshots nehmen nur das Spielfenster auf (PrintWindow).
param(
    [Parameter(Mandatory)] [string] $Dir,
    [Parameter(Mandatory)] [string] $Name,
    [string] $Shots = '8,15,25',      # Sekunden nach Start, kommagetrennt (pwsh -File kennt keine Arrays)
    [string] $OutDir = "$HOME\.claude\screenshots\stta-community-patch",
    [string] $GameArgs = 'nomovies',  # Kommandozeile fürs Spiel, z. B. 'nomovies debuglog'
    [string] $Clicks = '',            # 'Sekunde:x,y[,klick];...' in Spielkoordinaten, über sttafix-input.txt
    [hashtable] $Registry = @{},      # Werte für tools/set-registry.ps1, z. B. @{ FullScreen = 0 }
    [switch] $KeepRunning,            # Spiel am Ende nicht beenden (Registry bleibt dann gesetzt)
    [switch] $TestInput,              # STTAFIX_TEST=1 setzen: Proxy-DLL nimmt Cursor/Klick aus sttafix-input.txt
    [switch] $Visible                 # nicht im Hintergrund, mit Ton
)
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Text; using System.Runtime.InteropServices;
public static class Win {
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc p, IntPtr l);
  [DllImport("user32.dll")] public static extern int GetWindowThreadProcessId(IntPtr h, out int pid);
  [DllImport("user32.dll")] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
  [DllImport("user32.dll")] public static extern int GetDlgItemText(IntPtr h, int id, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint msg, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Ansi)] public struct SI {
    public int cb; public string r, desk, title; public int x, y, xs, ys, xc, yc, fill, flags; public short show, r2;
    public IntPtr r3, hin, hout, herr; }
  [StructLayout(LayoutKind.Sequential)] public struct PI { public IntPtr hp, ht; public int pid, tid; }
  [DllImport("kernel32.dll", CharSet = CharSet.Ansi, SetLastError = true)]
  public static extern bool CreateProcessA(string app, string cmd, IntPtr pa, IntPtr ta, bool inh, int flags,
    IntPtr env, string dir, ref SI si, out PI pi);
  // Startet ohne Aktivierung: das Spiel ruft ShowWindow(SW_SHOWDEFAULT), das nimmt wShowWindow aus STARTUPINFO
  public static int StartNoActivate(string exe, string args, string dir) {
    var si = new SI(); si.cb = Marshal.SizeOf(si); si.flags = 1; si.show = 4;  // STARTF_USESHOWWINDOW, SW_SHOWNOACTIVATE
    PI pi; if (!CreateProcessA(exe, "\"" + exe + "\" " + args, IntPtr.Zero, IntPtr.Zero, false, 0, IntPtr.Zero, dir, ref si, out pi)) return -1;
    return pi.pid; }
}
'@
New-Item -ItemType Directory -Force $OutDir | Out-Null
# echte Pixel: Die dinput.dll macht das Spiel DPI-bewusst, ohne das wären Fensterrechteck und Aufnahme bei
# 125/150 % Skalierung zu klein und abgeschnitten
[void][Win]::SetProcessDPIAware()

function Get-GameWindows([int] $procId) {
    $list = [System.Collections.Generic.List[object]]::new()
    [Win]::EnumWindows({ param($h, $l)
        $wp = 0; [void][Win]::GetWindowThreadProcessId($h, [ref]$wp)
        if ($wp -eq $procId -and [Win]::IsWindowVisible($h)) {
            $t = [Text.StringBuilder]::new(256); $c = [Text.StringBuilder]::new(256)
            [void][Win]::GetWindowText($h, $t, 256); [void][Win]::GetClassName($h, $c, 256)
            $list.Add([pscustomobject]@{ Handle = $h; Title = "$t"; Class = "$c" })
        }
        $true }, [IntPtr]::Zero) | Out-Null
    $list
}

function Confirm-Dialogs([int] $procId) {
    # MessageBox: Text im Static mit ID 0xFFFF, Bestätigen per WM_KEYDOWN/WM_KEYUP VK_RETURN direkt an den Dialog
    # (WM_COMMAND IDOK und UI Automation greifen bei der Win11-MessageBox nicht)
    foreach ($w in (Get-GameWindows $procId | Where-Object Class -eq '#32770')) {
        $t = [Text.StringBuilder]::new(1024); [void][Win]::GetDlgItemText($w.Handle, 0xFFFF, $t, 1024)
        "dialog '$($w.Title)': $t"
        [void][Win]::PostMessage($w.Handle, 0x0100, [IntPtr]0x0D, [IntPtr]::Zero)
        [void][Win]::PostMessage($w.Handle, 0x0101, [IntPtr]0x0D, [IntPtr]::Zero)
    }
}

function Save-GameWindow([int] $procId, [string] $path) {
    $w = Get-GameWindows $procId | Where-Object Class -ne '#32770' | Select-Object -First 1
    if (-not $w) { return "kein Spielfenster für $path" }
    $r = [Win+RECT]::new(); [void][Win]::GetWindowRect($w.Handle, [ref]$r)
    $width = [Math]::Max(1, $r.R - $r.L); $height = [Math]::Max(1, $r.B - $r.T)
    $bmp = [System.Drawing.Bitmap]::new($width, $height)
    $g = [System.Drawing.Graphics]::FromImage($bmp); $dc = $g.GetHdc()
    $ok = [Win]::PrintWindow($w.Handle, $dc, 2)   # PW_RENDERFULLCONTENT
    $g.ReleaseHdc($dc)
    if (-not $ok) { $g.CopyFromScreen($r.L, $r.T, 0, 0, $bmp.Size) }
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png); $g.Dispose(); $bmp.Dispose()
    "screenshot $path ({0}x{1}, Fenster '{2}', Klasse {3})" -f $width, $height, $w.Title, $w.Class
}

if (Get-Process StarshipTroopers -ErrorAction SilentlyContinue) { 'Es läuft schon eine StarshipTroopers.exe (andere Session?), kein Start'; exit 1 }
$log = Join-Path $Dir 'btlog.log'
if (Test-Path $log) { Remove-Item $log -Force }
Remove-Item (Join-Path $Dir 'sttafix.log'), (Join-Path $Dir 'sttafix-input.txt') -ErrorAction SilentlyContinue
$steps = @($Clicks -split ';' | Where-Object { $_ } | ForEach-Object {
    $t, $v = $_ -split ':', 2; [pscustomobject]@{ At = [double]$t; Input = ($v -replace ',', ' ') } })
if ($steps -or $TestInput) { $env:STTAFIX_TEST = '1' } else { Remove-Item Env:STTAFIX_TEST -ErrorAction SilentlyContinue }
if ($Visible) {
    Remove-Item Env:STTAFIX_BACKGROUND, Env:STTAFIX_DIAG -ErrorAction SilentlyContinue
} else {
    $env:STTAFIX_BACKGROUND = '1'; $env:STTAFIX_DIAG = '1'; $GameArgs = "$GameArgs sound 0"
}
$bts = 'HKCU\Software\Classes\VirtualStore\MACHINE\SOFTWARE\WOW6432Node\BTS'
$backup = Join-Path $env:TEMP "sttafix-bts-$PID.reg"
reg export $bts $backup /y > $null 2>&1
$haveBackup = $LASTEXITCODE -eq 0
if ($Registry.Count) { & "$PSScriptRoot\set-registry.ps1" @Registry > $null }

$times = @($Shots -split ',' | ForEach-Object { [int]$_ })
$next = 0; $step = 0; $samples = 0; $front = 0; $firstFront = $null; $lastFront = $null
$start = Get-Date
$gamePid = [Win]::StartNoActivate((Join-Path $Dir 'StarshipTroopers.exe'), $GameArgs, $Dir)
if ($gamePid -lt 0) { 'Start fehlgeschlagen'; exit 1 }
$p = Get-Process -Id $gamePid
$null = $p.Handle   # sonst ist ExitCode nach dem Ende leer
while ($next -lt $times.Count -and -not $p.HasExited) {
    $now = ((Get-Date) - $start).TotalSeconds
    $fg = 0; [void][Win]::GetWindowThreadProcessId([Win]::GetForegroundWindow(), [ref]$fg)
    $samples++
    if ($fg -eq $gamePid) { $front++; if ($null -eq $firstFront) { $firstFront = $now }; $lastFront = $now }
    Confirm-Dialogs $p.Id
    if ($step -lt $steps.Count -and $now -ge $steps[$step].At) {
        Set-Content -NoNewline -Path (Join-Path $Dir 'sttafix-input.txt') -Value $steps[$step].Input
        "{0,5:n1}s Eingabe {1}" -f $now, $steps[$step].Input
        $step++
    }
    if ($next -lt $times.Count -and $now -ge $times[$next]) {
        Save-GameWindow $p.Id (Join-Path $OutDir ("{0}-{1:00}s.png" -f $Name, $times[$next]))
        $next++
    }
    Start-Sleep -Milliseconds 50
}
if ($p.HasExited) {
    "exited after {0:n1}s with code 0x{1:X8}" -f ($p.ExitTime - $start).TotalSeconds, $p.ExitCode
} elseif ($KeepRunning) {
    "läuft weiter, PID $($p.Id)"
} else {
    "still running after {0:n1}s, killing" -f ((Get-Date) - $start).TotalSeconds
    Stop-Process -Id $p.Id -Force
    $p.WaitForExit(5000) > $null
}
"Vordergrund: $front von $samples Stichproben gehörten dem Spiel" + $(if ($front) { " ({0:n1}s bis {1:n1}s)" -f $firstFront, $lastFront })
if (-not $KeepRunning -and $haveBackup) { reg import $backup > $null 2>&1; Remove-Item $backup }
if (Test-Path $log) { "--- btlog.log (Ende)"; Get-Content $log -Tail 12 }
$fixlog = Join-Path $Dir 'sttafix.log'
if (Test-Path $fixlog) { "--- sttafix.log"; Get-Content $fixlog | Where-Object { $_ -notmatch '^diag' }; Get-Content $fixlog | Where-Object { $_ -match '^diag' } | Select-Object -Last 2 }
