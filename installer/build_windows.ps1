# CELLAL - build x64 + x86, run the tests, load both plugins in a host test, build the installer.
# Usage (PowerShell, from the project folder):  .\installer\build_windows.ps1
# Needs: Visual Studio 2022 (C++ desktop workload) and CMake; Inno Setup 6 for the installer.
param(
    [ValidateSet("All", "x64", "x86")]
    [string]$Arch = "All",
    [ValidateSet("Release", "Debug")]
    [string]$Config = "Release"
)

# "Continue": the compilers write progress on stderr, which Windows PowerShell 5 would otherwise turn
# into a fatal error. Every step is checked with $LASTEXITCODE instead.
$ErrorActionPreference = "Continue"
$Root = Split-Path -Parent $PSScriptRoot

# CMake / CTest: on the PATH, or the copy that comes with Visual Studio 2022 (Build Tools included)
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    $candidates = @()
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $candidates += & $vswhere -all -products * -property installationPath
    }
    $candidates += @(
        "${env:ProgramFiles(x86)}\Microsoft Visual Studio\2022\BuildTools",
        "$env:ProgramFiles\Microsoft Visual Studio\2022\Community",
        "$env:ProgramFiles\Microsoft Visual Studio\2022\Professional",
        "$env:ProgramFiles\Microsoft Visual Studio\2022\BuildTools")
    foreach ($vs in $candidates) {
        $bin = Join-Path $vs "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin"
        if (Test-Path (Join-Path $bin "cmake.exe")) { $env:Path = "$bin;$env:Path"; break }
    }
    if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) { throw "CMake not found (install Visual Studio 2022 with C++ or CMake)" }
}
Write-Host ("CMake: " + (Get-Command cmake).Source)

function Build-Target([string]$Preset, [string]$Folder) {
    Write-Host "`n=== [CELLAL] Configuring $Preset ===" -ForegroundColor Cyan
    cmake --preset $Preset
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed for $Preset" }

    Write-Host "`n=== [CELLAL] Building $Preset ===" -ForegroundColor Cyan
    cmake --build --preset $Preset --parallel
    if ($LASTEXITCODE -ne 0) { throw "CMake build failed for $Preset" }

    Write-Host "`n=== [CELLAL] DSP tests ($Preset) ===" -ForegroundColor Cyan
    ctest --preset $Preset --output-on-failure
    if ($LASTEXITCODE -ne 0) { throw "Unit tests failed for $Preset" }

    Write-Host "`n=== [CELLAL] Loading the $Folder plugin like a DAW ===" -ForegroundColor Cyan
    $plugin = Join-Path $Root "dist\plugins\$Folder\CELLAL.vst3"
    if (-not (Test-Path $plugin)) { throw "Single-file plugin not found: $plugin" }
    $bytes = [System.IO.File]::ReadAllBytes($plugin)
    $pe = [BitConverter]::ToInt32($bytes, 0x3C)
    $machine = '{0:X}' -f [BitConverter]::ToUInt16($bytes, $pe + 4)
    Write-Host "Machine type: $machine (8664 = 64 bits, 14C = 32 bits)"
    $host_ = Get-ChildItem -Recurse -File -Path (Join-Path $Root "build\$Folder") -Filter "CellalHostTest.exe" | Select-Object -First 1
    if ($host_) {
        & $host_.FullName $plugin --no-editor
        if ($LASTEXITCODE -ne 0) { throw "Host test failed for $Folder" }
    }
}

Push-Location $Root
try {
    if ($Arch -eq "All" -or $Arch -eq "x64") { Build-Target ("win-x64-" + $Config.ToLower()) "x64" }
    if ($Arch -eq "All" -or $Arch -eq "x86") { Build-Target ("win-x86-" + $Config.ToLower()) "x86" }

    $iscc = Get-Command iscc.exe -ErrorAction SilentlyContinue
    if (-not $iscc) {
        foreach ($p in @("${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe", "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe")) {
            if (Test-Path $p) { $iscc = Get-Item $p; break }
        }
    }
    if ($iscc -and $Arch -eq "All") {
        $path = if ($iscc.Source) { $iscc.Source } else { $iscc.FullName }
        & $path "$Root\installer\cellal.iss"
        if ($LASTEXITCODE -ne 0) { throw "Inno Setup failed" }
        Write-Host "`nInstaller: dist\CELLAL-1.0.1-Windows-Setup.exe" -ForegroundColor Green
    } else {
        Write-Host "`n[INFO] Inno Setup (ISCC.exe) not found or single architecture: installer not built." -ForegroundColor Yellow
    }
}
finally {
    Pop-Location
}
