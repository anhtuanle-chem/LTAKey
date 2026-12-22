#pragma once
#include <windows.h>

#include <functional>
#include <string>

// Bảng gõ tắt. text là nội dung macro.txt; save trả về câu báo lỗi, rỗng nếu đã lưu.
void showMacroWindow(HINSTANCE instance, const std::wstring& text, std::function<std::wstring(const std::wstring&)> save);
