param(
    [switch]$Clean,
    [switch]$Strict,
    [switch]$Package,
    [string]$ToolchainBin = ''
)

$ErrorActionPreference = 'Stop'
$proj = $PSScriptRoot

function Resolve-ToolchainBin {
    param([string]$ExplicitBin, [string]$ProjectRoot)
    if ($ExplicitBin) {
        if (-not (Test-Path -LiteralPath (Join-Path $ExplicitBin 'x86_64-w64-mingw32-clang++.exe'))) {
            throw "Invalid -ToolchainBin: compilers not found under $ExplicitBin"
        }
        return $ExplicitBin
    }

    $toolsDir = Join-Path $ProjectRoot '.tools'
    if (Test-Path -LiteralPath $toolsDir) {
        $cand = Get-ChildItem -LiteralPath $toolsDir -Directory -ErrorAction SilentlyContinue |
            Where-Object { $_.Name -like 'llvm-mingw*' } |
            ForEach-Object { Join-Path $_.FullName 'bin' } |
            Where-Object { Test-Path -LiteralPath (Join-Path $_ 'x86_64-w64-mingw32-clang++.exe') } |
            Select-Object -First 1
        if ($cand) { return $cand }
    }

    $cmd = Get-Command 'x86_64-w64-mingw32-clang++.exe' -ErrorAction SilentlyContinue
    if ($cmd) {
        return (Split-Path $cmd.Source -Parent)
    }

    throw @"
llvm-mingw toolchain not found!
Place llvm-mingw (UCRT x86_64) under '.tools\llvm-mingw-*\bin', add it to PATH, or pass -ToolchainBin <path>.
Download: https://github.com/mstorsjo/llvm-mingw/releases
"@
}

$bin   = Resolve-ToolchainBin -ExplicitBin $ToolchainBin -ProjectRoot $proj
$cc32  = Join-Path $bin 'i686-w64-mingw32-clang.exe'
$cxx32 = Join-Path $bin 'i686-w64-mingw32-clang++.exe'
$cxx64 = Join-Path $bin 'x86_64-w64-mingw32-clang++.exe'
foreach ($exe in @($cc32, $cxx32, $cxx64)) {
    if (-not (Test-Path -LiteralPath $exe)) {
        throw "Missing compiler binary: $exe"
    }
}

$imgui = Join-Path $proj 'third_party\imgui-1.93.1'
$mh    = Join-Path $proj 'third_party\minhook-1.3.4'
$obj32 = Join-Path $proj '.obj32'
$obj64 = Join-Path $proj '.obj64'
$dist  = Join-Path $proj 'dist'

if ($Clean) {
    Remove-Item -LiteralPath $obj32, $obj64, $dist -Recurse -Force -ErrorAction SilentlyContinue
}
New-Item -ItemType Directory -Path $obj32, $obj64, $dist -Force | Out-Null

$strictFlags = if ($Strict) { @('-Wall', '-Wextra', '-Werror') } else { @('-Wall', '-Wextra') }
Write-Host "Using toolchain: $bin"

Write-Host "[1/5] Compiling MinHook + ImGui (x86)..."
$mhObjs = @()
foreach ($cfile in @("$mh\src\buffer.c", "$mh\src\hook.c", "$mh\src\trampoline.c", "$mh\src\hde\hde32.c")) {
    $o = Join-Path $obj32 ((Split-Path $cfile -Leaf) + '.o')
    if ($Clean -or -not (Test-Path -LiteralPath $o)) {
        & $cc32 -O2 -c "-I$mh\include" -DWIN32_LEAN_AND_MEAN $cfile -o $o
        if ($LASTEXITCODE -ne 0) { throw "Failed compiling $cfile" }
    }
    $mhObjs += $o
}

$imgui32Objs = @()
foreach ($cpp in @(
    "$imgui\imgui.cpp",
    "$imgui\imgui_draw.cpp",
    "$imgui\imgui_tables.cpp",
    "$imgui\imgui_widgets.cpp",
    "$imgui\backends\imgui_impl_win32.cpp",
    "$imgui\backends\imgui_impl_dx9.cpp"
)) {
    $o = Join-Path $obj32 ((Split-Path $cpp -Leaf) + '.o')
    if ($Clean -or -not (Test-Path -LiteralPath $o)) {
        & $cxx32 -std=c++20 -O2 -c "-I$imgui" -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN $cpp -o $o
        if ($LASTEXITCODE -ne 0) { throw "Failed compiling $cpp (x86)" }
    }
    $imgui32Objs += $o
}

