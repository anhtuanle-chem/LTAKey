# Đóng gói MSIX cho Microsoft Store. Kết quả: build\store\LTAKey-<phiên bản>.msix (chưa ký) và thư mục build\store\goi.
# Cần Windows SDK và bản đã build (build.ps1).
# Để trống bốn giá trị đầu thì ra bản thử. Bản gửi Store phải dùng đúng giá trị ở Partner Center > Product identity.
param([string]$Name = 'LTA.LTAKey.Thu', [string]$Publisher = 'CN=letuananh', [string]$PublisherName = 'LTA',
      [string]$Title = 'LTAKey (bản thử)',
      [string]$Exe,   # mặc định là bản vừa build
      [string]$Out)   # mặc định build\store; bản gửi Store để riêng, vì bản thử chạy thẳng từ thư mục goi
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot\..\..").Path
$sdk = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\10.*\x64\makeappx.exe" | Sort-Object FullName | Select-Object -Last 1
if (-not $sdk) { throw 'Chưa có Windows SDK.' }
$makepri = Join-Path $sdk.DirectoryName 'makepri.exe'
$version = [regex]::Match((Get-Content "$root\CMakeLists.txt" -Raw), 'project\(LTAKey VERSION ([\d.]+)').Groups[1].Value
if (-not $Out) { $Out = "$root\build\store" }
$stage = "$out\goi"
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory "$stage\giay-phep" -Force | Out-Null
# Bản Store không có IME, nên không kèm DLL IME
if (-not $Exe) { $Exe = "$root\build\Release\LTAKey.exe" }
Copy-Item $Exe, "$root\macro.txt" $stage
Copy-Item "$root\third_party\wordlist\Viet74K.txt" "$stage\tudien.txt"
Copy-Item "$root\LICENSE" "$stage\LICENSE.txt"
Copy-Item "$root\third_party\ukengine\README.md" "$stage\giay-phep\ukengine.txt"
Copy-Item "$root\third_party\ukengine\LGPL-2.0-or-later.txt" "$stage\giay-phep"
Copy-Item "$root\third_party\wordlist\README.md" "$stage\giay-phep\tudien.txt"
Copy-Item "$PSScriptRoot\Assets" $stage -Recurse
$manifest = [IO.File]::ReadAllText("$PSScriptRoot\AppxManifest.xml").Replace('@VERSION@', $version)
foreach ($p in @{ '@NAME@' = $Name; '@PUBLISHER@' = $Publisher; '@PUBLISHER_NAME@' = $PublisherName; '@TITLE@' = $Title }.GetEnumerator()) {
    $manifest = $manifest.Replace($p.Key, [Security.SecurityElement]::Escape($p.Value))
}
[IO.File]::WriteAllText("$stage\AppxManifest.xml", $manifest)
& $makepri createconfig /cf "$out\priconfig.xml" /dq vi-VN /pv 10.0.0 /o | Out-Null
# Để mọi cỡ hình trong một file resources.pri, không tách thành gói tài nguyên riêng
[xml]$config = Get-Content "$out\priconfig.xml"
$split = $config.SelectSingleNode('//packaging'); if ($split) { [void]$split.ParentNode.RemoveChild($split) }
$config.Save("$out\priconfig.xml")
& $makepri new /pr $stage /cf "$out\priconfig.xml" /mn "$stage\AppxManifest.xml" /of "$stage\resources.pri" /o | Out-Null
if ($LASTEXITCODE) { throw 'Tạo resources.pri lỗi' }
& $sdk.FullName pack /d $stage /p "$out\LTAKey-$version.msix" /o | Select-Object -Last 3
if ($LASTEXITCODE) { throw 'Đóng gói MSIX lỗi' }
