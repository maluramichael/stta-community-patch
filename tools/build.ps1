# Baut dinput.dll, sttapatch.exe und sttasetup.exe (32 Bit, XP SP3), testet sie und schnürt das Paket
# build/sttafix-<version>.zip sowie das einzelne Setup build/sttafix-setup-<version>.exe.
#   pwsh tools/build.ps1 [-Version 0.1] [-Base10 <1.0-Installation>] [-Patch11 <Patch 1.1>] [-Nvidia <Nvidia-Patch>]
#   pwsh tools/build.ps1 -Version 0.3.0 -DataDir <Ordner mit *.dlt>   (ohne Spieldateien, so baut die CI)
# Ohne Spieldateien und ohne -DataDir entstehen nur die Binaries, kein Paket: Die Deltas brauchen die Originale.
# -DataDir nimmt fertige Deltas (tools/build-setup.ps1 lädt sie aus dem Release 0.2.0), patch_table.h muss passen. Voraussetzung: Visual Studio 2022 mit C++ (Win32), CMake, uv.
param(
    [string]$Version = 'dev',
    [string]$Base10 = '<Testordner>\base10',
    [string]$Patch11 = "$PSScriptRoot\..\work\v1.1",
    [string]$Nvidia = "$PSScriptRoot\..\work\nvidia",
    [string]$DataDir = '',
    # dgVoodoo2 2.87.6, Ordner MS\x86 aus dem Original-Zip (dege.fw.hu). Fehlt er, kommt das Setup ohne dgVoodoo.
    [string]$DgVoodoo = "$PSScriptRoot\..\work\dgvoodoo\zip\MS\x86"
)
$ErrorActionPreference = 'Stop'
$root = Resolve-Path "$PSScriptRoot\.."
$build = Join-Path $root 'build'
$pkg = Join-Path $build 'package'

function Invoke-Step([string]$what, [scriptblock]$cmd) {
    Write-Host "== $what"
    & $cmd
    if ($LASTEXITCODE -ne 0) { throw "$what fehlgeschlagen ($LASTEXITCODE)" }
}

$haveGame = (Test-Path "$Base10\StarshipTroopers.exe") -and (Test-Path "$Patch11\StarshipTroopers.exe") -and (Test-Path "$Nvidia\StarshipTroopers.exe")
if (Test-Path $pkg) { Remove-Item -Recurse -Force $pkg }
New-Item -ItemType Directory -Force "$pkg\data" | Out-Null
if ($DataDir) {
    if (-not (Get-ChildItem "$DataDir\*.dlt" -ErrorAction SilentlyContinue)) { throw "Keine Deltas in $DataDir" }
    Copy-Item "$DataDir\*.dlt" "$pkg\data"
    $haveGame = $true   # weiter wie mit Spieldateien: Setup mit Deltas, Paket
} elseif ($haveGame) {
    # schreibt auch src/patcher/patch_table.h (Hashes), deshalb vor dem Build
    Invoke-Step 'Deltas erzeugen' { uv run -q "$root\tools\make_patch.py" --base10 $Base10 --p11 $Patch11 --nv $Nvidia --out "$pkg\data" }
}
# Das Setup bettet die Deltas ein. Ohne Spieldateien nur dinput.dll: reicht nur für Installationen mit Nvidia-Patch.
$dataDir = if ($haveGame) { "$pkg\data" -replace '\\', '/' } else { '' }
$dgvDir = ''
if (Test-Path "$DgVoodoo\DDraw.dll") { $dgvDir = (Resolve-Path $DgVoodoo).Path -replace '\\', '/' } else { Write-Host "dgVoodoo fehlt ($DgVoodoo): Setup ohne dgVoodoo" }
Invoke-Step 'CMake konfigurieren' { cmake -S "$root\src" -B "$build\src" -G 'Visual Studio 17 2022' -A Win32 "-DSTTAFIX_VERSION=$Version" "-DSTTAFIX_DATA_DIR=$dataDir" "-DSTTAFIX_DGVOODOO_DIR=$dgvDir" }
Invoke-Step 'Bauen' { cmake --build "$build\src" --config Release }
Invoke-Step 'Tests' { ctest --test-dir "$build\src" -C Release --output-on-failure }
$dll = "$build\src\dinput-proxy\Release\dinput.dll"
$exe = "$build\src\patcher\Release\sttapatch.exe"
$setup = "$build\src\patcher\Release\sttasetup.exe"
Invoke-Step 'XP-Prüfung' { uv run -q "$root\tools\check_xp.py" $dll $exe $setup }

if (-not $haveGame) {
    Write-Host "Spieldateien fehlen ($Base10, $Patch11, $Nvidia): nur Binaries gebaut, kein Paket."
    exit 0
}
Copy-Item $setup "$pkg\sttafix-setup.exe"
Copy-Item $setup "$build\sttafix-setup-$Version.exe"
Copy-Item $exe $pkg
Copy-Item $dll "$pkg\data"
# Texte fürs Paket, Lizenz und NOTICE als .txt (Apache-2.0 verlangt beide bei jeder Weitergabe).
# Notepad unter XP: Umlaute nur sicher mit BOM, Zeilenenden CRLF
$texts = [ordered]@{
    'LIESMICH.txt' = "$root\dist\LIESMICH.txt"
    'README.txt'   = "$root\dist\README.txt"
    'LICENSE.txt'  = "$root\LICENSE"
    'NOTICE.txt'   = "$root\NOTICE"
}
foreach ($name in $texts.Keys) {
    $text = (Get-Content -Raw -Encoding utf8 $texts[$name]) -replace "`r?`n", "`r`n"
    [IO.File]::WriteAllText("$pkg\$name", $text, [Text.UTF8Encoding]::new($true))
}
$zip = Join-Path $build "sttafix-$Version.zip"
if (Test-Path $zip) { Remove-Item $zip }
Compress-Archive -Path "$pkg\*" -DestinationPath $zip
Write-Host "Paket: $zip ($([math]::Round((Get-Item $zip).Length / 1KB)) KB)"
Write-Host "Setup: $build\sttafix-setup-$Version.exe ($([math]::Round((Get-Item $setup).Length / 1KB)) KB)"
