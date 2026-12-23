# Chữ ký và quyền riêng tư

## Chữ ký

`LTAKey.exe`, hai DLL của IME và trình cài đặt được ký bằng chứng chỉ **tự cấp**, tên `letuananh`, mã SHA-1:

    D66EA487E1F14F0BB88D1ED596036E676D4C1CF9

Xem mã này ở Properties > Digital Signatures > Details > View Certificate > Details > Thumbprint. Đúng mã nghĩa là file
do tác giả đóng gói và chưa bị sửa. Windows không nhận ra người cấp nên vẫn coi là chưa biết nhà phát hành.
**Không cần và không nên** cài chứng chỉ này vào máy. Có thể đối chiếu thêm bằng `SHA256SUMS.txt`.

## Quyền riêng tư

LTAKey chỉ nối mạng trong các trường hợp sau:

- **Kiểm tra cập nhật**: khi bạn bấm nút này, hoặc đã bật **Tự kiểm tra bản mới** (mặc định tắt). LTAKey hỏi GitHub số phiên bản
  mới nhất và không gửi kèm thông tin nào về bạn hay máy (GitHub vẫn thấy địa chỉ IP như khi mở một trang web). LTAKey không tự
  tải hay tự cài bản mới.
- **Kiểm tra bằng AI**: khi bạn bấm nút này, văn bản trong cửa sổ kiểm tra chính tả được gửi tới Anthropic bằng API key của bạn.
  Anthropic xử lý và có thể lưu văn bản đó theo chính sách của họ (Claude Opus 5.6 yêu cầu lưu 30 ngày). Đừng gửi mật khẩu hay tài liệu mật.
- **Thử key** trong Cài đặt AI: chỉ gửi key và tên model tới Anthropic.

Ngoài ra:

- Bộ gõ phải nhận phím bấm để ghép dấu. Chữ đang gõ chỉ nằm trong bộ nhớ, không ghi ra file.
- API key được mã hoá theo tài khoản Windows (DPAPI) và lưu trong `ai.ini` cạnh `LTAKey.exe`. Phần mềm khác chạy bằng cùng tài khoản
  Windows vẫn có thể giải mã được. Xoá bằng nút **Xoá key**; muốn huỷ hẳn thì xoá key trong Claude Console.
- Cài đặt, bảng gõ tắt và quy tắc theo ứng dụng nằm cạnh `LTAKey.exe`. Khi dùng cơ chế IME, một bản sao của cài đặt đang
  dùng, bảng gõ tắt và bảng phím nằm ở `HKCU\Software\LTAKeyIme`.

## Thay đổi trên máy

- Trình cài đặt chỉ cài cho tài khoản hiện tại và cho chọn: khởi động cùng Windows, biểu tượng ngoài màn hình, cơ chế IME.
- Cài IME cần quyền admin và chép DLL vào `Program Files\LTAKey`.
- Gỡ trong Settings > Apps. Bản portable: gỡ IME trong LTAKey (Hệ thống > Gỡ) trước khi xoá thư mục.
