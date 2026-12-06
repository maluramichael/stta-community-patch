# Klick bzw. Cursor an ein mit run-test.ps1 -KeepRunning gestartetes Spiel (Testkanal sttafix-input.txt, ohne die
# echte Maus), danach Screenshot des Fensters.
#   pwsh tools/game-input.ps1 -ProcessId 1234 -Click 556,447 -Name briefing [-Wait 4]
param([Parameter(Mandatory)] [int] $ProcessId, [string] $Click = '', [string] $Name = '', [int] $Wait = 4,
      [string] $OutDir = "$HOME\.claude\screenshots\stta-community-patch")
$dir = Split-Path (Get-Process -Id $ProcessId -ErrorAction Stop).Path
if ($Click) {
    $x, $y = $Click -split ','
    Set-Content -NoNewline -Path "$dir\sttafix-input.txt" -Value "$x $y klick"
}
Start-Sleep $Wait
if ($Name) { & "$PSScriptRoot\shot.ps1" -ProcessId $ProcessId -Name $Name -OutDir $OutDir }
