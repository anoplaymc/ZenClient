# Builds ZenClient.dll and ZenClient.exe on Windows with MinGW-w64 (same flags as build.sh).
#   .\build.ps1 -ToolBin C:\mingw64\bin -ImGui C:\src\imgui -MinHook C:\src\minhook
# Only changed files are recompiled; -Jobs limits how many compilers run at once.
param(
    [string]$ToolBin = '',
    [string]$ImGui = "$PSScriptRoot\third_party\imgui",
    [string]$MinHook = "$PSScriptRoot\third_party\minhook",
    [string]$Obj = "$PSScriptRoot\build\obj",
    [string]$OutDll = "$PSScriptRoot\..\ZenClient.dll",
    [string]$OutExe = "$PSScriptRoot\..\..\ZenClient.exe",
    [int]$Jobs = 4,
    [switch]$NoLink
)
$ErrorActionPreference = 'Stop'
if ($ToolBin) { $env:PATH = "$ToolBin;$env:PATH" }
foreach ($p in "$ImGui\imgui.cpp", "$MinHook\src\hook.c") { if (-not (Test-Path $p)) { throw "Not found: $p (ImGui 1.91.9 and MinHook 1.3.4 are required)" } }
New-Item -ItemType Directory -Force $Obj | Out-Null
$src = "$PSScriptRoot\src"
$cfg = "-DIMGUI_USER_CONFIG=\`"zen_imconfig.h\`" -I`"$src`" -I`"$ImGui`" -I`"$ImGui\backends`" -DUNICODE -D_UNICODE -DNOMINMAX"
$own = "-O2 -std=c++20 -DNDEBUG -DWIN32_LEAN_AND_MEAN -D_WIN32_WINNT=0x0A00 -I`"$MinHook\include`" $cfg -Wall -Wno-unused-function -Wno-missing-field-initializers"

$units = @()
foreach ($f in 'imgui', 'imgui_draw', 'imgui_tables', 'imgui_widgets') { $units += , @("$ImGui\$f.cpp", "$f.o", 'g++', "-O2 -std=c++20 $cfg", $false) }
foreach ($f in 'imgui_impl_win32', 'imgui_impl_dx11') { $units += , @("$ImGui\backends\$f.cpp", "$f.o", 'g++', "-O2 -std=c++20 $cfg", $false) }
foreach ($f in 'buffer', 'hook', 'trampoline', 'hde\hde64') { $units += , @("$MinHook\src\$f.c", "mh_$(Split-Path $f -Leaf).o", 'gcc', "-O2 -I`"$MinHook\include`"", $false) }
foreach ($f in Get-ChildItem "$src\*.cpp") { $units += , @($f.FullName, "$($f.BaseName).o", 'g++', $own, $true) }
$units += , @("$src\blur.cpp", 'exe_blur.o', 'g++', "-O2 -std=c++20 $cfg", $true)
foreach ($f in 'launcher', 'update') { $units += , @("$PSScriptRoot\launcher\$f.cpp", "exe_$f.o", 'g++', "-O2 -std=c++20 -municode $cfg -Wall -Wno-unused-function -Wno-missing-field-initializers", $true) }

$hdr = (Get-ChildItem "$src\*", "$PSScriptRoot\launcher\*" -Include *.hpp, *.h, *.inl | Measure-Object LastWriteTime -Maximum).Maximum
$run = New-Object Collections.ArrayList
$failed = 0
function Wait-One {
    while ($true) {
        foreach ($r in @($run)) {
            if ($r.P.HasExited) {
                $r.P.WaitForExit()
                $err = ''
                for ($i = 0; $i -lt 50; $i++) {   # the log handle can be released a moment after the exit
                    try { $err = [IO.File]::ReadAllText($r.Log); break } catch { Start-Sleep -Milliseconds 20 }
                }
                if ($err.Trim()) { Write-Output $err }
                if ($r.P.ExitCode -ne 0) { Write-Output "FAILED $($r.Src)"; $script:failed++; Remove-Item $r.Out -ErrorAction SilentlyContinue }
                $run.Remove($r); return
            }
        }
        Start-Sleep -Milliseconds 40
    }
}
foreach ($u in $units) {
    $out = Join-Path $Obj $u[1]
    if (Test-Path $out) {
        $t = (Get-Item $out).LastWriteTime
        if ($t -gt (Get-Item $u[0]).LastWriteTime -and (-not $u[4] -or $t -gt $hdr)) { continue }
    }
    while ($run.Count -ge $Jobs) { Wait-One }
    Write-Output "  CC $(Split-Path $u[0] -Leaf)"
    $log = "$out.log"
    $p = Start-Process $u[2] -ArgumentList "$($u[3]) -c `"$($u[0])`" -o `"$out`"" -NoNewWindow -PassThru -RedirectStandardError $log
    $null = $p.Handle   # keeps ExitCode available
    [void]$run.Add([pscustomobject]@{ P = $p; Out = $out; Log = $log; Src = $u[0] })
}
while ($run.Count) { Wait-One }
if ($failed) { Write-Output "$failed file(s) failed"; exit 1 }
if ($NoLink) { exit 0 }

$libs = '-ld3d11', '-ldxgi', '-ld3dcompiler', '-ldwmapi', '-limm32', '-lgdi32', '-lcomdlg32', '-lshell32', '-lole32', '-luuid', '-lwindowscodecs', '-lwinhttp', '-luser32', '-lkernel32'
$dll = $units | Where-Object { $_[1] -notlike 'exe_*' } | ForEach-Object { Join-Path $Obj $_[1] }
& g++ -shared -static -s -o $OutDll @dll @libs '-Wl,--subsystem,windows'
if ($LASTEXITCODE) { exit 1 }
$exe = 'imgui', 'imgui_draw', 'imgui_tables', 'imgui_widgets', 'imgui_impl_win32', 'imgui_impl_dx11', 'exe_launcher', 'exe_update', 'exe_blur' | ForEach-Object { Join-Path $Obj "$_.o" }
& g++ -municode -mwindows -static -s -o $OutExe @exe @libs
if ($LASTEXITCODE) { exit 1 }
Get-Item $OutDll, $OutExe | ForEach-Object { Write-Output "OK $($_.FullName) $($_.Length)" }
