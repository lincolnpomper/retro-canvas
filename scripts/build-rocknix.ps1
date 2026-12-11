[CmdletBinding()]
param(
    [string]$Image = $env:ROCKNIX_BUILD_IMAGE,
    [ValidateRange(1, 64)][int]$Jobs = 2,
    [string]$Output = '',
    [switch]$Wsl,
    [switch]$WithCli,
    [switch]$NoCache,
    [string]$WslDistribution = 'Ubuntu'
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$cmake = Get-Command cmake -ErrorAction SilentlyContinue
if ($cmake) {
    & $cmake.Source -P (Join-Path $PSScriptRoot 'format-cpp.cmake')
    if ($LASTEXITCODE -ne 0) { Write-Warning 'C++ formatting check could not run.' }
    foreach ($language in @('Swift', 'Lua')) {
        & $cmake.Source "-DFORMAT_LANGUAGE=$language" -P (Join-Path $PSScriptRoot 'format-language.cmake')
        if ($LASTEXITCODE -ne 0) { Write-Warning "$language formatting check could not run." }
    }
} else {
    Write-Warning 'C++ formatting check skipped (CMake is not installed on the host).'
}
$customImage = -not [string]::IsNullOrWhiteSpace($Image)
if (-not $customImage) { $Image = 'retro-canvas-build:lua54-ubuntu24.04' }
if (-not $Output) { $Output = Join-Path $repo 'build\rocknix' }
$Output = [IO.Path]::GetFullPath($Output)
$prefix = @()
if ($Wsl) {
    $dockerPath = (Get-Command wsl.exe -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
    $prefix = @('-d', $WslDistribution, '-u', 'root', '--exec', 'docker')
} else {
    $docker = Get-Command docker -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    $dockerPath = if ($docker) { $docker.Source } else { Join-Path $env:LOCALAPPDATA 'Programs\RetroCanvasDockerCLI-29.10.1\bin\docker.exe' }
}
if (-not (Test-Path -LiteralPath $dockerPath -PathType Leaf)) { throw 'Docker CLI was not found. Install the Docker CLI and configure a Linux container engine.' }

function Invoke-Docker {
    param([string[]]$Arguments)
    & $dockerPath @prefix @Arguments
    if ($LASTEXITCODE -ne 0) { throw "Docker command failed ($LASTEXITCODE): docker $($Arguments[0])" }
}

function Convert-LocalPath {
    param([string]$Path)
    if (-not $Wsl) { return $Path }
    $converted = & $dockerPath -d $WslDistribution -u root --exec wslpath -a $Path
    if ($LASTEXITCODE -ne 0 -or -not $converted) { throw "Cannot translate path for WSL: $Path" }
    return $converted.Trim()
}

try { $serverOS = & $dockerPath @prefix info --format '{{.OSType}}' 2>$null }
catch { throw "Could not check the Linux container engine: $_" }
if ($LASTEXITCODE -ne 0 -or $serverOS -ne 'linux') {
    throw 'Docker CLI cannot reach a Linux container engine. Configure and start a local or remote Linux Docker Engine.'
}

$imageFound = $false
try {
    & $dockerPath @prefix image inspect $Image *> $null
    $imageFound = $LASTEXITCODE -eq 0
} catch { $imageFound = $false }
if (-not $imageFound) {
    if ($customImage) { throw "Docker build image not found: $Image" }
    Write-Host 'Building the Linux ARM64 build image (the first run requires internet access)...'
    Invoke-Docker -Arguments @('build', '--platform', 'linux/arm64', '-t', $Image, (Convert-LocalPath (Join-Path $repo 'tools\rocknix')))
}

$cacheArguments = @()
if (-not $NoCache) {
    $imageId = & $dockerPath @prefix image inspect $Image --format '{{.Id}}'
    if ($LASTEXITCODE -ne 0) { throw 'Could not identify the build image.' }
    $sha = [Security.Cryptography.SHA256]::Create()
    try {
        $key = [BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes("$repo`n$imageId"))).Replace('-', '').Substring(0, 24).ToLowerInvariant()
    } finally { $sha.Dispose() }
    $volume = "retro-canvas-rocknix-$key"
    Invoke-Docker -Arguments @('volume', 'create', $volume)
    $cacheArguments = @('--mount', "type=volume,source=$volume,target=/companion-build")
    Write-Host "Incremental build cache: $volume"
}

$staging = Join-Path ([IO.Path]::GetTempPath()) ('retro-canvas-rocknix-' + [guid]::NewGuid().ToString('N'))
$container = $null
try {
    New-Item -ItemType Directory -Path $staging | Out-Null
    Copy-Item -LiteralPath (Join-Path $repo 'CMakeLists.txt') -Destination $staging
    Copy-Item -LiteralPath (Join-Path $repo 'src'),(Join-Path $repo 'third_party') -Destination $staging -Recurse
    $artifacts = @('retro-canvas', 'retro-canvas-console-installer', 'retro-canvas-console-launcher')
    if ($WithCli) { $artifacts += 'retro-canvas-cli' }
    $buildCommand = 'set -eu; mkdir -p /companion-build; command -v flock >/dev/null || { echo "Build image requires flock (util-linux)." >&2; exit 1; }; exec 9>/companion-build/.retro-canvas.lock; flock -n 9 || { echo "Build cache is busy; retry later or use -NoCache." >&2; exit 1; }; cmake -S /companion-source -B /companion-build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DLUA_LIBRARY=/usr/lib/aarch64-linux-gnu/liblua5.4.a; cmake --build /companion-build --target ' + ($artifacts -join ' ') + ' -j ' + $Jobs
    $buildCommand += '; mkdir /companion-result; for artifact in ' + ($artifacts -join ' ') + '; do cp "/companion-build/$artifact" /companion-result/; done'
    $container = & $dockerPath @prefix create --platform linux/arm64 --network none --cpus $Jobs @cacheArguments --entrypoint sh $Image -c $buildCommand
    if ($LASTEXITCODE -ne 0 -or -not $container) { throw 'Could not create the Linux ARM64 build container.' }
    $container = ($container | Select-Object -Last 1).Trim()
    Invoke-Docker -Arguments @('cp', (Convert-LocalPath $staging), "${container}:/companion-source")
    Invoke-Docker -Arguments @('start', '-a', $container)
    $exitCode = & $dockerPath @prefix inspect $container --format '{{.State.ExitCode}}'
    if ($LASTEXITCODE -ne 0 -or $exitCode -ne '0') { throw "Linux ARM64 build failed (exit $exitCode)." }
    $result = Join-Path $staging 'result'
    New-Item -ItemType Directory -Path $result | Out-Null
    foreach ($artifact in $artifacts) { Invoke-Docker -Arguments @('cp', "${container}:/companion-result/$artifact", (Convert-LocalPath (Join-Path $result $artifact))) }
    New-Item -ItemType Directory -Force -Path $Output | Out-Null
    foreach ($artifact in $artifacts) { Copy-Item -LiteralPath (Join-Path $result $artifact) -Destination (Join-Path $Output $artifact) -Force }
    Write-Host "Linux ARM64 binaries created in $Output"
} finally {
    if ($container) { & $dockerPath @prefix rm -f $container *> $null }
    if (Test-Path -LiteralPath $staging) { Remove-Item -LiteralPath $staging -Recurse -Force }
}
