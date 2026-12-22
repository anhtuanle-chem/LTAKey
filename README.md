# LTAKey

Bộ gõ tiếng Việt cho Windows: 7 kiểu gõ (có kiểu tự định nghĩa), 17 bảng mã, gõ tắt, cài đặt
riêng theo ứng dụng, chuyển mã và kiểm tra chính tả.
Dùng engine `ukengine` của UniKey, tác giả Phạm Kim Long.

## Build

Cần Visual Studio với "Desktop development with C++".

    powershell -ExecutionPolicy Bypass -File .\build.ps1

Chạy `build\Release\LTAKey.exe`. Alt+Z hoặc bấm biểu tượng khay để bật/tắt.
Mở LTAKey thì bảng điều khiển hiện ra (bỏ được trong mục Hệ thống); khi Windows tự mở (`--startup`) thì chỉ có biểu tượng khay.
Bấm chuột phải vào biểu tượng, chọn "Cài đặt..." (hoặc mở LTAKey.exe lần nữa) để đổi cài đặt.
Mục "Giao diện" chọn nền sáng, tối hoặc theo Windows, màu nhấn và màu biểu tượng khay.
Cài đặt lưu trong `settings.ini`, `macro.txt`, `apps.txt` và `keymap.txt` cạnh `LTAKey.exe`.
Phím chức năng mặc định là Ctrl+Shift+Alt cùng F1..F12, xem mục "Phím tắt".

## Đóng gói

    powershell -ExecutionPolicy Bypass -File .\package.ps1

Cần Inno Setup 6. Tạo trong `dist\`: bản portable (.zip), trình cài đặt (.exe), gói mã nguồn và mã SHA-256.
Số phiên bản lấy từ `CMakeLists.txt`.

## Theo từng ứng dụng

Bấm chuột phải vào biểu tượng khay để chọn luôn tắt hoặc luôn bật tiếng Việt trong ứng dụng
đang dùng, hoặc sửa danh sách trong mục "Ứng dụng". Danh sách còn đặt
được bảng mã, kiểu gõ, gõ tắt và cách gửi phím, ví dụ `winword.exe = on charset=tcvn3`. Alt+Z trong ứng dụng có quy tắc riêng
chỉ có tác dụng tới khi chuyển sang ứng dụng khác.

## Hai cơ chế gõ

- **Hook bàn phím** (mặc định): không cần cài gì.
- **IME của Windows**: bấm "Cài..." trong mục "Hệ thống" (cần quyền admin một lần) rồi chọn ở ô "Cơ chế".
  DLL được chép vào `Program Files\LTAKey`. LTAKey.exe vẫn phải chạy. Khi IME đang cài khác bản đi kèm,
  LTAKey báo lúc khởi động và hiện nút "Cập nhật IME" trong cài đặt và menu khay. Gõ tắt lúc đang tắt tiếng Việt
  chỉ có ở cơ chế hook. Ứng dụng nào không hợp với IME thì đặt
  `ten.exe = engine=hook`.

## Kiểm tra chính tả

Dựa trên luật cấu tạo âm tiết, danh sách lỗi thường gặp trong `engine/spelling.cpp` và danh sách từ của
Hồ Ngọc Đức (`third_party/wordlist`). Không hiểu ngữ cảnh. Thêm từ riêng trong `chinhta.txt`, mỗi dòng `sai = đúng`.

## Cấu trúc

- `third_party/ukengine/`: engine của UniKey, đã chỉnh để build bằng MSVC
- `third_party/wordlist/`: danh sách từ tiếng Việt
- `engine/`: lớp nối với ukengine và gõ tắt, không phụ thuộc Windows
- `app/`: hook bàn phím (`main`), gửi phím (`output`), khay (`tray`), các cửa sổ
- `ime/`: DLL cho cơ chế IME (Text Services Framework)
- `tests/`: test cho engine và cho DLL IME
- `macro.txt`: gõ tắt mẫu, chỉ chép vào thư mục build nếu ở đó chưa có

## Chưa có

Tự kiểm tra cập nhật, bảng mã VNU.

## Giấy phép

GPL-2.0-or-later, xem `LICENSE`. Khi đưa LTAKey cho người khác phải kèm mã nguồn
và giữ ghi công. Giấy phép từng file của ukengine ghi ở đầu file, xem
`third_party/ukengine/README.md`.
