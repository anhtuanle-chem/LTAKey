#include "tray.h"

#include "theme.h"

#include <shellapi.h>

#include <utility>

namespace {
HWND g_popup;
HWND g_clickOwner;
UINT g_clickCommand;   // 0: chuột bấm xuyên qua ô

LRESULT CALLBACK popupProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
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
    const std::lock_guard<std::mutex> shell(shell_);
    closed_ = true;
    NOTIFYICONDATAW d{sizeof(d)};
    d.hWnd = owner_;
    d.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &d);
    added_ = false;
    if (icon_) DestroyIcon(icon_);
    icon_ = nullptr;
}

void Tray::update(bool vietnamese, COLORREF letter, COLORREF outline, const std::wstring& tip) {
    const int size = GetSystemMetricsForDpi(SM_CXSMICON, taskbarDpi());
    const std::wstring state = std::to_wstring(vietnamese) + L" " + std::to_wstring(letter) + L" " + std::to_wstring(outline) + L" " + std::to_wstring(size) + L" " + tip;
    if (state == shown_ && added_) return;   // chưa đặt được biểu tượng (Windows vừa mở, khay còn bận) thì thử lại
    shown_ = state;
    const HICON icon = makeLetterIcon(vietnamese ? L'V' : L'E', letter, outline, size);
    {
        const std::lock_guard<std::mutex> guard(next_);
        if (nextIcon_) DestroyIcon(nextIcon_);   // chưa kịp hiện thì bỏ, chỉ cần trạng thái mới nhất
        nextIcon_ = icon;
        nextTip_ = tip;
    }
    queue();
}

void Tray::notify(const std::wstring& text) {
    {
        const std::lock_guard<std::mutex> guard(next_);
        nextText_ = text;
    }
    queue();
}

void Tray::queue() {
    if (!TrySubmitThreadpoolCallback(run, this, nullptr)) run(nullptr, this);
}

void CALLBACK Tray::run(PTP_CALLBACK_INSTANCE, void* self) {
    Tray& t = *static_cast<Tray*>(self);
    const std::lock_guard<std::mutex> shell(t.shell_);
    HICON icon;
    std::wstring tip, text;
    {
        const std::lock_guard<std::mutex> guard(t.next_);
        icon = std::exchange(t.nextIcon_, nullptr);
        tip = t.nextTip_;
        text.swap(t.nextText_);
    }
    if (t.closed_) {
        if (icon) DestroyIcon(icon);
        return;
    }
    NOTIFYICONDATAW d{sizeof(d)};
    d.hWnd = t.owner_;
    d.uID = 1;
    if (icon) {
        d.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
        d.uCallbackMessage = t.message_;
        d.hIcon = icon;
        wcsncpy_s(d.szTip, tip.c_str(), _TRUNCATE);
        // NIM_MODIFY thất bại khi chưa có biểu tượng hoặc Explorer vừa khởi động lại, khi đó thêm mới.
        // Luôn thử nó trước, vì NIM_ADD báo hết giờ mà biểu tượng có khi vẫn đã hiện.
        t.added_ = Shell_NotifyIconW(NIM_MODIFY, &d) || Shell_NotifyIconW(NIM_ADD, &d);
        if (t.icon_) DestroyIcon(t.icon_);
        t.icon_ = icon;
    }
    if (!text.empty()) {
        d.uFlags = NIF_INFO;
        d.dwInfoFlags = NIIF_NONE | NIIF_NOSOUND | NIIF_RESPECT_QUIET_TIME;
        wcscpy_s(d.szInfoTitle, L"LTAKey");
        wcsncpy_s(d.szInfo, text.c_str(), _TRUNCATE);
        Shell_NotifyIconW(NIM_MODIFY, &d);
    }
}

void showModePopup(HINSTANCE instance, bool vietnamese, COLORREF letter, COLORREF back, int position) {
    showTextPopup(instance, vietnamese ? L"V" : L"E", back, position, nullptr, 0, letter);
}

void showTextPopup(HINSTANCE instance, const std::wstring& text, COLORREF color, int position, HWND owner, UINT command, COLORREF ink, const RECT* caret) {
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
    }
    g_clickOwner = owner;
    g_clickCommand = command;
    const LONG_PTR style = GetWindowLongPtrW(g_popup, GWL_EXSTYLE);
    SetWindowLongPtrW(g_popup, GWL_EXSTYLE, command ? style & ~WS_EX_TRANSPARENT : style | WS_EX_TRANSPARENT);

    POINT mouse;
    GetCursorPos(&mouse);
    HWND front = GetForegroundWindow();
    HMONITOR monitor = caret ? MonitorFromRect(caret, MONITOR_DEFAULTTONEAREST) : position == 4 || !front ? MonitorFromPoint(mouse, MONITOR_DEFAULTTONEAREST)
                                               : MonitorFromWindow(front, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{sizeof(mi)};
    GetMonitorInfoW(monitor, &mi);
    const RECT& w = mi.rcWork;
    const int dpi = static_cast<int>(GetDpiForSystem()), gap = MulDiv(18, dpi, 96);
    const bool letter = text.size() == 1;
    const int size = MulDiv(letter ? 38 : 36, dpi, 96), font = MulDiv(letter ? 28 : 15, dpi, 96);
    const int width = letter ? size : bubbleTextWidth(text, font) + MulDiv(32, dpi, 96);
    int x = w.right - width - gap, y = w.bottom - size - gap;
    if (position == 1) x = w.left + gap;
    if (position == 2) y = w.top + gap;
    if (position == 3) { x = (w.left + w.right - width) / 2; y = (w.top + w.bottom - size) / 2; }
    if (position == 4) { x = mouse.x + gap; y = mouse.y + gap; }
    if (caret) {   // dưới dòng đang gõ, hết chỗ thì lên trên
        const int edge = MulDiv(6, dpi, 96), right = w.right - width - edge;
        x = caret->left - width / 2;
        x = x > right ? right : x;
        x = x < w.left + edge ? w.left + edge : x;
        y = caret->bottom + edge + size <= w.bottom ? caret->bottom + edge : caret->top - edge - size;
    }
    const HBITMAP image = makeBubble(text, font, width, size, size / 4.0f, color, ink);
    if (!image) return;
    const HDC memory = CreateCompatibleDC(nullptr);
    const HGDIOBJ old = SelectObject(memory, image);
    POINT at{x, y}, from{0, 0};
    SIZE area{width, size};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, 240, AC_SRC_ALPHA};
    UpdateLayeredWindow(g_popup, nullptr, &at, &area, memory, &from, 0, &blend, ULW_ALPHA);
    SelectObject(memory, old);
    DeleteDC(memory);
    DeleteObject(image);
    SetWindowPos(g_popup, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    SetTimer(g_popup, 1, command ? 10000 : letter ? 800 : 2500, nullptr);
}

void hidePopup() {
    if (!g_popup) return;
    KillTimer(g_popup, 1);
    ShowWindow(g_popup, SW_HIDE);
}

bool popupAt(POINT screen) {
    RECT r;
    return g_popup && g_clickCommand && IsWindowVisible(g_popup) && GetWindowRect(g_popup, &r) && PtInRect(&r, screen);
}
