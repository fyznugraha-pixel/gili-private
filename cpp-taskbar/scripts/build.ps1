param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Release",
    [switch]$RunTests
)

$ErrorActionPreference = "Stop"

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) {
    throw "vswhere.exe not found. Install Visual Studio 2022 Build Tools with C++ workload."
}

$vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vsPath) {
    throw "Visual Studio C++ Build Tools installation not found."
}

$vcvars = Join-Path $vsPath "VC\Auxiliary\Build\vcvars64.bat"
$cmake = Join-Path $vsPath "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if (-not (Test-Path $cmake)) {
    $cmakeCmd = Get-Command cmake -ErrorAction SilentlyContinue
    if ($cmakeCmd) { $cmake = $cmakeCmd.Source }
}
$ninja = Join-Path $vsPath "Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
if (-not (Test-Path $ninja)) {
    $ninjaCmd = Get-Command ninja -ErrorAction SilentlyContinue
    if ($ninjaCmd) { $ninja = $ninjaCmd.Source }
}
if (-not (Test-Path $cmake)) {
    throw "cmake.exe not found in Visual Studio Build Tools or PATH."
}
if (-not (Test-Path $ninja)) {
    throw "ninja.exe not found in Visual Studio Build Tools or PATH."
}

$projectRoot = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $projectRoot "build"

$cmd = "`"$vcvars`" >nul && `"$cmake`" -S `"$projectRoot`" -B `"$buildDir`" -G Ninja -DCMAKE_MAKE_PROGRAM=`"$ninja`" -DCMAKE_BUILD_TYPE=$Config && `"$cmake`" --build `"$buildDir`""
cmd.exe /c $cmd
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

if ($RunTests) {
    $testExe = Join-Path $buildDir "gili_taskbar_tests.exe"
    & $testExe
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }
    $modAutoExe = Join-Path $buildDir "gili_module_autotest.exe"
    if (Test-Path $modAutoExe) {
        & $modAutoExe
        if ($LASTEXITCODE -ne 0) {
            exit $LASTEXITCODE
        }
    }
}

Write-Host "Built: $(Join-Path $buildDir 'gili-taskbar.exe')"
