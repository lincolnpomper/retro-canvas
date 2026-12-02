[CmdletBinding()]
param(
    [switch]$Test,
    [switch]$SkipTests,
    [switch]$Package,
    [switch]$Clean,
    [switch]$CleanOnly,
    [ValidateRange(1, 64)][int]$Jobs = 4,
    [string]$UcrtBin = 'C:\msys64\ucrt64\bin'
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$originalPath = $env:PATH
if ($env:OS -ne 'Windows_NT') { throw 'Build on Windows with the x64 MSVC and MSYS2 UCRT64 toolchains.' }
if ($Test -and $SkipTests) { throw 'Use either -Test or -SkipTests, not both. Tests run by default.' }
if ($CleanOnly -and ($Test -or $SkipTests -or $Package)) { throw '-CleanOnly cannot be combined with build stages.' }
$runTests = -not $SkipTests
$UcrtBin = [IO.Path]::GetFullPath($UcrtBin).TrimEnd('\', '/')

if ($Clean -or $CleanOnly) {
    $buildRoot = Join-Path $repo 'build'
    $destination = Join-Path $buildRoot 'native'
    foreach ($path in @($buildRoot, $destination)) {
        if ((Test-Path -LiteralPath $path) -and ((Get-Item -LiteralPath $path -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw "Refusing to clean through a link: $path"
        }
    }
    if (Test-Path -LiteralPath $destination) {
        Write-Host "Removing $destination"
        Remove-Item -LiteralPath $destination -Recurse -Force
    }
    if ($CleanOnly) { Write-Host 'Clean complete.'; return }
}

function Invoke-Checked {
    param([string]$Program, [string[]]$Arguments)
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "Command failed ($LASTEXITCODE): $Program" }
}

try {
    if (-not (Test-Path -LiteralPath (Join-Path $UcrtBin 'g++.exe') -PathType Leaf)) {
        throw "MSYS2 UCRT64 compiler not found in '$UcrtBin'. Install the dependencies in command-center/windows/README.md or pass -UcrtBin."
    }
    $rsvg = Join-Path $UcrtBin 'rsvg-convert.exe'
    if (-not (Test-Path -LiteralPath $rsvg -PathType Leaf)) { throw "Artwork converter not found: $rsvg. Install the UCRT64 librsvg package." }
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path -LiteralPath $vswhere -PathType Leaf)) {
        throw 'Visual Studio Installer was not found. Install Visual Studio Build Tools with the C++ desktop workload.'
    }
    $vsInstall = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if ($LASTEXITCODE -ne 0 -or -not $vsInstall) { throw 'No Visual Studio installation with the C++ toolset was found.' }
    $vcvars = Join-Path ($vsInstall | Select-Object -First 1) 'VC\Auxiliary\Build\vcvars64.bat'
    if (-not (Test-Path -LiteralPath $vcvars -PathType Leaf)) { throw "MSVC environment setup not found: $vcvars" }

    if ($Package) {
        foreach ($variant in @('full', 'lite')) {
            $destination = Join-Path $repo ("build\native\package-" + $variant)
            if (Test-Path -LiteralPath $destination) { throw "Package destination already exists: $destination. Remove it or use package-windows.ps1 with a new destination." }
        }
    }
    Push-Location $repo
    try {
        Write-Host 'Building the core, CLI and panel with MSYS2 UCRT64...'
        $env:PATH = "$UcrtBin;$originalPath"
        Invoke-Checked 'cmake' @('-S', '.', '-B', 'build/native', '-G', 'Ninja', '-DBUILD_TESTING=ON', '-DCMAKE_BUILD_TYPE=Release')
        Invoke-Checked 'cmake' @('--build', 'build/native', '-j', "$Jobs")

        Write-Host 'Building the WinUI app with MSVC...'
        # Never let UCRT64 tools override the MSVC compiler or linker in this process.
        $env:PATH = (($originalPath -split ';') | Where-Object { $_ -and ($_ -ne $UcrtBin) -and ($_ -notmatch '(?i)[\\/]msys64[\\/](ucrt64|mingw64|clang64)[\\/]bin[\\/]?$') }) -join ';'
        $artworkOption = ' "-DRSVG_CONVERT:FILEPATH=' + $rsvg + '"'
        $uiCommand = 'call "' + $vcvars + '" >nul && cmake -S command-center/windows -B build/native/windows-ui -G Ninja -DBUILD_TESTING=ON' + $artworkOption + ' && cmake --build build/native/windows-ui -j ' + $Jobs
        if ($runTests) { $uiCommand += ' && ctest --test-dir build/native/windows-ui --output-on-failure' }
        if ($Package) {
            $uiCommand += ' && cmake -S command-center/windows -B build/native/windows-package-ui -G Ninja -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded' + $artworkOption + ' && cmake --build build/native/windows-package-ui -j ' + $Jobs
        }
        Invoke-Checked 'cmd.exe' @('/d', '/s', '/c', $uiCommand)
        if ($runTests) {
            $env:PATH = "$UcrtBin;$originalPath"
            Invoke-Checked 'ctest' @('--test-dir', 'build/native', '--output-on-failure', '-E', 'python|parity', '-j', "$Jobs")
        }
        if ($Package) {
            & (Join-Path $PSScriptRoot 'package-windows.ps1') -Variant Full -UcrtBin $UcrtBin
            & (Join-Path $PSScriptRoot 'package-windows.ps1') -Variant Lite -UcrtBin $UcrtBin
        }
        Write-Host 'Build complete: build/native/windows-ui/RetroCanvasCommandCenter.exe'
    } finally {
        Pop-Location
    }
} finally {
    $env:PATH = $originalPath
}
