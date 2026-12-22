# Tạo bản portable, trình cài đặt và gói mã nguồn trong dist\
# Cần Inno Setup 6 (https://jrsoftware.org/isinfo.php). Phải thoát LTAKey trước khi chạy.
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$iscc = @("$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe", "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe") |
    Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw 'Chưa có Inno Setup 6.' }
# Gói mã nguồn phải đúng với bản chạy (yêu cầu của GPL)
if (git -C $root status --porcelain) { throw 'Còn thay đổi chưa commit.' }
$version = [regex]::Match((Get-Content "$root\CMakeLists.txt" -Raw), 'project\(LTAKey VERSION ([\d.]+)').Groups[1].Value

& "$root\build.ps1"

$stage = "$root\build\package\LTAKey"
$dist = "$root\dist"
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory "$stage\giay-phep", $dist -Force | Out-Null
# Chỉ chép các file của chương trình. Không bao giờ chép settings.ini, apps.txt... của người đang build.
Copy-Item (@('LTAKey.exe', 'LTAKeyIme64.dll', 'LTAKeyIme32.dll', 'tudien.txt') | ForEach-Object { "$root\build\Release\$_" }) $stage
Copy-Item "$root\macro.txt", "$root\packaging\HUONG-DAN.txt" $stage
Copy-Item "$root\LICENSE" "$stage\LICENSE.txt"
Copy-Item "$root\third_party\ukengine\README.md" "$stage\giay-phep\ukengine.txt"
Copy-Item "$root\third_party\ukengine\LGPL-2.0-or-later.txt" "$stage\giay-phep"
Copy-Item "$root\third_party\wordlist\README.md" "$stage\giay-phep\tudien.txt"

$name = "$dist\LTAKey-$version"
Compress-Archive $stage "$name-portable.zip" -Force
& $iscc /Q "/DVersion=$version" "/DStage=$stage" "/O$dist" "$root\packaging\LTAKey.iss"
if ($LASTEXITCODE) { throw 'Tạo trình cài đặt lỗi' }
git -C $root archive --format=zip "--prefix=LTAKey-$version/" -o "$name-source.zip" HEAD
if ($LASTEXITCODE) { throw 'Đóng gói mã nguồn lỗi' }
Get-ChildItem "$name-*" | ForEach-Object { "$((Get-FileHash $_.FullName).Hash.ToLower())  $($_.Name)" } | Set-Content "$dist\SHA256SUMS.txt" -Encoding ascii
Get-ChildItem $dist | Select-Object Name, @{ n = 'KB'; e = { [int]($_.Length / 1KB) } }
