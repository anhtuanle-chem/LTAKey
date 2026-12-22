# Build VietKey và chạy test
$ErrorActionPreference = 'Stop'
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'Chưa có "Desktop development with C++". Mở Visual Studio Installer để cài.' }
$cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
if (-not (Test-Path $cmake)) { $cmake = 'cmake' }

& $cmake -S $PSScriptRoot -B "$PSScriptRoot\build" -A x64
if ($LASTEXITCODE) { throw 'CMake cấu hình lỗi' }
& $cmake --build "$PSScriptRoot\build" --config Release
if ($LASTEXITCODE) { throw 'Build lỗi' }
& "$PSScriptRoot\build\Release\engine_tests.exe"
if ($LASTEXITCODE) { throw 'Test không đạt' }
"Xong: $PSScriptRoot\build\Release\VietKey.exe"
