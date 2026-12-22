#include "output.h"

#include <string>
#include <vector>

#include "composer.h"
#include "ui.h"

namespace {

// Clipboard của người dùng trong lúc LTAKey mượn để dán chữ
bool g_borrowed = false;
std::wstring g_saved;
DWORD g_sequence = 0;

void addKey(std::vector<INPUT>& v, WORD vkCode, WORD scan, DWORD flags) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vkCode;
    in.ki.wScan = scan;
    in.ki.dwExtraInfo = kSelfTag;
    in.ki.dwFlags = flags;
    v.push_back(in);
    in.ki.dwFlags = flags | KEYEVENTF_KEYUP;
    v.push_back(in);
}

void addHold(std::vector<INPUT>& v, WORD vkCode, bool press) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vkCode;
    in.ki.dwExtraInfo = kSelfTag;
    in.ki.dwFlags = press ? 0 : KEYEVENTF_KEYUP;
    v.push_back(in);
}

// Chỉ mượn khi trả lại được nguyên vẹn: clipboard trống hoặc chỉ có chữ thường.
// Có ảnh, file hay chữ định dạng thì thôi, để không làm mất của người dùng.
bool borrowClipboard(HWND owner, const std::wstring& text) {
    if (!g_borrowed || GetClipboardSequenceNumber() != g_sequence) {
        if (!OpenClipboard(owner)) return false;
        bool plain = true;
        for (UINT f = EnumClipboardFormats(0); f; f = EnumClipboardFormats(f))
            plain = plain && (f == CF_UNICODETEXT || f == CF_TEXT || f == CF_OEMTEXT || f == CF_LOCALE);
        bool empty = CountClipboardFormats() == 0;
        CloseClipboard();
        std::wstring saved;
        if (!plain || (!empty && !getClipboardText(owner, saved))) return false;
        g_saved = saved;
    }
    if (!setClipboardText(owner, text, true)) return false;
    g_borrowed = true;
    g_sequence = GetClipboardSequenceNumber();
    SetTimer(owner, kClipboardTimer, 500, nullptr);
    return true;
}

}  // namespace

bool down(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

void restoreClipboard(HWND owner) {
    KillTimer(owner, kClipboardTimer);
    if (!g_borrowed) return;
    g_borrowed = false;
    if (GetClipboardSequenceNumber() != g_sequence) return;   // người dùng vừa chép thứ khác
    if (!g_saved.empty()) {
        setClipboardText(owner, g_saved, true);
    } else if (OpenClipboard(owner)) {
        EmptyClipboard();
        CloseClipboard();
    }
    g_saved.clear();
}

void sendEdit(HWND owner, const vk::Edit& e, const SendOptions& o, WORD trailingVk) {
    std::vector<INPUT> v;
    const bool shift = down(VK_SHIFT);
    if (e.backspaces && o.suggestFix == 2 && !e.insert.empty() && !shift) {
        // Bôi đen phần cần sửa: phần gợi ý phía sau cũng nằm trong vùng bị gõ đè
        addHold(v, VK_SHIFT, true);
        for (size_t i = 0; i < e.backspaces; ++i) addKey(v, VK_LEFT, 0, KEYEVENTF_EXTENDEDKEY);
        addHold(v, VK_SHIFT, false);
    } else {
        size_t n = e.backspaces;
        if (n && o.suggestFix) {
            // Một ký tự đè lên phần gợi ý đang được bôi đen, rồi xoá luôn ký tự đó
            addKey(v, 0, 0x202F, KEYEVENTF_UNICODE);
            ++n;
        }
        for (size_t i = 0; i < n; ++i) addKey(v, VK_BACK, 0, 0);
    }

    bool clipboard = o.mode == SendMode::Clipboard || (e.macro && o.macroClipboard);
    if (clipboard && !e.insert.empty() && !shift &&
        borrowClipboard(owner, std::wstring(e.insert.begin(), e.insert.end()))) {
        addHold(v, VK_CONTROL, true);
        addKey(v, 'V', 0, 0);
        addHold(v, VK_CONTROL, false);
    } else {
        for (char16_t ch : e.insert) addKey(v, 0, ch, KEYEVENTF_UNICODE);
    }
    if (e.left) {   // gõ tắt có dấu |: lùi con trỏ. Đang giữ Shift thì phải nhả ra, nếu không sẽ thành bôi đen
        if (shift) addHold(v, VK_SHIFT, false);
        for (size_t i = vk::arrowsFor(e.insert, e.left); i; --i) addKey(v, VK_LEFT, 0, KEYEVENTF_EXTENDEDKEY);
        if (shift) addHold(v, VK_SHIFT, true);
    }
    if (trailingVk) addKey(v, trailingVk, 0, 0);

    if (o.mode == SendMode::Single) {
        for (INPUT& in : v) SendInput(1, &in, sizeof(INPUT));
    } else if (!v.empty()) {
        SendInput(static_cast<UINT>(v.size()), v.data(), sizeof(INPUT));
    }
}
