#include "settings_window.h"

#include <utility>

namespace {

enum Id { kAutostart = 101, kStartVietnamese, kModernTone, kMacrosEnabled, kHotkey, kMacros, kMethod, kAppsOff, kAppsOn };

HWND g_window;
HFONT g_font;
HWND g_focus;   // ô đang nhập khi cửa sổ mất focus
SaveSettings g_save;

HWND item(int id) { return GetDlgItem(g_window, id); }
bool checked(int id) { return IsDlgButtonChecked(g_window, id) == BST_CHECKED; }
void check(int id, bool on) { CheckDlgButton(g_window, id, on ? BST_CHECKED : BST_UNCHECKED); }

HWND add(const wchar_t* cls, const wchar_t* text, DWORD style, int id, int x, int y, int w, int h,
         DWORD exStyle = 0) {
    int dpi = static_cast<int>(GetDpiForWindow(g_window));
    auto px = [dpi](int v) { return MulDiv(v, dpi, 96); };
    HWND c = CreateWindowExW(exStyle, cls, text, WS_CHILD | WS_VISIBLE | style, px(x), px(y), px(w),
                             px(h), g_window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                             nullptr, nullptr);
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(g_font), FALSE);
    return c;
}

void createControls() {
    const DWORD box = BS_AUTOCHECKBOX | WS_TABSTOP;
    add(L"BUTTON", L"Khởi động cùng &Windows", box, kAutostart, 16, 14, 428, 22);
    add(L"BUTTON", L"&Bật tiếng Việt khi mở VietKey", box, kStartVietnamese, 16, 40, 428, 22);
    add(L"BUTTON", L"Đặt dấu kiểu &mới (hoà, thuỷ thay cho hòa, thủy)", box, kModernTone, 16, 66, 428, 22);
    add(L"STATIC", L"&Phím bật/tắt tiếng Việt:", 0, -1, 16, 100, 170, 20);
    HWND combo = add(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, kHotkey, 190, 96, 180, 200);
    for (int i = 0; i < kHotkeyCount; ++i)
        SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(kHotkeys[i].name));
    add(L"STATIC", L"&Kiểu gõ:", 0, -1, 16, 134, 170, 20);
    combo = add(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, kMethod, 190, 130, 254, 200);
    for (int i = 0; i < kMethodCount; ++i)
        SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(kMethods[i]));
    add(L"BUTTON", L"Dùng &gõ tắt", box, kMacrosEnabled, 16, 166, 428, 22);
    add(L"STATIC", L"Mỗi dòng một mục, dạng từ_tắt||nội_dung. Nên tắt tiếng Việt khi nhập từ tắt.",
        0, -1, 16, 192, 428, 36);
    HWND edit = add(L"EDIT", L"",
        ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL | ES_AUTOHSCROLL | WS_VSCROLL | WS_HSCROLL | WS_TABSTOP,
        kMacros, 16, 230, 428, 140, WS_EX_CLIENTEDGE);
    SendMessageW(edit, EM_SETLIMITTEXT, 0, 0);
    add(L"STATIC", L"Theo ứng dụng, mỗi dòng một tên như code.exe:", 0, -1, 16, 382, 428, 20);
    add(L"STATIC", L"Luôn &tắt tiếng Việt", 0, -1, 16, 404, 206, 20);
    const DWORD list = ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL | WS_VSCROLL | WS_TABSTOP;
    add(L"EDIT", L"", list, kAppsOff, 16, 426, 206, 80, WS_EX_CLIENTEDGE);
    add(L"STATIC", L"Luôn bật tiếng &Việt", 0, -1, 238, 404, 206, 20);
    add(L"EDIT", L"", list, kAppsOn, 238, 426, 206, 80, WS_EX_CLIENTEDGE);
    add(L"BUTTON", L"&Lưu", BS_DEFPUSHBUTTON | WS_TABSTOP, IDOK, 258, 520, 90, 28);
    add(L"BUTTON", L"&Huỷ", BS_PUSHBUTTON | WS_TABSTOP, IDCANCEL, 354, 520, 90, 28);
}

// Số thứ tự (từ 1) của dòng sai định dạng, 0 nếu tất cả đều đúng
int badMacroLine(const std::wstring& text) {
    int line = 1;
    for (size_t start = 0; start <= text.size(); ++line) {
        size_t end = text.find(L"\r\n", start);
        if (end == std::wstring::npos) end = text.size();
        std::wstring s = text.substr(start, end - start);
        bool blank = s.find_first_not_of(L" \t") == std::wstring::npos;
        size_t sep = s.find(L"||");
        if (!blank && s.rfind(L"<<", 0) != 0 &&
            (sep == std::wstring::npos || sep == 0 || s.substr(0, sep).find(L' ') != std::wstring::npos))
            return line;
        start = end + 2;
    }
    return 0;
}

std::wstring textOf(int id) {
    std::wstring s(GetWindowTextLengthW(item(id)) + 1, L'\0');
    s.resize(GetWindowTextW(item(id), s.data(), static_cast<int>(s.size())));
    return s;
}

