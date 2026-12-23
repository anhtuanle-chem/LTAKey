// Cửa sổ kiểm tra chính tả.
#pragma once
#include <windows.h>

#include <functional>
#include <string>

#include "spelling.h"

struct SpellActions {
    std::function<void()> editWords;
    // Không báo lỗi từ này nữa. Trả về câu báo lỗi, rỗng nếu đã lưu.
    std::function<std::wstring(const std::wstring& word)> ignoreWord;
};

void showSpellWindow(HINSTANCE instance, const vk::Speller& speller, SpellActions actions);
