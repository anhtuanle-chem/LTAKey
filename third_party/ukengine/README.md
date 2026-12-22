# ukengine

Engine gõ tiếng Việt của UniKey, tác giả Phạm Kim Long (https://www.unikey.org).

Lấy từ https://github.com/fcitx/fcitx5-unikey, thư mục `unikey/`,
commit 722076b755bfcc49d677c3316d7fdf26623d85b6.

Giấy phép ghi ở đầu từng file: LGPL-2.0-or-later hoặc GPL-2.0-or-later.

## Thay đổi so với bản gốc (22/12/2026)

- Đổi các nhánh `#if defined(_WIN32)` / `defined(WIN32)` thành `UNIKEY_WIN32_HOOK`
  (không bật) trong các file .h, `mactab.cpp` và `ukengine.cpp`, vì chúng dành cho
  bản hook DLL cũ của UniKey.
- Bỏ phần chuyển mã theo file khỏi `convert.cpp`.
- Không lấy `usrkeymap.*` và `unikeyinputcontext.*` (phụ thuộc fcitx).
