# Schreibt die Registry-Werte, die sonst Installer und Konfigurationsprogramm (setup.exe) anlegen.
# Ohne Adminrechte: STTA ist ein 32-Bit-Programm ohne Manifest, Windows virtualisiert seine HKLM-Zugriffe
# nach HKCU\Software\Classes\VirtualStore\MACHINE\SOFTWARE\WOW6432Node. Dort liest das Spiel zuerst.
#   pwsh tools/set-registry.ps1 [-Width 1024 -Height 768 -Bpp 32]
# Welche Werte das Spiel liest, steht in docs/testaufbau.md.
param(
    [int] $Width = 1024,
    [int] $Height = 768,
    [int] $Bpp = 32,
    [int] $FullScreen = 1,
    [string] $Locale = ''   # leer lassen = Englisch (Standard der Exe), sonst eng/ger/spa/fre
)
$root = 'HKCU:\Software\Classes\VirtualStore\MACHINE\SOFTWARE\WOW6432Node\BTS'
$sppdGuid = '{5D81DC88-A7D2-4BFE-AF63-9CA4C08B4BEE}'            # Export SPPD_GUID der D3D.dll (1.0, 1.1, Nvidia gleich)
$halDevice = '{84E63DE0-46AA-11CF-816F-0000C020156E}'           # IID_IDirect3DHALDevice
$primaryDisplay = '{246C510F-1813-11D3-A1CE-000001219738}'      # DirectDraw-Gerät: Platzhalter der D3D.dll für die primäre Anzeige (0x10026ef0)

$general = "$root\SPPD\v1.00.000\Display\General"
$prefs = "$root\SPPD\v1.00.000\Display\$sppdGuid\Preferences"
New-Item -Force $general | Out-Null
New-Item -Force $prefs | Out-Null
New-ItemProperty -Force $general -Name 'Driver' -PropertyType String -Value $sppdGuid | Out-Null
$dwords = [ordered]@{ 'Full Screen' = $FullScreen; 'Width' = $Width; 'Height' = $Height; 'BPP' = $Bpp; 'TBPP' = $Bpp;
                      'Z Depth' = 16; 'Palette' = 0; 'AutoMipMap' = 1 }
foreach ($k in $dwords.Keys) { New-ItemProperty -Force $prefs -Name $k -PropertyType DWord -Value $dwords[$k] | Out-Null }
New-ItemProperty -Force $prefs -Name 'DirectDraw' -PropertyType String -Value $primaryDisplay | Out-Null
New-ItemProperty -Force $prefs -Name 'D3D Driver' -PropertyType String -Value $halDevice | Out-Null
if ($Locale) {
    New-Item -Force "$root\Locale" | Out-Null
    New-ItemProperty -Force "$root\Locale" -Name 'CurrentLocale' -PropertyType String -Value $Locale | Out-Null
}
Get-ItemProperty $general | Select-Object Driver | Format-List | Out-String
Get-ItemProperty $prefs | Select-Object * -ExcludeProperty PS* | Format-List | Out-String
