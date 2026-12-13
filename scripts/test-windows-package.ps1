[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$PackageRoot
)

$ErrorActionPreference = 'Stop'
if ($env:OS -ne 'Windows_NT') { throw 'Run package validation on Windows.' }
$PackageRoot = (Resolve-Path -LiteralPath $PackageRoot -ErrorAction Stop).Path
$workspace = Join-Path ([IO.Path]::GetTempPath()) ('retro-canvas-package-test-' + [guid]::NewGuid().ToString('N'))
$cli = Join-Path $PackageRoot 'bin\retro-canvas-cli.exe'
$panel = Join-Path $PackageRoot 'bin\retro-canvas.exe'

function Invoke-PackageTool {
    param([string]$Program, [string[]]$Arguments)
    $result = & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "Packaged tool failed ($LASTEXITCODE): $Program $($Arguments -join ' ')" }
    return $result
}

try {
foreach ($relative in @(
    'RetroCanvasCommandCenter.exe',
    'Microsoft.Windows.ApplicationModel.Background.UniversalBGTask.dll',
    'Microsoft.WindowsAppRuntime.Bootstrap.dll', 'WebView2Loader.dll',
    'bin\retro-canvas-cli.exe', 'bin\retro-canvas.exe', 'bin\SDL3.dll',
    'workspace-template.zip', 'WorkspaceContentID.txt', 'command-center\localization\en.json',
    'retro-canvas-package.json'
)) {
    if (-not (Test-Path -LiteralPath (Join-Path $PackageRoot $relative) -PathType Leaf)) {
        throw "Package file is missing: $relative"
    }
}
if (Test-Path -LiteralPath (Join-Path $PackageRoot 'console') -PathType Container) {
    foreach ($name in @('retro-canvas', 'retro-canvas-console-launcher', 'retro-canvas-console-installer', 'retro-canvas-launch.sh')) {
        if (-not (Test-Path -LiteralPath (Join-Path $PackageRoot "console\$name") -PathType Leaf)) {
            throw "Package console file is missing: $name"
        }
    }
}
Expand-Archive -LiteralPath (Join-Path $PackageRoot 'workspace-template.zip') -DestinationPath $workspace
if (-not (Test-Path -LiteralPath (Join-Path $workspace 'profile\index.json') -PathType Leaf)) { throw 'Package workspace template is invalid.' }
$contentId = (Get-Content -LiteralPath (Join-Path $PackageRoot 'WorkspaceContentID.txt') -Raw -Encoding UTF8).Trim()
if ($contentId -cnotmatch '^[0-9a-f]{64}$') { throw 'Invalid workspace content identifier.' }
$manifest = Get-Content -LiteralPath (Join-Path $PackageRoot 'retro-canvas-package.json') -Raw -Encoding UTF8 | ConvertFrom-Json
if ($manifest.version -ne 1 -or $manifest.variant -notin @('Full', 'Lite')) { throw 'Invalid package manifest.' }
if ($manifest.variant -eq 'Full' -and -not (Test-Path -LiteralPath (Join-Path $PackageRoot 'dependencies\WindowsAppRuntimeInstall-x64.exe') -PathType Leaf)) {
    throw 'Full package runtime installer is missing.'
}
$strings = Get-Content -LiteralPath (Join-Path $PackageRoot 'command-center\localization\en.json') -Raw -Encoding UTF8 | ConvertFrom-Json
foreach ($key in @('sessions.error.active', 'runtime.windows.core_missing', 'windows.bootstrap.runtime_missing',
    'windows.settings.description', 'windows.sessions.confirm_move', 'windows.workspace.update_prompt',
    'windows.file_filter.rom', 'windows.errors.workspace_must_be_an_absolute_path')) {
    if (-not $strings.$key) { throw "Package localization catalog is missing: $key" }
}
$profiles = (Get-Content -LiteralPath (Join-Path $workspace 'profile\index.json') -Raw -Encoding UTF8 | ConvertFrom-Json).profiles
$games = @($profiles.PSObject.Properties)
if ($games.Count -eq 0) { throw 'Package contains no game profiles.' }
if (@(Get-ChildItem -LiteralPath (Join-Path $PackageRoot 'artwork') -Filter '*.png' -File).Count -eq 0) { throw 'Package artwork is missing.' }

$originalPath = $env:PATH
Push-Location $workspace
try {
    # Do not let a developer's MSYS2 installation mask missing packaged DLLs.
    $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
    $listed = (Invoke-PackageTool $cli @('--workspace', $workspace, 'list', '--json')) -join "`n" | ConvertFrom-Json
    if (@($listed.PSObject.Properties).Count -ne $games.Count) { throw 'Packaged CLI returned an incorrect game list.' }
    foreach ($game in $games) {
        if ($listed.PSObject.Properties[$game.Name].Value -ne $game.Value) { throw "Packaged game list mismatch: $($game.Name)" }
    }
    $validation = (Invoke-PackageTool $cli @('--workspace', $workspace, 'validate', '--json')) -join "`n" | ConvertFrom-Json
    if ($validation.ok -ne $true -or @($validation.layouts).Count -ne $games.Count) { throw 'Packaged layouts failed validation.' }
    foreach ($game in $games) {
        $preview = (Invoke-PackageTool $cli @('--workspace', $workspace, 'preview', $game.Name, '--json')) -join "`n" | ConvertFrom-Json
        if ($preview.version -ne 1 -or $preview.profile -ne $game.Name -or $preview.canvas.width -ne 320 -or $preview.canvas.height -ne 240) {
            throw "Invalid packaged preview: $($game.Name)"
        }
        Invoke-PackageTool $panel @('--workshop', $game.Name, '--headless', '--samples', '1') | Out-Null
        Invoke-PackageTool $cli @('--workspace', $workspace, 'workshop', $game.Name, '--headless', '--seconds', '1') | Out-Null
        Write-Host "$($game.Name): packaged validation, preview and Workshop OK"
    }
} finally {
    $env:PATH = $originalPath
    Pop-Location
}
} finally {
    if (Test-Path -LiteralPath $workspace) { Remove-Item -LiteralPath $workspace -Recurse -Force }
}
