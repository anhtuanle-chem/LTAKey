// Phím tắt gói trong một số: (MOD_ALT | MOD_CONTROL | MOD_SHIFT | MOD_WIN) << 8 | mã phím ảo.
// Mã phím 0: chỉ gồm phím bổ trợ, vd. Ctrl+Shift. Cả số là 0: không dùng.
#pragma once
#include <windows.h>

#include <string>

constexpr int packHotkey(UINT modifiers, UINT key) { return static_cast<int>(modifiers << 8 | key); }
constexpr UINT hotkeyModifiers(int code) { return static_cast<UINT>(code) >> 8 & 15; }
constexpr UINT hotkeyKey(int code) { return static_cast<UINT>(code) & 0xFF; }

std::wstring hotkeyName(int code);         // "Ctrl+Shift+Space", rỗng nếu code là 0
bool hotkeyAllowed(int code, bool single); // single: phím bấm một mình, như phím trả về phím gốc
UINT modifierOf(UINT vk);                  // MOD_... của phím bổ trợ, 0 nếu là phím khác
