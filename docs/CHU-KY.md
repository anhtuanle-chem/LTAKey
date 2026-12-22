# Chữ ký và quyền riêng tư

## Chữ ký

`LTAKey.exe`, hai DLL của IME và trình cài đặt được ký bằng chứng chỉ **tự cấp**, tên `letuananh`, mã SHA-1:

    D66EA487E1F14F0BB88D1ED596036E676D4C1CF9

Xem mã này ở Properties > Digital Signatures > Details > View Certificate > Details > Thumbprint. Đúng mã nghĩa là file
do tác giả đóng gói và chưa bị sửa. Windows không nhận ra người cấp nên vẫn coi là chưa biết nhà phát hành.
**Không cần và không nên** cài chứng chỉ này vào máy. Có thể đối chiếu thêm bằng `SHA256SUMS.txt`.

## Quyền riêng tư

- LTAKey chỉ nối mạng khi bạn bấm **Kiểm tra cập nhật** trong mục Thông tin: nó hỏi GitHub số phiên bản mới nhất và không gửi
  kèm thông tin nào về bạn hay máy (GitHub vẫn thấy địa chỉ IP như khi mở một trang web). LTAKey không tự tải hay tự cài bản mới.
- Bộ gõ phải nhận phím bấm để ghép dấu. Chữ đang gõ chỉ nằm trong bộ nhớ, không ghi ra file.
- Cài đặt, bảng gõ tắt và quy tắc theo ứng dụng nằm cạnh `LTAKey.exe`. Khi dùng cơ chế IME, một bản sao của cài đặt đang
  dùng, bảng gõ tắt và bảng phím nằm ở `HKCU\Software\LTAKeyIme`.

## Thay đổi trên máy

- Trình cài đặt chỉ cài cho tài khoản hiện tại và cho chọn: khởi động cùng Windows, biểu tượng ngoài màn hình, cơ chế IME.
- Cài IME cần quyền admin và chép DLL vào `Program Files\LTAKey`.
- Gỡ trong Settings > Apps. Bản portable: gỡ IME trong LTAKey (Hệ thống > Gỡ) trước khi xoá thư mục.
