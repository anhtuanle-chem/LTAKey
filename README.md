# LTAKey

Bộ gõ tiếng Việt cho Windows: 7 kiểu gõ (có kiểu tự định nghĩa), 17 bảng mã, gõ tắt, cài đặt
riêng theo ứng dụng, chuyển mã và kiểm tra chính tả (trên máy hoặc bằng AI). Có hướng dẫn và giải thích ngay trong ứng dụng.
Dùng engine `ukengine` của UniKey, tác giả Phạm Kim Long.

**English:** LTAKey is a free, open-source Vietnamese keyboard for Windows 10/11 (64-bit). It offers Telex, VNI, VIQR and
custom input methods, 17 character sets, text macros, per-app settings, charset conversion and spelling checks. It works
as a keyboard hook or as a Windows IME, and does not record or send what you type. An optional AI check, using your own
Anthropic API key, sends only the text you submit to it.

## Chữ ký và quyền riêng tư

Các file của LTAKey có chữ ký tự cấp tên **letuananh**. Windows không nhận ra người cấp nên vẫn có thể hỏi lại khi mở file cài.
Xem [Chữ ký và quyền riêng tư](docs/CHU-KY.md).

## Build

Cần Visual Studio với "Desktop development with C++".

    powershell -ExecutionPolicy Bypass -File .\build.ps1

Chạy `build\Release\LTAKey.exe`. Alt+Z hoặc bấm biểu tượng khay để bật/tắt.
Mở LTAKey thì bảng điều khiển hiện ra (bỏ được trong mục Hệ thống); khi Windows tự mở (`--startup`) thì chỉ có biểu tượng khay.
Bấm chuột phải vào biểu tượng, chọn "Cài đặt..." (hoặc mở LTAKey.exe lần nữa) để đổi cài đặt.
Mục "Giao diện" chọn nền sáng, tối hoặc theo Windows, màu nhấn, màu chữ và màu viền (tắt được) của biểu tượng khay.
Cài đặt lưu trong `settings.ini`, `macro.txt`, `apps.txt` và `keymap.txt` cạnh `LTAKey.exe`.
Bấm vào ô phím tắt rồi bấm tổ hợp phím mới để đổi; Delete để bỏ, Esc để giữ phím cũ. Cỡ cửa sổ đổi được trong mục "Giao diện".
Phím chức năng mặc định là Ctrl+Shift+Alt cùng F1..F12, xem mục "Phím tắt".

## Đóng gói

    powershell -ExecutionPolicy Bypass -File .\package.ps1

Cần Inno Setup 6. Tạo trong `dist\`: bản portable (.zip), trình cài đặt (.exe), gói mã nguồn và mã SHA-256.
Số phiên bản lấy từ `CMakeLists.txt`. Khi phát hành trên GitHub thì đặt tag đúng số đó, ví dụ `v1.4.0`:
nút "Kiểm tra cập nhật" trong mục "Thông tin" so tag của bản phát hành mới nhất với bản đang chạy.
Muốn gói có chữ ký thì chạy `create-cert.ps1` một lần trước.

## Theo từng ứng dụng

Bấm chuột phải vào biểu tượng khay để chọn luôn tắt hoặc luôn bật tiếng Việt trong ứng dụng
đang dùng, hoặc sửa danh sách trong mục "Ứng dụng". Danh sách còn đặt
được bảng mã, kiểu gõ, gõ tắt và cách gửi phím, ví dụ `winword.exe = on charset=tcvn3`. Alt+Z trong ứng dụng có quy tắc riêng
chỉ có tác dụng tới khi chuyển sang ứng dụng khác.

Quy tắc có thể kèm tiêu đề cửa sổ, ví dụ `chrome.exe "*Google Docs*;*Gmail*" = off`. Quy tắc này đè lên quy tắc chung của ứng dụng.

## Gõ tắt

`macro.txt`, mỗi dòng `từ_tắt||nội_dung`. Trong nội dung:

- Một dấu `|` là chỗ đặt con trỏ sau khi thay, ví dụ `\frac{|}{}`. Khi đó phím vừa bấm (dấu cách, Enter, Tab) không được gõ thêm.
  Nội dung có từ hai dấu `|` trở lên thì giữ nguyên; `%|%` là một dấu `|` thường.
- `%dd/MM/yyyy%`, `%HH:mm%`, `%dddd%`... là ngày giờ lúc gõ.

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

**Bằng AI** (tuỳ chọn): Công cụ > AI kiểm tra chính tả, nhập API key của Anthropic rồi chọn model Claude. Tìm được cả lỗi theo
ngữ cảnh như "dành/giành". Chỉ gửi văn bản trong cửa sổ kiểm tra khi bấm "Kiểm tra bằng AI"; phí tính vào tài khoản API của bạn.
Key được mã hoá bằng DPAPI trong `ai.ini`. Câu hỏi và cách đọc trả lời ở `engine/ai_spelling.cpp`, phần gọi mạng ở `app/ai_check.cpp`.
Với Opus và Sonnet, yêu cầu bật `fallbacks`: khi model từ chối thì Anthropic tự chuyển sang model dự phòng.

## Cấu trúc

- `third_party/ukengine/`: engine của UniKey, đã chỉnh để build bằng MSVC
- `third_party/wordlist/`: danh sách từ tiếng Việt
- `engine/`: lớp nối với ukengine và gõ tắt, không phụ thuộc Windows
- `app/guide_window.cpp`: hướng dẫn trong ứng dụng; ví dụ gõ trong đó được kiểm tra ở `tests/test_main.cpp`
- `app/`: hook bàn phím (`main`), gửi phím (`output`), khay (`tray`), các cửa sổ
- `ime/`: DLL cho cơ chế IME (Text Services Framework)
- `tests/`: test cho engine và cho DLL IME
- `macro.txt`: gõ tắt mẫu, chỉ chép vào thư mục build nếu ở đó chưa có

## Chưa có

Tự tải và cài bản mới, bảng mã VNU, chuyển mã file RTF.

## Giấy phép

Tác giả: LTA. GPL-2.0-or-later, xem `LICENSE`. Khi đưa LTAKey cho người khác phải kèm mã nguồn
và giữ ghi công. Giấy phép từng file của ukengine ghi ở đầu file, xem
`third_party/ukengine/README.md`.
