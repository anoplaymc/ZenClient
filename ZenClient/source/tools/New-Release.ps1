# Prepares a ZenClient release: a folder with the files to attach to a GitHub release and update.json.
#   .\New-Release.ps1 -Notes "What is new"              optional update
#   .\New-Release.ps1 -Notes "What is new" -Required    required update for everyone who has an older version
# The version is read from src\version.hpp. Nothing is uploaded: publish the folder by hand (tag v<version>).
param([string]$Notes = '', [switch]$Required, [string]$Out = '')
$ErrorActionPreference = 'Stop'
$source = Split-Path $PSScriptRoot -Parent
$client = Split-Path $source -Parent
$game = Split-Path $client -Parent
if (-not $Out) { $Out = Join-Path $game 'release' }
$head = [IO.File]::ReadAllText((Join-Path $source 'src\version.hpp'))
if ($head -notmatch 'ZEN_VERSION "([0-9]+(\.[0-9]+)*)"') { throw 'src\version.hpp: no version' }
$version = $Matches[1]
if ($Notes.Length -gt 1900) { throw 'The notes are too long (1900 characters at most)' }

# The version inside the built files must match, otherwise clients would be offered the update forever.
$latin = [Text.Encoding]::GetEncoding(28591)
$files = @(@('ZenClient/ZenClient.dll', "$client\ZenClient.dll", "ZenClient $version starting"),
           @('ZenClient.exe', "$game\ZenClient.exe", "v$version`0"),
           @('ZenClient/README.txt', "$client\README.txt", ''))
foreach ($f in $files) {
    if (-not (Test-Path -LiteralPath $f[1])) { throw "Not found: $($f[1])" }
    if ($f[2] -and -not $latin.GetString([IO.File]::ReadAllBytes($f[1])).Contains($f[2])) { throw "$($f[1]) is not version $version. Rebuild it first (build.ps1)." }
}

# min_version is remembered: a required update stays required for people who skipped several versions.
$minFile = Join-Path $source 'min_version.txt'
$min = '0'
if (Test-Path -LiteralPath $minFile) { $min = [IO.File]::ReadAllText($minFile).Trim() }
if ($Required) { $min = $version; [IO.File]::WriteAllText($minFile, $min) }

$dir = Join-Path $Out "v$version"
New-Item -ItemType Directory -Force $dir | Out-Null
$list = foreach ($f in $files) {
    $dst = Join-Path $dir (Split-Path $f[1] -Leaf)
    Copy-Item -LiteralPath $f[1] $dst -Force
    [ordered]@{ path = $f[0]; size = (Get-Item -LiteralPath $dst).Length; sha256 = (Get-FileHash -LiteralPath $dst -Algorithm SHA256).Hash.ToLower() }
}
$json = [ordered]@{ version = $version; min_version = $min; notes = $Notes; files = @($list) } | ConvertTo-Json -Depth 4
[IO.File]::WriteAllText((Join-Path $dir 'update.json'), $json, (New-Object Text.UTF8Encoding($false)))
$kind = if ($Required) { 'REQUIRED' } elseif ($min -ne '0') { "optional (required for versions below $min)" } else { 'optional' }
Write-Output "Release $version, ${kind}: $dir"
Write-Output "GitHub: new release, tag v$version, attach all files of this folder, publish as the latest release."
