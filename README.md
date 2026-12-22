# VietKey

Bộ gõ tiếng Việt (Telex, VNI, VIQR; Unicode) cho Windows.
Dùng engine `ukengine` của UniKey, tác giả Phạm Kim Long.

## Build

Cần Visual Studio với "Desktop development with C++".

    powershell -ExecutionPolicy Bypass -File .\build.ps1

Chạy `build\Release\VietKey.exe`. Alt+Z hoặc bấm biểu tượng khay để bật/tắt.
Bấm chuột phải vào biểu tượng, chọn "Cài đặt..." (hoặc mở VietKey.exe lần nữa) để đổi cài đặt.
Cài đặt lưu trong `settings.ini`, `macro.txt` và `apps.txt` cạnh `VietKey.exe`.

## Theo từng ứng dụng

Bấm chuột phải vào biểu tượng khay để chọn luôn tắt hoặc luôn bật tiếng Việt trong ứng dụng
đang dùng, hoặc sửa cả danh sách trong cửa sổ cài đặt. Alt+Z trong ứng dụng có quy tắc riêng
chỉ có tác dụng tới khi chuyển sang ứng dụng khác.

## Cấu trúc

- `third_party/ukengine/`: engine của UniKey, đã chỉnh để build bằng MSVC
- `engine/`: lớp nối với ukengine và gõ tắt, không phụ thuộc Windows
- `app/`: hook bàn phím, SendInput, khay hệ thống
- `tests/`: test cho engine
- `macro.txt`: gõ tắt mẫu, chỉ chép vào thư mục build nếu ở đó chưa có

## Chưa có

Xuất bảng mã cũ (TCVN3, VNI Windows),
xử lý riêng cho thanh địa chỉ trình duyệt.

## Giấy phép

GPL-2.0-or-later, xem `LICENSE`. Khi đưa VietKey cho người khác phải kèm mã nguồn
và giữ ghi công. Giấy phép từng file của ukengine ghi ở đầu file, xem
`third_party/ukengine/README.md`.
