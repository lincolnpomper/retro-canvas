[CmdletBinding()]
param(
    [switch]$Test,
    [switch]$SkipTests,
    [switch]$Package,
    [switch]$Installer,
    [ValidateSet('All', 'Full', 'Lite')][string]$PackageVariant = 'All',
    [string]$Version = '0.0.0-dev',
    [string]$InnoCompiler = '',
    [switch]$Clean,
    [switch]$CleanOnly,
    [ValidateRange(1, 64)][int]$Jobs = 4,
    [string]$UcrtBin = 'C:\msys64\ucrt64\bin'
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$originalPath = $env:PATH
$originalCodePage = $null
if ($env:OS -ne 'Windows_NT') { throw 'Build on Windows with the x64 MSVC and MSYS2 UCRT64 toolchains.' }
if ($Test -and $SkipTests) { throw 'Use either -Test or -SkipTests, not both. Tests run by default.' }
if ($CleanOnly -and ($Test -or $SkipTests -or $Package -or $Installer)) { throw '-CleanOnly cannot be combined with build stages.' }
if (-not $Installer -and ($PSBoundParameters.ContainsKey('Version') -or $PSBoundParameters.ContainsKey('InnoCompiler'))) { throw '-Version and -InnoCompiler require -Installer.' }
if ($Installer) {
    if ($Version -notmatch '^\d+\.\d+\.\d+(?:[-.][0-9A-Za-z.-]+)?$') { throw 'Version must be a version such as 1.2.3 or 0.0.0-dev.' }
    if (-not $InnoCompiler) {
        $candidates = @(
            (Join-Path ${env:ProgramFiles} 'Inno Setup 7\ISCC.exe'),
            (Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6\ISCC.exe')
        )
        $InnoCompiler = $candidates | Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
        if (-not $InnoCompiler) { $InnoCompiler = (Get-Command ISCC.exe -ErrorAction SilentlyContinue).Source }
    }
    if (-not $InnoCompiler -or -not (Test-Path -LiteralPath $InnoCompiler -PathType Leaf)) { throw 'Inno Setup compiler not found. Install Inno Setup 6 or 7, or pass -InnoCompiler.' }
    if (-not $Clean) {
        $installerVariants = if ($PackageVariant -eq 'All') { @('Full', 'Lite') } else { @($PackageVariant) }
        foreach ($variant in $installerVariants) {
            $target = Join-Path $repo "build\native\installers\RetroCanvas-$Version-$variant-x64.exe"
            if (Test-Path -LiteralPath $target) { throw "Installer already exists: $target" }
        }
    }
    $Package = $true
}
if (-not $Package -and $PSBoundParameters.ContainsKey('PackageVariant')) { throw '-PackageVariant requires -Package or -Installer.' }
$packageVariants = if ($PackageVariant -eq 'All') { @('Full', 'Lite') } else { @($PackageVariant) }
$runTests = -not $SkipTests
$buildTesting = if ($runTests) { 'ON' } else { 'OFF' }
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
        throw "MSYS2 UCRT64 compiler not found in '$UcrtBin'. Install the dependencies in docs/WINDOWS.md or pass -UcrtBin."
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
        foreach ($variant in $packageVariants) {
            $destination = Join-Path $repo ("build\native\package-" + $variant.ToLowerInvariant())
            if (Test-Path -LiteralPath $destination) { throw "Package destination already exists: $destination. Remove it or use package-windows.ps1 with a new destination." }
        }
    }
    Push-Location $repo
    try {
        & (Join-Path $PSScriptRoot 'check-localization.ps1')
        Write-Host 'Building the core, CLI and panel with MSYS2 UCRT64...'
        $env:PATH = "$UcrtBin;$originalPath"
        Invoke-Checked 'cmake' @('-S', '.', '-B', 'build/native', '-G', 'Ninja', "-DBUILD_TESTING=$buildTesting", '-DCMAKE_BUILD_TYPE=Release')
        Invoke-Checked 'cmake' @('--build', 'build/native', '-j', "$Jobs")

        Write-Host 'Building the WinUI app with MSVC...'
        # Never let UCRT64 tools override the MSVC compiler or linker in this process.
        $env:PATH = (($originalPath -split ';') | Where-Object { $_ -and ($_ -ne $UcrtBin) -and ($_ -notmatch '(?i)[\\/]msys64[\\/](ucrt64|mingw64|clang64)[\\/]bin[\\/]?$') }) -join ';'
        $artworkOption = ' "-DRSVG_CONVERT:FILEPATH=' + $rsvg + '"'
        $uiVersion = if ($Installer) { $Version } else { '0.2.0' }
        $versionOption = ' "-DRETRO_CANVAS_VERSION=' + $uiVersion + '"'
        # Ninja must read MSVC's localized /showIncludes output in the same
        # encoding as CMake's dependency prefix. Otherwise header dependencies
        # can be lost and incremental builds may link incompatible objects.
        $codePageOutput = & chcp.com
        if ($codePageOutput -match '(\d+)') { $originalCodePage = $Matches[1] }
        if (-not $originalCodePage) { throw 'Could not determine the current console code page.' }
        $uiCommand = 'chcp 65001 >nul && call "' + $vcvars + '" >nul && cmake -S command-center/windows -B build/native/windows-ui -G Ninja -DRETRO_CANVAS_CHECK_FORMAT=OFF -DBUILD_TESTING=' + $buildTesting + $artworkOption + $versionOption + ' && cmake --build build/native/windows-ui -j ' + $Jobs
        if ($runTests) { $uiCommand += ' && ctest --test-dir build/native/windows-ui --output-on-failure' }
        if ($Package) {
            $uiCommand += ' && cmake -S command-center/windows -B build/native/windows-package-ui -G Ninja -DRETRO_CANVAS_CHECK_FORMAT=OFF -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded' + $artworkOption + $versionOption + ' && cmake --build build/native/windows-package-ui -j ' + $Jobs
        }
        Invoke-Checked 'cmd.exe' @('/d', '/s', '/c', $uiCommand)
        if ($runTests) {
            $env:PATH = "$UcrtBin;$originalPath"
            Invoke-Checked 'ctest' @('--test-dir', 'build/native', '--output-on-failure', '-E', 'python|parity', '-j', "$Jobs")
        }
        if ($Package) {
            foreach ($variant in $packageVariants) {
                & (Join-Path $PSScriptRoot 'package-windows.ps1') -Variant $variant -UcrtBin $UcrtBin
            }
        }
        if ($Installer) {
            & (Join-Path $PSScriptRoot 'build-installer-windows.ps1') -Version $Version -InnoCompiler $InnoCompiler -Variant $PackageVariant
        }
        Write-Host 'Build complete: build/native/windows-ui/RetroCanvasCommandCenter.exe'
    } finally {
        Pop-Location
    }
} finally {
    $env:PATH = $originalPath
    if ($originalCodePage) { & chcp.com $originalCodePage | Out-Null }
}
