# Screenshot nur des STTA-Fensters (Klasse "Starship Troopers") per PrintWindow, ohne Fokuswechsel.
#   pwsh tools/shot.ps1 -Name nvidia-optionen
param([Parameter(Mandatory)] [string] $Name, [string] $OutDir = "$HOME\.claude\screenshots\stta-community-patch")
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Shot {
  [DllImport("user32.dll")] public static extern IntPtr FindWindow(string c, string t);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [StructLayout(LayoutKind.Sequential)] public struct R { public int L, T, Ri, B; }
}
'@
$h = [Shot]::FindWindow('Starship Troopers', [NullString]::Value)
if ($h -eq [IntPtr]::Zero) { 'kein Spielfenster'; exit 1 }
$r = [Shot+R]::new(); [void][Shot]::GetWindowRect($h, [ref]$r)
$bmp = [System.Drawing.Bitmap]::new($r.Ri - $r.L, $r.B - $r.T)
$g = [System.Drawing.Graphics]::FromImage($bmp); $dc = $g.GetHdc(); [void][Shot]::PrintWindow($h, $dc, 2); $g.ReleaseHdc($dc)
New-Item -ItemType Directory -Force $OutDir | Out-Null
$path = Join-Path $OutDir "$Name.png"; $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png); $g.Dispose(); $bmp.Dispose()
$path
