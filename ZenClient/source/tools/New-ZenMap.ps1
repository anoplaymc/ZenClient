# Packs a ZenMap folder: fills the "files" checksums of manifest.json and writes <id>.zenmap.
#   .\New-ZenMap.ps1 -Folder C:\maps\arena [-Out C:\maps\arena.zenmap]
param([Parameter(Mandatory)][string]$Folder, [string]$Out = '')
$ErrorActionPreference = 'Stop'
$Folder = (Resolve-Path -LiteralPath $Folder).Path.TrimEnd('\')
$mf = Join-Path $Folder 'manifest.json'
$utf8 = New-Object Text.UTF8Encoding($false)
$m = [IO.File]::ReadAllText($mf, $utf8) | ConvertFrom-Json
if (-not $m.id) { throw 'manifest.json has no id' }
$files = [ordered]@{}
Get-ChildItem -LiteralPath $Folder -Recurse -File | Sort-Object FullName | ForEach-Object {
    $rel = $_.FullName.Substring($Folder.Length + 1).Replace('\', '/')
    if ($rel -ne 'manifest.json' -and $_.Extension -in '.json', '.png', '.jpg', '.txt', '.md') {
        $files[$rel] = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLower()
    }
}
$m | Add-Member -NotePropertyName files -NotePropertyValue ([pscustomobject]$files) -Force
[IO.File]::WriteAllText($mf, (($m | ConvertTo-Json -Depth 8) -replace "`r`n", "`n") + "`n", $utf8)
if (-not $Out) { $Out = Join-Path (Split-Path $Folder) "$($m.id).zenmap" }
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$fs = [IO.File]::Create($Out)
try {
    $zip = New-Object IO.Compression.ZipArchive($fs, [IO.Compression.ZipArchiveMode]::Create)
    foreach ($rel in @('manifest.json') + @($files.Keys)) {
        [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, (Join-Path $Folder $rel.Replace('/', '\')), $rel)
    }
    $zip.Dispose()
} finally { $fs.Dispose() }
"$($m.id) $($m.version): $($files.Count) files -> $Out"
