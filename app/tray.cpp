#include "tray.h"

#include "theme.h"

#include <shellapi.h>

namespace {
HWND g_popup;
std::wstring g_text;
COLORREF g_color, g_ink;
HWND g_clickOwner;
UINT g_clickCommand;   // 0: chuột bấm xuyên qua ô

void drawText(HDC dc, const RECT& r, const std::wstring& text, COLORREF color, COLORREF ink) {
    int size = r.bottom - r.top;
    if (text.size() > 1) size = size * 6 / 10;
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(dc, &r, brush);
    DeleteObject(brush);
    HFONT font = CreateFontW(-size * 3 / 4, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0,
                             ANTIALIASED_QUALITY, 0, L"Segoe UI");
    HGDIOBJ old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, ink);
    RECT t = r;
    DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &t, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, old);
    DeleteObject(font);
}

LRESULT CALLBACK popupProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT r;
        GetClientRect(hwnd, &r);
        drawText(dc, r, g_text, g_color, g_ink);
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (msg == WM_LBUTTONUP && g_clickCommand) {
        KillTimer(hwnd, 1);
        ShowWindow(hwnd, SW_HIDE);
        PostMessageW(g_clickOwner, WM_COMMAND, g_clickCommand, 0);
        return 0;
    }
    if (msg == WM_TIMER) {
        KillTimer(hwnd, 1);
        ShowWindow(hwnd, SW_HIDE);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}
}  // namespace

void Tray::add(HWND owner, UINT message) {
    owner_ = owner;
    message_ = message;
}

void Tray::remove() {
    NOTIFYICONDATAW d{sizeof(d)};
    d.hWnd = owner_;
    d.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &d);
    added_ = false;
    if (icon_) DestroyIcon(icon_);
    icon_ = nullptr;
}

void Tray::update(bool vietnamese, COLORREF letter, COLORREF outline, const std::wstring& tip) {
    HICON icon = makeLetterIcon(vietnamese ? L'V' : L'E', letter, outline, GetSystemMetrics(SM_CXSMICON));
    NOTIFYICONDATAW d{sizeof(d)};
    d.hWnd = owner_;
    d.uID = 1;
    d.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
    d.uCallbackMessage = message_;
    d.hIcon = icon;
    wcsncpy_s(d.szTip, tip.c_str(), _TRUNCATE);
    // NIM_MODIFY thất bại khi Explorer vừa khởi động lại, khi đó thêm mới
    if (!added_ || !Shell_NotifyIconW(NIM_MODIFY, &d)) added_ = Shell_NotifyIconW(NIM_ADD, &d) != FALSE;
    if (icon_) DestroyIcon(icon_);
    icon_ = icon;
}

void Tray::notify(const std::wstring& text) {
    NOTIFYICONDATAW d{sizeof(d)};
    d.hWnd = owner_;
    d.uID = 1;
    d.uFlags = NIF_INFO;
    d.dwInfoFlags = NIIF_NONE | NIIF_NOSOUND | NIIF_RESPECT_QUIET_TIME;
    wcscpy_s(d.szInfoTitle, L"LTAKey");
    wcsncpy_s(d.szInfo, text.c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &d);
}

void showModePopup(HINSTANCE instance, bool vietnamese, COLORREF letter, COLORREF back, int position) {
    showTextPopup(instance, vietnamese ? L"V" : L"E", back, position, nullptr, 0, letter);
}

void showTextPopup(HINSTANCE instance, const std::wstring& text, COLORREF color, int position, HWND owner, UINT command, COLORREF ink) {
    if (!g_popup) {
        WNDCLASSW wc{};
        wc.lpfnWndProc = popupProc;
        wc.hInstance = instance;
        wc.hCursor = LoadCursorW(nullptr, IDC_HAND);
        wc.lpszClassName = L"LTAKeyPopup";
        RegisterClassW(&wc);
        g_popup = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED |
                                      WS_EX_TRANSPARENT, wc.lpszClassName, L"", WS_POPUP, 0, 0, 10, 10, nullptr,
                                  nullptr, instance, nullptr);
        if (!g_popup) return;
        SetLayeredWindowAttributes(g_popup, 0, 230, LWA_ALPHA);
    }
    g_text = text;
    g_color = color;
    g_ink = ink;
    g_clickOwner = owner;
    g_clickCommand = command;
    const LONG_PTR style = GetWindowLongPtrW(g_popup, GWL_EXSTYLE);
    SetWindowLongPtrW(g_popup, GWL_EXSTYLE, command ? style & ~WS_EX_TRANSPARENT : style | WS_EX_TRANSPARENT);

    POINT mouse;
    GetCursorPos(&mouse);
    HWND front = GetForegroundWindow();
    HMONITOR monitor = position == 4 || !front ? MonitorFromPoint(mouse, MONITOR_DEFAULTTONEAREST)
                                               : MonitorFromWindow(front, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{sizeof(mi)};
    GetMonitorInfoW(monitor, &mi);
    const RECT& w = mi.rcWork;
    int size = MulDiv(text.size() > 1 ? 56 : 38, static_cast<int>(GetDpiForSystem()), 96), gap = MulDiv(18, static_cast<int>(GetDpiForSystem()), 96);
    int width = size;
    if (text.size() > 1) {
        size = size * 2 / 3;
        width = size + static_cast<int>(text.size()) * size * 3 / 10;
    }
    int x = w.right - width - gap, y = w.bottom - size - gap;
    if (position == 1) x = w.left + gap;
    if (position == 2) y = w.top + gap;
    if (position == 3) { x = (w.left + w.right - width) / 2; y = (w.top + w.bottom - size) / 2; }
    if (position == 4) { x = mouse.x + gap; y = mouse.y + gap; }
    HRGN shape = CreateRoundRectRgn(0, 0, width + 1, size + 1, size / 4, size / 4);
    SetWindowRgn(g_popup, shape, FALSE);   // Windows giữ và tự huỷ shape
    SetWindowPos(g_popup, HWND_TOPMOST, x, y, width, size, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(g_popup, nullptr, TRUE);
    SetTimer(g_popup, 1, command ? 10000 : text.size() > 1 ? 2500 : 800, nullptr);
}
