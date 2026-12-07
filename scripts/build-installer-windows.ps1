[CmdletBinding()]
param(
    [string]$Version = '0.0.0-dev',
    [string]$InnoCompiler = '',
    [string]$Output = '',
    [string]$FullPackage = '',
    [string]$LitePackage = '',
    [ValidateSet('All', 'Full', 'Lite')][string]$Variant = 'All'
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$native = Join-Path $repo 'build\native'
if (-not $Output) { $Output = Join-Path $native 'installers' }
if (-not $FullPackage) { $FullPackage = Join-Path $native 'package-full' }
if (-not $LitePackage) { $LitePackage = Join-Path $native 'package-lite' }
if (-not $InnoCompiler) {
    $candidates = @(
        (Join-Path ${env:ProgramFiles} 'Inno Setup 7\ISCC.exe'),
        (Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6\ISCC.exe')
    )
    $InnoCompiler = $candidates | Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
    if (-not $InnoCompiler) { $InnoCompiler = (Get-Command ISCC.exe -ErrorAction SilentlyContinue).Source }
}
if (-not $InnoCompiler -or -not (Test-Path -LiteralPath $InnoCompiler -PathType Leaf)) { throw 'Inno Setup compiler not found. Install Inno Setup 6 or 7, or pass -InnoCompiler.' }
if ($Version -notmatch '^\d+\.\d+\.\d+(?:[-.][0-9A-Za-z.-]+)?$') { throw 'Version must be a version such as 1.2.3 or 0.0.0-dev.' }
$probe = Join-Path $native 'windows-package-ui\retro-canvas-runtime-probe.exe'
if (-not (Test-Path -LiteralPath $probe -PathType Leaf)) { throw 'Runtime probe not found. Build the release package configuration first.' }
New-Item -ItemType Directory -Force -Path $Output | Out-Null
$variants = if ($Variant -eq 'All') { @('Full', 'Lite') } else { @($Variant) }
foreach ($variant in $variants) {
    $package = if ($variant -eq 'Full') { $FullPackage } else { $LitePackage }
    if (-not (Test-Path -LiteralPath (Join-Path $package 'retro-canvas-package.json') -PathType Leaf)) { throw "Package not found: $package" }
    $target = Join-Path $Output "RetroCanvas-$Version-$variant-x64.exe"
    if (Test-Path -LiteralPath $target) { throw "Installer already exists: $target" }
    & (Join-Path $PSScriptRoot 'test-windows-package.ps1') -PackageRoot $package
}
foreach ($variant in $variants) {
    $package = if ($variant -eq 'Full') { $FullPackage } else { $LitePackage }
    & $InnoCompiler "/DPackageDir=$package" "/DProbePath=$probe" "/DVariant=$variant" "/DAppVersion=$Version" "/O$Output" (Join-Path $repo 'command-center\windows\installer.iss')
    if ($LASTEXITCODE -ne 0) { throw "Inno Setup compilation failed for $variant ($LASTEXITCODE)." }
}
Write-Host "Installers created in $Output"
