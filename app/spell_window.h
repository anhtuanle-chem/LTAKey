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
    std::function<void(HWND window, const std::wstring& text)> pasteBack;   // thay đoạn đang bôi đen trong cửa sổ đó
    std::function<void()> aiSettings;
    std::function<bool(HWND owner, int provider)> mayAskAi;   // người dùng đồng ý gửi văn bản tới hãng này; để trống là không cần hỏi
};

void showSpellWindow(HINSTANCE instance, const vk::Speller& speller, SpellActions actions,
                     const std::wstring& text = {}, HWND from = nullptr);   // text: đoạn lấy từ cửa sổ from, soát ngay
void refreshSpellWindow();   // vừa đổi hãng AI
