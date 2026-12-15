$ErrorActionPreference = 'Stop'
$root = [System.IO.Path]::GetFullPath($PSScriptRoot)
$prefix = $root.TrimEnd([char[]]'\/') + [System.IO.Path]::DirectorySeparatorChar
function Resolve-AudioUpdatePath([string]$relative) {
    if ($relative -match '(^[\\/]|:|(^|[\\/])\.\.([\\/]|$))') { throw 'Invalid update path.' }
    $path = [System.IO.Path]::GetFullPath((Join-Path $root $relative))
    if (-not $path.StartsWith($prefix, [System.StringComparison]::OrdinalIgnoreCase)) { throw 'Update path leaves the game folder.' }
    return $path
}
$manifest = Get-Content -LiteralPath (Join-Path $root 'AUDIO_UPDATE_03.json') -Raw | ConvertFrom-Json
if ($manifest.update_number -ne 3 -or $manifest.y_files -ne 559 -or $manifest.x_files -ne 34) { throw 'Incomplete audio update manifest.' }
if (@($manifest.new_files | Where-Object { $_.path -match '^data/hyper/audio/Y_[0-9]{4}\.aop$' }).Count -ne 559 -or
    @($manifest.new_files | Where-Object { $_.path -match '^data/hyper/audio/X_[0-9]{4}\.xsz$' }).Count -ne 34 -or
    @($manifest.legacy_files).Count -ne 593) { throw 'Incomplete audio file list.' }
# Finish verification before removing any replaced original file.
foreach ($item in $manifest.new_files) {
    $path = Resolve-AudioUpdatePath ([string]$item.path)
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing update file: $($item.path). Extract ALL FIVE ZIP files first." }
    if ((Get-Item -LiteralPath $path).Length -ne [long]$item.bytes) { throw "Incorrect update file size: $($item.path)" }
    if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ine [string]$item.sha256) { throw "Update checksum differs: $($item.path)" }
}
$removed = 0
foreach ($item in $manifest.legacy_files) {
    if ([string]$item.path -notmatch '^data/hyper/audio/(Y_[0-9]{4}\.adx|X_[0-9]{4}\.raw)$') { throw 'Invalid legacy audio path.' }
    $path = Resolve-AudioUpdatePath ([string]$item.path)
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { continue }
    if ((Get-Item -LiteralPath $path).Length -ne [long]$item.bytes) { continue }
    if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ine [string]$item.sha256) { continue }
    Remove-Item -LiteralPath $path -Force
    $removed++
}
Write-Host "Audio update verified. Removed $removed replaced original audio files. You can start the game."
