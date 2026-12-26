# Prepares a ZenClient update: a folder whose contents are uploaded to the root of the GitHub repository.
#   .\New-Update.ps1 -Notes "What is new"              optional update
#   .\New-Update.ps1 -Notes "What is new" -Required    required update for everyone who has an older version
# The version is read from src\version.hpp. Nothing is uploaded by this script.
param([string]$Notes = '', [switch]$Required, [string]$Out = '')
$ErrorActionPreference = 'Stop'
$source = Split-Path $PSScriptRoot -Parent
$client = Split-Path $source -Parent
$game = Split-Path $client -Parent
if (-not $Out) { $Out = Join-Path $game 'github' }
$head = [IO.File]::ReadAllText((Join-Path $source 'src\version.hpp'))
if ($head -notmatch 'ZEN_VERSION "([0-9]+(\.[0-9]+)*)"') { throw 'src\version.hpp: no version' }
$version = $Matches[1]
if ($Notes.Length -gt 1900) { throw 'The notes are too long (1900 characters at most)' }

# The version inside the built files must match, otherwise clients would be offered the update forever.
# Only binary files are listed: git may change line endings of text files, and their checksums with them.
$latin = [Text.Encoding]::GetEncoding(28591)
$files = @(@('ZenClient/ZenClient.dll', "ZenClient $version starting"), @('ZenClient.exe', "v$version`0"))
foreach ($f in $files) {
    $p = Join-Path $game $f[0]
    if (-not (Test-Path -LiteralPath $p)) { throw "Not found: $p" }
    if (-not $latin.GetString([IO.File]::ReadAllBytes($p)).Contains($f[1])) { throw "$p is not version $version. Rebuild it first (build.ps1)." }
}
if (Test-Path -LiteralPath $Out) {
    if (-not (Test-Path -LiteralPath (Join-Path $Out 'update.json'))) { throw "$Out exists and was not made by this script" }
    Remove-Item -LiteralPath $Out -Recurse -Force
}

# min_version is remembered: a required update stays required for people who skipped several versions.
$minFile = Join-Path $source 'min_version.txt'
$min = '0'
if (Test-Path -LiteralPath $minFile) { $min = [IO.File]::ReadAllText($minFile).Trim() }
if ($Required) { $min = $version; [IO.File]::WriteAllText($minFile, $min) }

New-Item -ItemType Directory -Force (Join-Path $Out 'ZenClient\source') | Out-Null
$list = foreach ($f in $files) {
    $dst = Join-Path $Out $f[0]
    Copy-Item -LiteralPath (Join-Path $game $f[0]) $dst -Force
    [ordered]@{ path = $f[0]; size = (Get-Item -LiteralPath $dst).Length; sha256 = (Get-FileHash -LiteralPath $dst -Algorithm SHA256).Hash.ToLower() }
}
$json = [ordered]@{ version = $version; min_version = $min; notes = $Notes; files = @($list) } | ConvertTo-Json -Depth 4
[IO.File]::WriteAllText((Join-Path $Out 'update.json'), $json, (New-Object Text.UTF8Encoding($false)))
# readme and sources; settings, logs and build results stay out
if (Test-Path -LiteralPath "$client\README.txt") { Copy-Item -LiteralPath "$client\README.txt" (Join-Path $Out 'ZenClient') }
foreach ($n in 'src', 'launcher', 'tests', 'tools', 'build.sh', 'build.ps1', 'shell.nix', 'min_version.txt') {
    if (Test-Path -LiteralPath "$source\$n") { Copy-Item -LiteralPath "$source\$n" (Join-Path $Out 'ZenClient\source') -Recurse }
}
$kind = if ($Required) { 'REQUIRED' } elseif ($min -ne '0') { "optional (required for versions below $min)" } else { 'optional' }
Write-Output "Update $version, ${kind}: $Out"
Write-Output 'GitHub: Add file - Upload files, drop everything from this folder, Commit changes.'