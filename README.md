# VietKey

Bộ gõ tiếng Việt cho Windows: 7 kiểu gõ (có kiểu tự định nghĩa), 16 bảng mã, gõ tắt, cài đặt
riêng theo ứng dụng và công cụ chuyển mã.
Dùng engine `ukengine` của UniKey, tác giả Phạm Kim Long.

## Build

Cần Visual Studio với "Desktop development with C++".

    powershell -ExecutionPolicy Bypass -File .\build.ps1

Chạy `build\Release\VietKey.exe`. Alt+Z hoặc bấm biểu tượng khay để bật/tắt.
Bấm chuột phải vào biểu tượng, chọn "Cài đặt..." (hoặc mở VietKey.exe lần nữa) để đổi cài đặt.
Cài đặt lưu trong `settings.ini`, `macro.txt`, `apps.txt` và `keymap.txt` cạnh `VietKey.exe`.
Phím chức năng mặc định là Ctrl+Shift+Alt cùng F1..F12, xem tab "Phím tắt".

## Theo từng ứng dụng

Bấm chuột phải vào biểu tượng khay để chọn luôn tắt hoặc luôn bật tiếng Việt trong ứng dụng
đang dùng, hoặc sửa danh sách trong tab "Hệ thống". Danh sách còn đặt
được bảng mã, kiểu gõ, gõ tắt và cách gửi phím, ví dụ `winword.exe = on charset=tcvn3`. Alt+Z trong ứng dụng có quy tắc riêng
chỉ có tác dụng tới khi chuyển sang ứng dụng khác.

## Cấu trúc

- `third_party/ukengine/`: engine của UniKey, đã chỉnh để build bằng MSVC
- `engine/`: lớp nối với ukengine và gõ tắt, không phụ thuộc Windows
- `app/`: hook bàn phím (`main`), gửi phím (`output`), khay (`tray`), các cửa sổ
- `tests/`: test cho engine
- `macro.txt`: gõ tắt mẫu, chỉ chép vào thư mục build nếu ở đó chưa có

## Chưa có

Cơ chế IME (TSF), tự kiểm tra cập nhật, bảng mã VNU.

## Giấy phép

GPL-2.0-or-later, xem `LICENSE`. Khi đưa VietKey cho người khác phải kèm mã nguồn
và giữ ghi công. Giấy phép từng file của ukengine ghi ở đầu file, xem
`third_party/ukengine/README.md`.
