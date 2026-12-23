// Menu khi bấm chuột phải vào biểu tượng khay: menu của Windows, tự vẽ từng dòng theo giao diện của LTAKey.
#pragma once
#include <windows.h>

#include <string>
#include <vector>

struct MenuRow {
    UINT id = 0;
    std::wstring text;          // rỗng: đường kẻ ngăn
    std::wstring value;         // chữ mờ bên phải: phím tắt hoặc lựa chọn hiện tại
    wchar_t icon = 0;
    bool checked = false, grayed = false, strong = false, accent = false;
    std::vector<MenuRow> rows;  // menu con
};

// Hiện menu ở chỗ con trỏ chuột, chờ chọn xong. Trả về id đã chọn, 0 nếu bỏ qua.
UINT showTrayMenu(HWND owner, const std::vector<MenuRow>& rows);
