// Gửi chữ tới ứng dụng đang gõ.
#pragma once
#include <windows.h>

#include "viet_engine.h"

constexpr ULONG_PTR kSelfTag = 0x564B4559;   // đánh dấu phím do chính VietKey gửi

enum class SendMode { Batch, Single, Clipboard };

struct SendOptions {
    SendMode mode = SendMode::Batch;
    bool macroClipboard = false;
    int suggestFix = 0;            // 0 không, 1 ký tự rỗng, 2 bôi đen rồi gõ đè
};

bool down(int vk);
// trailingVk: phím Enter/Tab cần gửi lại SAU phần thay thế để giữ đúng thứ tự
void sendEdit(HWND owner, const vk::Edit& e, const SendOptions& o, WORD trailingVk = 0);
void restoreClipboard(HWND owner);           // gọi khi WM_TIMER có id kClipboardTimer
constexpr UINT_PTR kClipboardTimer = 10;
