[CmdletBinding()]
param(
    [string]$CatalogPath = '',
    [string]$SourceRoot = ''
)

# This check is advisory: keys can be built dynamically or returned by the CLI.
# Compare against literals in production sources, not tests, generated files or builds.
$ErrorActionPreference = 'Stop'
try {
    if (-not $SourceRoot) { $SourceRoot = Split-Path -Parent $PSScriptRoot }
    if (-not $CatalogPath) { $CatalogPath = Join-Path $SourceRoot 'command-center/localization/en.json' }
    $catalogText = [IO.File]::ReadAllText((Resolve-Path -LiteralPath $CatalogPath), [Text.Encoding]::UTF8)
    # Tokenize JSON strings and punctuation so duplicate object keys are found
    # before ConvertFrom-Json has a chance to discard or reject them.
    $tokens = [regex]::Matches($catalogText, '"(?:\\.|[^"\\])*"|[{}\[\]:,]')
    $keys = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $duplicates = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $depth = 0
    for ($i = 0; $i -lt $tokens.Count; $i++) {
        $token = $tokens[$i].Value
        if ($token -eq '{' -or $token -eq '[') { $depth++; continue }
        if ($token -eq '}' -or $token -eq ']') { $depth--; continue }
        if ($depth -eq 1 -and $token.StartsWith('"') -and $i + 1 -lt $tokens.Count -and $tokens[$i + 1].Value -eq ':') {
            $key = [string](ConvertFrom-Json -InputObject ('[' + $token + ']'))
            if (-not $keys.Add($key)) { [void]$duplicates.Add($key) }
        }
    }
    if ($duplicates.Count -eq 0) {
        $catalog = ConvertFrom-Json -InputObject $catalogText
        if ($null -eq $catalog -or $catalog -isnot [pscustomobject]) { throw 'Localization catalog must be a JSON object.' }
        $empty = @($catalog.PSObject.Properties | Where-Object { $_.Value -isnot [string] -or $_.Value.Length -eq 0 } | ForEach-Object { $_.Name })
        if ($empty.Count) { Write-Warning ("Localization: $($empty.Count) empty or non-string entries: " + ($empty -join ', ')) }
    } else {
        Write-Warning ("Localization: $($duplicates.Count) duplicate keys: " + (($duplicates | Sort-Object) -join ', '))
        Write-Warning 'Localization: remove duplicate keys before validating the JSON catalog.'
    }
    $literals = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $missing = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    $roots = @('command-center/windows', 'command-center/macos/Sources', 'command-center/shared', 'src')
    $count = 0
    foreach ($relative in $roots) {
        $directory = Join-Path $SourceRoot $relative
        if (-not (Test-Path -LiteralPath $directory -PathType Container)) { continue }
        $directories = [Collections.Generic.Stack[string]]::new()
        $directories.Push($directory)
        $files = while ($directories.Count) {
            $current = $directories.Pop()
            foreach ($child in Get-ChildItem -LiteralPath $current -Directory) {
                if ($child.Name -notmatch '^(\.winapp|build|tests?|validation-.*|CMakeFiles)$' -and -not ($child.Attributes -band [IO.FileAttributes]::ReparsePoint)) { $directories.Push($child.FullName) }
            }
            Get-ChildItem -LiteralPath $current -File | Where-Object {
                $_.Extension -in '.swift','.cpp','.hpp','.h','.c','.m','.mm' -and $_.Name -notmatch '(^test_|_tests?\.)'
            }
        }
        foreach ($file in $files) {
            $count++
            $source = [IO.File]::ReadAllText($file.FullName, [Text.Encoding]::UTF8)
            if ($file.Extension -in '.cpp','.hpp','.h','.c','.m','.mm') {
                # C/C++ concatenates adjacent string literals at compile time.
                $source = [regex]::Replace($source, '(?<=[A-Za-z0-9_.-])"\s*"(?=[A-Za-z0-9_.-])', '')
            }
            foreach ($match in [regex]::Matches($source, '"([A-Za-z][A-Za-z0-9_.-]+)"')) { [void]$literals.Add($match.Groups[1].Value) }
            foreach ($match in [regex]::Matches($source, '\b(?:appText|text|LocalizedError|L)\(\s*"([A-Za-z][A-Za-z0-9_.-]+)"')) {
                $key = $match.Groups[1].Value
                if (-not $keys.Contains($key)) { [void]$missing.Add($key) }
            }
        }
    }
    # The Mac constructs catalog.<code> from CLI results; preserve this dynamic family.
    $dynamic = @($keys | Where-Object { $_.StartsWith('catalog.', [StringComparison]::Ordinal) -and -not $literals.Contains($_) } | Sort-Object)
    $unused = @($keys | Where-Object { -not $literals.Contains($_) -and -not $_.StartsWith('catalog.', [StringComparison]::Ordinal) } | Sort-Object)
    Write-Host "Localization: $($keys.Count) keys, $count source files; $($unused.Count) possibly unused, $($dynamic.Count) dynamic catalog keys, $($duplicates.Count) duplicates."
    if ($unused.Count) { Write-Warning ('Localization: possibly unused (review dynamic uses): ' + ($unused -join ', ')) }
    if ($missing.Count) { Write-Warning ("Localization: $($missing.Count) referenced keys missing from the catalog: " + (($missing | Sort-Object) -join ', ')) }
} catch {
    Write-Warning ("Localization check could not complete: " + $_.Exception.Message)
}