void save() {
    SettingsForm f;
    f.autostart = checked(kAutostart);
    f.settings.startVietnamese = checked(kStartVietnamese);
    f.settings.modernTone = checked(kModernTone);
    f.settings.macrosEnabled = checked(kMacrosEnabled);
    f.settings.hotkey = static_cast<int>(SendMessageW(item(kHotkey), CB_GETCURSEL, 0, 0));
    f.settings.method = static_cast<int>(SendMessageW(item(kMethod), CB_GETCURSEL, 0, 0));
    f.macros = textOf(kMacros);
    f.apps.addList(textOf(kAppsOff), AppMode::Off);
    const std::wstring clash = f.apps.addList(textOf(kAppsOn), AppMode::On);

    std::wstring error;
    if (int line = badMacroLine(f.macros)) {
        error = L"Dòng gõ tắt số " + std::to_wstring(line) +
                L" chưa đúng. Cần dạng từ_tắt||nội_dung, và từ tắt không có dấu cách.";
        int pos = static_cast<int>(SendMessageW(item(kMacros), EM_LINEINDEX, line - 1, 0));
        int len = static_cast<int>(SendMessageW(item(kMacros), EM_LINELENGTH, pos, 0));
        SetFocus(item(kMacros));
        SendMessageW(item(kMacros), EM_SETSEL, pos, pos + len);
        SendMessageW(item(kMacros), EM_SCROLLCARET, 0, 0);
    } else if (!clash.empty()) {
        error = clash + L" đang nằm ở cả hai danh sách. Hãy chỉ giữ ở một bên.";
        SetFocus(item(kAppsOn));
    } else {
        error = g_save(f);
    }
    if (error.empty()) DestroyWindow(g_window);
    else MessageBoxW(g_window, error.c_str(), L"VietKey", MB_ICONWARNING);
}

LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_COMMAND:
            if (LOWORD(wParam) == IDOK) save();
            if (LOWORD(wParam) == IDCANCEL) DestroyWindow(hwnd);
            return 0;
        case WM_ACTIVATE:
            if (LOWORD(wParam) == WA_INACTIVE) {
                HWND focus = GetFocus();
                if (focus && IsChild(hwnd, focus)) g_focus = focus;
            } else if (g_focus && !HIWORD(wParam)) {
                SetFocus(g_focus);
            }
            return 0;
        case WM_DESTROY:
            g_window = nullptr;
            g_focus = nullptr;
            return 0;
        case WM_NCDESTROY:
            DeleteObject(g_font);
            g_font = nullptr;
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

}  // namespace

HWND settingsWindow() { return g_window; }

void showSettingsWindow(HINSTANCE instance, const SettingsForm& form, SaveSettings saveFn) {
    if (g_window) {
        ShowWindow(g_window, SW_RESTORE);
        SetForegroundWindow(g_window);
        return;
    }
    g_save = std::move(saveFn);

    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"VietKeySettings";
    RegisterClassW(&wc);   // lần gọi sau thất bại vô hại vì lớp đã có

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    g_window = CreateWindowExW(WS_EX_CONTROLPARENT, wc.lpszClassName, L"Cài đặt VietKey", style,
                               CW_USEDEFAULT, CW_USEDEFAULT, 100, 100, nullptr, nullptr, instance, nullptr);
    if (!g_window) return;

    UINT dpi = GetDpiForWindow(g_window);
    NONCLIENTMETRICSW m{};
    m.cbSize = sizeof(m);
    SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(m), &m, 0, dpi);
    g_font = CreateFontIndirectW(&m.lfMessageFont);
    createControls();

    check(kAutostart, form.autostart);
    check(kStartVietnamese, form.settings.startVietnamese);
    check(kModernTone, form.settings.modernTone);
    check(kMacrosEnabled, form.settings.macrosEnabled);
    SendMessageW(item(kHotkey), CB_SETCURSEL, form.settings.hotkey, 0);
    SendMessageW(item(kMethod), CB_SETCURSEL, form.settings.method, 0);
    SetWindowTextW(item(kMacros), form.macros.c_str());
    SetWindowTextW(item(kAppsOff), form.apps.list(AppMode::Off).c_str());
    SetWindowTextW(item(kAppsOn), form.apps.list(AppMode::On).c_str());

    // Đặt giữa màn hình
    RECT r{0, 0, MulDiv(460, dpi, 96), MulDiv(562, dpi, 96)}, work{};
    AdjustWindowRectExForDpi(&r, style, FALSE, WS_EX_CONTROLPARENT, dpi);
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int w = r.right - r.left, h = r.bottom - r.top;
    SetWindowPos(g_window, nullptr, (work.left + work.right - w) / 2, (work.top + work.bottom - h) / 2,
                 w, h, SWP_NOZORDER);
    ShowWindow(g_window, SW_SHOW);
    SetForegroundWindow(g_window);
    SetFocus(item(kAutostart));
}
