param(
    [switch]$Clean
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$binDir = Join-Path $root "bin"
$objDll = Join-Path $root "obj\dll"
$objStatic = Join-Path $root "obj\static"

if ($Clean) {
    Remove-Item "$root\bin","$root\obj" -Recurse -Force -ErrorAction SilentlyContinue
}
New-Item -ItemType Directory -Path $binDir,$objDll,$objStatic -Force | Out-Null

$vcvars = "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if (-not (Test-Path $vcvars)) {
    $vcvars = "C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
}
if (-not (Test-Path $vcvars)) {
    throw "MSVC vcvars64.bat not found. Install Visual Studio 2022 C++ x64 build tools."
}

$luaCore = Get-ChildItem (Join-Path $root "lua-core\*.c") |
    Where-Object { $_.Name -notin @("lua.c", "luac.c") } |
    ForEach-Object { "`"$($_.FullName)`"" }

$luazSrc = @(
    "luaz_runtime.c",
    "luaz_plugin.c",
    "luaz_dll.c",
    "luaz_m1das.c",
    "luaz_json.c",
    "luaz_crypto.c",
    "luaz_fs.c",
    "luaz_pkg.c",
    "luaz_theme.c",
    "luaz_api_meta.c"
) | ForEach-Object { "`"$(Join-Path $root "src\$_")`"" }

$allLibSrc = ($luaCore + $luazSrc) -join " "
$incFlags = "/I `"$root\lua-core`" /I `"$root\include`""
$asmSrc = Join-Path $root "src\luaz_ffi_win64.asm"
$asmObj = Join-Path $root "obj\luaz_ffi_win64.obj"

Write-Host "[0/5] Assembling Win64 FFI ABI trampoline (ml64)..." -ForegroundColor Cyan
$cmd0 = "call `"$vcvars`" >nul 2>&1 && ml64 /nologo /c /Fo`"$asmObj`" `"$asmSrc`""
cmd /c $cmd0
if ($LASTEXITCODE -ne 0) { throw "Failed assembling luaz_ffi_win64.asm" }

Write-Host "[1/5] Building bin\luaz.dll + bin\luaz.lib (shared Win64 runtime)..." -ForegroundColor Cyan
$cmd1 = "call `"$vcvars`" >nul 2>&1 && cl /nologo /O2 /MD /W3 /D_CRT_SECURE_NO_WARNINGS /DLUA_BUILD_AS_DLL /DLUA_CORE /DLUA_LIB /DLUAZ_BUILD_DLL $incFlags /Fo`"$objDll\\`" /c $allLibSrc && link /nologo /DLL /OUT:`"$binDir\luaz.dll`" /IMPLIB:`"$binDir\luaz.lib`" `"$objDll\*.obj`" `"$asmObj`" bcrypt.lib kernel32.lib user32.lib"
cmd /c $cmd1
if ($LASTEXITCODE -ne 0) { throw "Failed building luaz.dll" }

Write-Host "[2/5] Building bin\luaz.exe (CLI linked against luaz.dll)..." -ForegroundColor Cyan
$cliSrc = Join-Path $root "src\luaz_cli.c"
$cmd2 = "call `"$vcvars`" >nul 2>&1 && cl /nologo /O2 /MD /W3 /D_CRT_SECURE_NO_WARNINGS /DLUA_BUILD_AS_DLL /DLUAZ_USE_DLL $incFlags /Fe:`"$binDir\luaz.exe`" `"$cliSrc`" /link `"$binDir\luaz.lib`" kernel32.lib"
cmd /c $cmd2
if ($LASTEXITCODE -ne 0) { throw "Failed building luaz.exe" }

Write-Host "[3/5] Building bin\luaz_static.lib (static library for single-file host embedding)..." -ForegroundColor Cyan
$cmd3 = "call `"$vcvars`" >nul 2>&1 && cl /nologo /O2 /MT /W3 /D_CRT_SECURE_NO_WARNINGS $incFlags /Fo`"$objStatic\\`" /c $allLibSrc && lib /nologo /OUT:`"$binDir\luaz_static.lib`" `"$objStatic\*.obj`" `"$asmObj`""
cmd /c $cmd3
if ($LASTEXITCODE -ne 0) { throw "Failed building luaz_static.lib" }

Write-Host "[4/5] Building bin\luazc.exe (Luaz bytecode compiler)..." -ForegroundColor Cyan
$luacSrc = Join-Path $root "lua-core\luac.c"
$cmd4 = "call `"$vcvars`" >nul 2>&1 && cl /nologo /O2 /MT /W3 /D_CRT_SECURE_NO_WARNINGS $incFlags /Fe:`"$binDir\luazc.exe`" `"$luacSrc`" /link `"$binDir\luaz_static.lib`" bcrypt.lib kernel32.lib user32.lib"
cmd /c $cmd4
if ($LASTEXITCODE -ne 0) { throw "Failed building luazc.exe" }

$sampleCpp = Join-Path $root "examples\native_plugin_dll\sample_native_plugin.cpp"
if (Test-Path $sampleCpp) {
    Write-Host "[5/5] Building examples\native_plugin_dll\sample_native_plugin.dll..." -ForegroundColor Cyan
    $sampleOut = Join-Path $root "bin\sample_native_plugin.dll"
    $cmd5 = "call `"$vcvars`" >nul 2>&1 && cl /nologo /O2 /MD /EHsc /W3 /D_CRT_SECURE_NO_WARNINGS /DLUA_BUILD_AS_DLL /DLUAZ_USE_DLL $incFlags /LD `"$sampleCpp`" /Fe:`"$sampleOut`" /link `"$binDir\luaz.lib`" kernel32.lib"
    cmd /c $cmd5
    if ($LASTEXITCODE -ne 0) { throw "Failed building sample_native_plugin.dll" }
}

Write-Host "`nBuild succeeded! Outputs in $binDir`:" -ForegroundColor Green
Get-ChildItem $binDir | Format-Table Name,Length -AutoSize