Write-Host "[2/5] Compiling GTAIV_OnlineMenu.dll (x86 Internal Mod Menu)..."
$dllSources = @(
    "$proj\internal_dll\dllmain.cpp",
    "$proj\internal_dll\native_invoker.cpp",
    "$proj\internal_dll\features.cpp",
    "$proj\internal_dll\menu_ui.cpp",
    "$proj\internal_dll\d3d9_overlay.cpp"
)
& $cxx32 -std=c++20 -O2 -s @strictFlags -shared -static `
    "-I$proj\shared" "-I$proj\internal_dll" "-I$imgui" "-I$mh\include" `
    -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN `
    @dllSources @imgui32Objs @mhObjs `
    -ld3d9 -ldinput8 -ldxguid -lgdi32 -ldwmapi -lcomctl32 -lole32 -luser32 -lkernel32 `
    -o (Join-Path $dist 'GTAIV_OnlineMenu.dll')
if ($LASTEXITCODE -ne 0) { throw "Failed compiling GTAIV_OnlineMenu.dll" }

Write-Host "[3/5] Compiling GTAIV_Injector.exe (x86 DLL Injector)..."
& $cxx32 -std=c++20 -O2 -s @strictFlags -static -municode -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN `
    "$proj\injector\injector.cpp" -o (Join-Path $dist 'GTAIV_Injector.exe')
if ($LASTEXITCODE -ne 0) { throw "Failed compiling GTAIV_Injector.exe" }

Write-Host "[4/5] Compiling ImGui (x64)..."
$imgui64Objs = @()
foreach ($cpp in @(
    "$imgui\imgui.cpp",
    "$imgui\imgui_draw.cpp",
    "$imgui\imgui_tables.cpp",
    "$imgui\imgui_widgets.cpp",
    "$imgui\backends\imgui_impl_win32.cpp",
    "$imgui\backends\imgui_impl_dx11.cpp"
)) {
    $o = Join-Path $obj64 ((Split-Path $cpp -Leaf) + '.o')
    if ($Clean -or -not (Test-Path -LiteralPath $o)) {
        & $cxx64 -std=c++20 -O2 -c "-I$imgui" -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN $cpp -o $o
        if ($LASTEXITCODE -ne 0) { throw "Failed compiling $cpp (x64)" }
    }
    $imgui64Objs += $o
}

Write-Host "[5/5] Compiling GTAIV_ExternalTrainer.exe (x64 Pure External Trainer)..."
$extSources = @(
    "$proj\external_trainer\main.cpp",
    "$proj\external_trainer\external_mem.cpp",
    "$proj\external_trainer\external_features.cpp"
)
& $cxx64 -std=c++20 -O2 -s @strictFlags -static -mwindows -municode `
    "-I$proj\shared" "-I$proj\external_trainer" "-I$imgui" `
    -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN `
    @extSources @imgui64Objs `
    -ld3d11 -ldxgi -ld3dcompiler -lgdi32 -ldwmapi -luser32 -lkernel32 `
    -o (Join-Path $dist 'GTAIV_ExternalTrainer.exe')
if ($LASTEXITCODE -ne 0) { throw "Failed compiling GTAIV_ExternalTrainer.exe" }

if ($Package) {
    $zipPath = Join-Path $dist 'GTAIV_Trainers_v0.1.0Beta.zip'
    Remove-Item -LiteralPath $zipPath -Force -ErrorAction SilentlyContinue
    $pkgItems = @(
        (Join-Path $dist 'GTAIV_ExternalTrainer.exe'),
        (Join-Path $dist 'GTAIV_OnlineMenu.dll'),
        (Join-Path $dist 'GTAIV_Injector.exe'),
        (Join-Path $proj 'README.md'),
        (Join-Path $proj 'README.zh-CN.md'),
        (Join-Path $proj 'DISCLAIMER.md'),
        (Join-Path $proj 'LICENSE'),
        (Join-Path $proj 'THIRD_PARTY_NOTICES.md')
    )
    Compress-Archive -Path $pkgItems -DestinationPath $zipPath -CompressionLevel Optimal
    Write-Host "Packaged release archive: $zipPath"
}

Write-Host "Build completed successfully! Output files in $dist :"
Get-ChildItem -LiteralPath $dist | Select-Object Name, Length, LastWriteTime | Format-Table -AutoSize
