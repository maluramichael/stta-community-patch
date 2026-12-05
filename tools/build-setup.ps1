# Baut dinput.dll, Patcher und Setup mit Versionsnummer, lässt die Tests und die XP-Prüfung laufen und schnürt
# build/sttafix-setup-<version>.exe und build/sttafix-<version>.zip. Derselbe Ablauf wie in
# .github/workflows/build.yml, damit lokal und auf GitHub dasselbe Setup entsteht.
#   pwsh -File tools/build-setup.ps1 [-Version 0.3.0]
# Vorlage: re-playbook/templates/tools/build-setup.ps1 (HANDBUCH.md Abschnitt 13), angepasst an den Patch:
# - Keine Spieldateien auf GitHub: Die Deltas (*.dlt) kommen aus dem eigenen Release 0.2.0. Sie hängen nur an den
#   Originaldateien von 1.0, 1.1 und Nvidia, nicht am Code, und sind byte-gleich mit einem lokalen Build
#   (geprüft 05.12.2026). Liegen die Spieldateien lokal vor (tools/build.ps1, Parameter Base10/Patch11/Nvidia),
#   erzeugt build.ps1 die Deltas selbst.
# - dgVoodoo2 kommt unverändert aus Deges Release 2.87.6 auf GitHub (für das Setup ab Windows 8).
# Beide Downloads sind per SHA256 festgenagelt.
param([string]$Version = 'dev', [switch]$FromRelease)   # -FromRelease: Deltas aus dem Release wie auf GitHub, auch wenn Spieldateien da sind
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$build = Join-Path $repo 'build'
New-Item -ItemType Directory -Force $build | Out-Null

function Get-Pinned([string]$url, [string]$sha256, [string]$file) {
    if (-not (Test-Path $file) -or (Get-FileHash $file -Algorithm SHA256).Hash -ne $sha256) {
        Write-Host "Lade $url"
        Invoke-WebRequest -Uri $url -OutFile $file -UseBasicParsing
    }
    $got = (Get-FileHash $file -Algorithm SHA256).Hash
    if ($got -ne $sha256) { throw "SHA256 von $file ist $got, erwartet $sha256" }
}

# dgVoodoo2: build.ps1 nimmt work\dgvoodoo\zip\MS\x86
$dgv = Join-Path $repo 'work\dgvoodoo\zip'
if (-not (Test-Path "$dgv\MS\x86\DDraw.dll")) {
    $zip = Join-Path $build 'dgVoodoo2_87_6.zip'
    Get-Pinned 'https://github.com/dege-diosg/dgVoodoo2/releases/download/2.87.6/dgVoodoo2_87_6.zip' `
        '9AFA493396FEEC7108F42A2D97661EEF96BBAAC5ADDF0DFB5CFBC3001CD76A0A' $zip
    Expand-Archive $zip $dgv -Force
}

# Deltas: nur ohne Spieldateien aus dem Release
$buildArgs = @{ Version = $Version }
if ($FromRelease -or -not (Test-Path 'D:\Games\stta\base10\StarshipTroopers.exe') -or -not (Test-Path "$repo\work\v1.1\StarshipTroopers.exe")) {
    $zip = Join-Path $build 'sttafix-0.2.0.zip'
    Get-Pinned 'https://github.com/maluramichael/stta-community-patch/releases/download/v0.2.0/sttafix-0.2.0.zip' `
        '463EFF2B55F546DBF2B5055910731075CF50A6A8FA3073671F411D1762E01DD5' $zip
    $data = Join-Path $build 'release-data'
    if (Test-Path $data) { Remove-Item -Recurse -Force $data }
    Expand-Archive $zip $data
    $buildArgs.DataDir = Join-Path $data 'data'
}

& (Join-Path $PSScriptRoot 'build.ps1') @buildArgs
if ($LASTEXITCODE) { throw "tools/build.ps1 fehlgeschlagen ($LASTEXITCODE)" }
$setup = Join-Path $build "sttafix-setup-$Version.exe"
if (-not (Test-Path $setup)) { throw "Setup fehlt: $setup" }
Write-Host "Setup $Version`: $setup"
Write-Host "SHA256 $((Get-FileHash $setup -Algorithm SHA256).Hash.ToLower())"
