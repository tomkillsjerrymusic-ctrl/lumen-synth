# Builds a release of Lumen: Release build, tests, zip in dist\, and an
# installer too when Inno Setup 6 is installed.
#
#   powershell -ExecutionPolicy Bypass -File scripts\package.ps1 [-SkipTests]

param([switch]$SkipTests)
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$match = Select-String -Path CMakeLists.txt -Pattern 'project\(Lumen VERSION ([0-9.]+)'
$version = $match.Matches[0].Groups[1].Value
Write-Host "Packaging Lumen $version"

cmake -B build -G "Visual Studio 17 2022" -A x64
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }
cmake --build build --config Release --parallel
if ($LASTEXITCODE -ne 0) { throw "Build failed" }

if (-not $SkipTests) {
    & "build\LumenRenderTest_artefacts\Release\LumenRenderTest.exe" | Select-String -Pattern 'FAIL|ALL PASSED|FAILURES'
    if ($LASTEXITCODE -ne 0) { throw "Tests failed - not packaging" }
}

$release = "build\Lumen_artefacts\Release"
$name = "Lumen-$version-win64"
$stage = "dist\$name"
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force $stage | Out-Null

Copy-Item -Recurse "$release\VST3\Lumen.vst3" "$stage\Lumen.vst3"
Copy-Item "$release\Standalone\Lumen.exe" "$stage\Lumen.exe"
Copy-Item README.md, LICENSE $stage

@"
Lumen $version (beta) - hybrid wavetable / additive / resynthesis synthesizer
=============================================================================

Install (manual):
  1. Copy the folder  Lumen.vst3  to  C:\Program Files\Common Files\VST3\
  2. Rescan plug-ins in your DAW (FL Studio: Options > Manage plugins > Find installed plugins).
  Lumen.exe is a standalone version that runs without a DAW.

User presets are saved in  %APPDATA%\Lumen\Presets

Lumen is free software under the GNU GPL v3 (see LICENSE). If you share this
build, you must also make the matching source code available to recipients.
"@ | Set-Content -Encoding utf8 "$stage\INSTALL.txt"

$zip = "dist\$name.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
Compress-Archive -Path "$stage\*" -DestinationPath $zip
Write-Host "Created $zip"

$iscc = @("${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe",
          "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
if ($iscc) {
    & $iscc "/DAppVersion=$version" "installer\Lumen.iss"
    if ($LASTEXITCODE -ne 0) { throw "Installer build failed" }
    Write-Host "Created dist\$name-setup.exe"
} else {
    Write-Host "Inno Setup 6 not found: skipped the .exe installer (zip only)."
}
