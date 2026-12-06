# Screenshot von Launcher oder Setup, im Hintergrund (STTAFIX_BACKGROUND): Fenster ohne Fokus hinter allen anderen,
# Aufnahme per PrintWindow, danach wird der eigene Prozess beendet (nichts wird gespeichert).
#   pwsh tools/shot-launcher.ps1 -Exe <Testordner>\release-test\sttalauncher.exe -Name launcher
param([Parameter(Mandatory)] [string] $Exe, [Parameter(Mandatory)] [string] $Name,
      [string] $OutDir = "$HOME\.claude\screenshots\stta-community-patch", [string] $Arguments = '')
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Dlg {
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc p, IntPtr l);
  [DllImport("user32.dll")] public static extern int GetWindowThreadProcessId(IntPtr h, out int pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [StructLayout(LayoutKind.Sequential)] public struct R { public int L, T, Ri, B; }
}
'@
[void][Dlg]::SetProcessDPIAware()
New-Item -ItemType Directory -Force $OutDir | Out-Null
$env:STTAFIX_BACKGROUND = '1'
$p = if ($Arguments) { Start-Process $Exe -ArgumentList $Arguments -PassThru } else { Start-Process $Exe -PassThru }
$front = $false
$script:h = [IntPtr]::Zero
# bis 20 s warten: den ersten Start einer neuen Exe hält der Virenscanner auf. Danach noch kurz zeichnen lassen.
$found = $null
for ($i = 0; $i -lt 400 -and ($null -eq $found -or $i -lt $found + 20); $i++) {
    Start-Sleep -Milliseconds 50
    $fg = 0; [void][Dlg]::GetWindowThreadProcessId([Dlg]::GetForegroundWindow(), [ref]$fg)
    if ($fg -eq $p.Id) { $front = $true }
    [void][Dlg]::EnumWindows({ param($w, $l)
        $id = 0; [void][Dlg]::GetWindowThreadProcessId($w, [ref]$id)
        if ($id -eq $p.Id -and [Dlg]::IsWindowVisible($w)) { $script:h = $w; return $false }
        $true }, [IntPtr]::Zero)
    if ($null -eq $found -and $script:h -ne [IntPtr]::Zero) { $found = $i }
}
if ($script:h -eq [IntPtr]::Zero) { 'kein Fenster'; Stop-Process -Id $p.Id -Force; exit 1 }
$r = [Dlg+R]::new(); [void][Dlg]::GetWindowRect($script:h, [ref]$r)
$bmp = [System.Drawing.Bitmap]::new($r.Ri - $r.L, $r.B - $r.T)
$g = [System.Drawing.Graphics]::FromImage($bmp); $dc = $g.GetHdc(); [void][Dlg]::PrintWindow($script:h, $dc, 2); $g.ReleaseHdc($dc)
$path = Join-Path $OutDir "$Name.png"; $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png); $g.Dispose(); $bmp.Dispose()
Stop-Process -Id $p.Id -Force
"$path ($($r.Ri - $r.L)x$($r.B - $r.T)), im Vordergrund gewesen: $front"
