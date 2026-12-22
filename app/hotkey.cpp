#include "hotkey.h"

namespace {

// Các phím không gõ ra chữ, dùng một mình cũng không cản việc gõ
bool standsAlone(UINT key) {
    return (key >= VK_F1 && key <= VK_F24) || key == VK_PAUSE || key == VK_SCROLL || key == VK_INSERT;
}

std::wstring keyName(UINT key) {
    if ((key >= '0' && key <= '9') || (key >= 'A' && key <= 'Z')) return std::wstring(1, static_cast<wchar_t>(key));
    if (key >= VK_F1 && key <= VK_F24) return L"F" + std::to_wstring(key - VK_F1 + 1);
    if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9) return L"Num " + std::to_wstring(key - VK_NUMPAD0);
    switch (key) {
        case VK_SPACE: return L"Space";
        case VK_ESCAPE: return L"Esc";
        case VK_PAUSE: return L"Pause";
        case VK_SCROLL: return L"Scroll Lock";
        case VK_INSERT: return L"Insert";
        case VK_DELETE: return L"Delete";
        case VK_BACK: return L"Backspace";
        case VK_RETURN: return L"Enter";
        case VK_TAB: return L"Tab";
        case VK_LEFT: return L"\u2190";
        case VK_UP: return L"\u2191";
        case VK_RIGHT: return L"\u2192";
        case VK_DOWN: return L"\u2193";
        case VK_HOME: return L"Home";
        case VK_END: return L"End";
        case VK_PRIOR: return L"Page Up";
        case VK_NEXT: return L"Page Down";
        case VK_OEM_3: return L"`";
    }
    const UINT ch = MapVirtualKeyW(key, MAPVK_VK_TO_CHAR) & 0xFFFF;
    if (ch > L' ') return std::wstring(1, static_cast<wchar_t>(ch));
    wchar_t name[64];
    const LONG scan = static_cast<LONG>(MapVirtualKeyW(key, MAPVK_VK_TO_VSC)) << 16;
    if (scan && GetKeyNameTextW(scan, name, 64)) return name;
    return L"#" + std::to_wstring(key);
}

}  // namespace

std::wstring hotkeyName(int code) {
    std::wstring s;
    const UINT m = hotkeyModifiers(code);
    if (m & MOD_CONTROL) s += L"Ctrl+";
    if (m & MOD_SHIFT) s += L"Shift+";
    if (m & MOD_ALT) s += L"Alt+";
    if (m & MOD_WIN) s += L"Win+";
    if (const UINT key = hotkeyKey(code)) s += keyName(key);
    else if (!s.empty()) s.pop_back();
    return s;
}

bool hotkeyAllowed(int code, bool single) {
    const UINT m = hotkeyModifiers(code), key = hotkeyKey(code);
    if (code < 0 || code > 0xFFF) return false;
    if (single) return !m && (standsAlone(key) || key == VK_ESCAPE);
    if (!key) return (m & (m - 1)) != 0;   // ít nhất hai phím bổ trợ
    return !modifierOf(key) && ((m & ~MOD_SHIFT) != 0 || standsAlone(key));
}

UINT modifierOf(UINT vk) {
    switch (vk) {
        case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL: return MOD_CONTROL;
        case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT: return MOD_SHIFT;
        case VK_MENU: case VK_LMENU: case VK_RMENU: return MOD_ALT;
        case VK_LWIN: case VK_RWIN: return MOD_WIN;
    }
    return 0;
}
