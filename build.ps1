# Build LTAKey và chạy test
$ErrorActionPreference = 'Stop'
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'Chưa có "Desktop development with C++". Mở Visual Studio Installer để cài.' }
$cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
if (-not (Test-Path $cmake)) { $cmake = 'cmake' }

& $cmake -S $PSScriptRoot -B "$PSScriptRoot\build" -A x64
if ($LASTEXITCODE) { throw 'CMake cấu hình lỗi' }
& $cmake --build "$PSScriptRoot\build" --config Release --parallel
if ($LASTEXITCODE) { throw 'Build lỗi' }
# DLL IME 32-bit cho các ứng dụng 32-bit
& $cmake -S $PSScriptRoot -B "$PSScriptRoot\build\x86" -A Win32
if ($LASTEXITCODE) { throw 'CMake cấu hình bản 32-bit lỗi' }
& $cmake --build "$PSScriptRoot\build\x86" --config Release --target LTAKeyIme ime_tests
if ($LASTEXITCODE) { throw 'Build bản 32-bit lỗi' }
Copy-Item "$PSScriptRoot\build\x86\Release\LTAKeyIme32.dll" "$PSScriptRoot\build\Release" -Force

& "$PSScriptRoot\build\Release\engine_tests.exe"
if ($LASTEXITCODE) { throw 'Test không đạt' }
& "$PSScriptRoot\build\Release\ime_tests.exe" "$PSScriptRoot\build\Release\LTAKeyIme64.dll"
if ($LASTEXITCODE) { throw 'Test IME không đạt (cần để yên màn hình trong lúc chạy)' }
& "$PSScriptRoot\build\x86\Release\ime_tests.exe" "$PSScriptRoot\build\Release\LTAKeyIme32.dll"
if ($LASTEXITCODE) { throw 'Test IME 32-bit không đạt (cần để yên màn hình trong lúc chạy)' }
"Xong: $PSScriptRoot\build\Release\LTAKey.exe"
