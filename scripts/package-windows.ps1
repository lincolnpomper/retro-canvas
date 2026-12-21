[CmdletBinding()]
param(
    [ValidateSet('Full', 'Lite')][string]$Variant = 'Full',
    [string]$Output = '',
    [string]$RuntimeInstaller = '',
    [string]$TemplateRoot = '',
    [string]$UcrtBin = 'C:\msys64\ucrt64\bin'
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
if (-not $Output) { $Output = Join-Path $repo ("build\native\package-" + $Variant.ToLowerInvariant()) }
if (-not $TemplateRoot) { $TemplateRoot = $repo }
$Output = [IO.Path]::GetFullPath($Output)
$TemplateRoot = [IO.Path]::GetFullPath($TemplateRoot)
$native = Join-Path $repo 'build\native'
$ui = Join-Path $native 'windows-package-ui'
$objdump = Join-Path $UcrtBin 'objdump.exe'
if (Test-Path -LiteralPath $Output) { throw "Package destination already exists: $Output. Choose a new destination." }
if (-not (Test-Path -LiteralPath (Split-Path -Parent $Output) -PathType Container)) { throw 'Package destination parent must exist.' }
foreach ($path in @((Join-Path $ui 'RetroCanvasCommandCenter.exe'), (Join-Path $ui 'workspace-content-id.exe'), (Join-Path $native 'retro-canvas-cli.exe'), (Join-Path $native 'retro-canvas.exe'), $objdump)) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Required build file not found: $path. Run scripts/build-windows.ps1 -Package first." }
}
$uiImports = & $objdump -p (Join-Path $ui 'RetroCanvasCommandCenter.exe')
if ($LASTEXITCODE -ne 0 -or ($uiImports -match 'DLL Name:\s*(MSVCP\d+.*|VCRUNTIME\d+.*|ucrtbased)\.dll')) {
    throw 'The WinUI executable depends on the MSVC runtime. Build the static release package configuration first.'
}
Push-Location $repo
try {
    $tracked = @(git -c core.quotepath=false ls-files -- profile workshop/sample-data)
    if ($LASTEXITCODE -ne 0 -or $tracked.Count -eq 0) { throw 'Cannot enumerate workspace template files from Git.' }
    foreach ($relative in $tracked) {
        if ($relative.StartsWith('"') -or $relative.Contains('..')) { throw "Unsupported tracked path: $relative" }
        $source = Join-Path $TemplateRoot $relative
        if (-not (Test-Path -LiteralPath $source -PathType Leaf)) { throw "Tracked workspace file is missing: $relative" }
        if ((Get-Item -LiteralPath $source -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Workspace template contains a link: $relative" }
    }
    New-Item -ItemType Directory -Path $Output | Out-Null
    $bin = Join-Path $Output 'bin'
    New-Item -ItemType Directory -Path $bin,(Join-Path $Output 'Workspace'),(Join-Path $Output 'command-center\localization') | Out-Null
    foreach ($relative in $tracked) {
        $targetRelative = if ($relative.StartsWith('workshop/')) { $relative.Substring('workshop/'.Length) } else { $relative }
        $target = Join-Path (Join-Path $Output 'Workspace') $targetRelative
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $target) | Out-Null
        Copy-Item -LiteralPath (Join-Path $TemplateRoot $relative) -Destination $target
    }
    $contentId = & (Join-Path $ui 'workspace-content-id.exe') (Join-Path $Output 'Workspace')
    if ($LASTEXITCODE -ne 0 -or $contentId -notmatch '^[0-9a-f]{64}$') { throw 'Cannot calculate the workspace content identifier.' }
    [IO.File]::WriteAllText((Join-Path $Output 'WorkspaceContentID.txt'), $contentId + "`n", [Text.UTF8Encoding]::new($false))
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $templateStage = Join-Path $Output 'Workspace'
    [IO.Compression.ZipFile]::CreateFromDirectory($templateStage, (Join-Path $Output 'workspace-template.zip'))
    Remove-Item -LiteralPath $templateStage -Recurse -Force
    Copy-Item -LiteralPath (Join-Path $ui 'RetroCanvasCommandCenter.exe') -Destination $Output
    foreach ($name in @('Microsoft.Windows.ApplicationModel.Background.UniversalBGTask.dll','Microsoft.WindowsAppRuntime.Bootstrap.dll','WebView2Loader.dll')) {
        Copy-Item -LiteralPath (Join-Path $ui $name) -Destination $Output
    }
    Copy-Item -LiteralPath (Join-Path $ui 'artwork') -Destination $Output -Recurse
    Copy-Item -LiteralPath (Join-Path $repo 'command-center\localization\en.json') -Destination (Join-Path $Output 'command-center\localization\en.json')
    Copy-Item -LiteralPath (Join-Path $native 'retro-canvas-cli.exe'),(Join-Path $native 'retro-canvas.exe') -Destination $bin
    $consoleBinaries = @('retro-canvas', 'retro-canvas-console-launcher', 'retro-canvas-console-installer')
    $consoleBuild = Join-Path $repo 'build\rocknix'
    $availableConsoleBinaries = @($consoleBinaries | Where-Object { Test-Path -LiteralPath (Join-Path $consoleBuild $_) -PathType Leaf })
    if ($availableConsoleBinaries.Count -ne 0 -and $availableConsoleBinaries.Count -ne $consoleBinaries.Count) { throw 'The ROCKNIX build is incomplete. Build all console executables before packaging.' }
    if ($availableConsoleBinaries.Count -eq $consoleBinaries.Count) {
        $consoleDestination = Join-Path $Output 'console'
        New-Item -ItemType Directory -Path $consoleDestination | Out-Null
        foreach ($name in $consoleBinaries) { Copy-Item -LiteralPath (Join-Path $consoleBuild $name) -Destination $consoleDestination }
        Copy-Item -LiteralPath (Join-Path $repo 'scripts\rocknix\retro-canvas-launch.sh') -Destination $consoleDestination
        Copy-Item -LiteralPath (Join-Path $repo 'scripts\stock\retro-canvas-launch.sh') -Destination (Join-Path $consoleDestination 'stock-retro-canvas-launch.sh')
        Copy-Item -LiteralPath (Join-Path $repo 'scripts\stock\manage-integration.sh') -Destination (Join-Path $consoleDestination 'stock-manage-integration.sh')
    }
    # Follow PE imports for the UCRT binaries. SDL2-compat loads SDL3 dynamically.
    $pending = [Collections.Generic.Queue[string]]::new()
    $seen = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    foreach ($path in @((Join-Path $bin 'retro-canvas-cli.exe'),(Join-Path $bin 'retro-canvas.exe'),(Join-Path $UcrtBin 'SDL3.dll'))) { $pending.Enqueue($path) }
    while ($pending.Count -gt 0) {
        $binary = $pending.Dequeue()
        if (-not (Test-Path -LiteralPath $binary -PathType Leaf)) { throw "Required runtime library not found: $binary" }
        if ($binary.StartsWith($UcrtBin, [StringComparison]::OrdinalIgnoreCase)) {
            $name = Split-Path -Leaf $binary
            if (-not $seen.Add($name)) { continue }
            Copy-Item -LiteralPath $binary -Destination $bin
        }
        $imports = & $objdump -p $binary
        if ($LASTEXITCODE -ne 0) { throw "Could not inspect dependencies of $binary" }
        foreach ($line in $imports) {
            if ($line -notmatch 'DLL Name:\s*(\S+)') { continue }
            $name = $Matches[1]
            $local = Join-Path $UcrtBin $name
            if (Test-Path -LiteralPath $local -PathType Leaf) { $pending.Enqueue($local) }
            elseif ($name -notmatch '^(?i:api-ms-|ext-ms-)' -and -not (Test-Path -LiteralPath (Join-Path $env:SystemRoot "System32\$name") -PathType Leaf)) {
                throw "Cannot find dependency '$name' required by $binary"
            }
        }
    }
    if ($Variant -eq 'Full') {
        $expected = '1DAF6A5537C0E4785DF85964E42299404E9F7744491C3B84B24B65FB94E49ACF'
        if (-not $RuntimeInstaller) {
            $cache = Join-Path $native 'runtime-downloads'
            New-Item -ItemType Directory -Force -Path $cache | Out-Null
            $RuntimeInstaller = Join-Path $cache 'WindowsAppRuntimeInstall-1.8.260317003-x64.exe'
            if (-not (Test-Path -LiteralPath $RuntimeInstaller -PathType Leaf)) {
                $temporary = $RuntimeInstaller + '.download'
                if (Test-Path -LiteralPath $temporary) { throw "Incomplete download exists: $temporary" }
                Invoke-WebRequest -Uri 'https://aka.ms/windowsappsdk/1.8/1.8.260317003/windowsappruntimeinstall-x64.exe' -OutFile $temporary
                if ((Get-FileHash -Algorithm SHA256 -LiteralPath $temporary).Hash -ne $expected) { throw 'Windows App SDK runtime download hash did not match.' }
                Move-Item -LiteralPath $temporary -Destination $RuntimeInstaller
            }
        }
        if ((Get-FileHash -Algorithm SHA256 -LiteralPath $RuntimeInstaller).Hash -ne $expected) { throw 'Windows App SDK runtime installer hash did not match the required version.' }
        $signature = Get-AuthenticodeSignature -LiteralPath $RuntimeInstaller
        if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'CN=Microsoft Corporation') { throw 'Windows App SDK runtime installer signature is invalid.' }
        $dependencies = Join-Path $Output 'dependencies'; New-Item -ItemType Directory -Path $dependencies | Out-Null
        Copy-Item -LiteralPath $RuntimeInstaller -Destination (Join-Path $dependencies 'WindowsAppRuntimeInstall-x64.exe')
    }
    $readme = if ($Variant -eq 'Full') {
        "Development package; not an installer or release. The dependencies folder contains the official Windows App SDK 1.8.6 runtime installer. Install that runtime before starting the app. Do not distribute this preview as a final installer."
    } else {
        "Development package; not an installer or release. It requires a compatible shared Windows App SDK 1.8 runtime to be installed already. If the app reports that it is missing, use the full package."
    }
    [IO.File]::WriteAllText((Join-Path $Output 'README.txt'), $readme + "`r`n", [Text.UTF8Encoding]::new($false))
    [IO.File]::WriteAllText((Join-Path $Output 'retro-canvas-package.json'), (@{version=1; windows_app_sdk="framework-dependent"; variant=$Variant; runtime_version="1.8.260317003"} | ConvertTo-Json -Compress), [Text.UTF8Encoding]::new($false))
    & (Join-Path $PSScriptRoot 'test-windows-package.ps1') -PackageRoot $Output
    Write-Host "$Variant development package created: $Output"
    Write-Host 'Requires the shared Windows App SDK runtime; this folder is not an installer or release build.'
} finally { Pop-Location }
