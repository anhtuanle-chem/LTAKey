// VietKey: hook bàn phím + SendInput + biểu tượng khay. Không ghi lại phím đã gõ.
#include <windows.h>
#include <shellapi.h>

#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "composer.h"
#include "settings.h"
#include "settings_window.h"

namespace {

constexpr ULONG_PTR kTag = 0x564B4559;    // đánh dấu phím do chính mình gửi
constexpr UINT WM_TRAY = WM_APP + 1;
constexpr UINT WM_SHOW_SETTINGS = WM_APP + 2;
constexpr int kHotkeyToggle = 1;
constexpr UINT kMenuToggle = 1, kMenuExit = 2, kMenuSettings = 3, kMenuAppOff = 4, kMenuAppOn = 5;

HWND g_window;
HINSTANCE g_instance;
Settings g_settings;
AppRules g_rules;
std::wstring g_app;             // ứng dụng đang gõ, vd. "code.exe"
HWND g_foreground;              // cửa sổ đã xử lý gần nhất
bool g_vietnamese = true;       // chế độ chung, cho ứng dụng không có quy tắc riêng

void foregroundChanged(HWND window);

// Phải tạo muộn (không để biến toàn cục): ukengine có các bảng toàn cục riêng, và C++ không
// bảo đảm chúng được khởi tạo trước biến toàn cục của file này.
vk::Composer& composer() {
    static vk::Composer c;
    return c;
}

bool down(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

void addKey(std::vector<INPUT>& v, WORD vkCode, WORD scan, DWORD flags) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vkCode;
    in.ki.wScan = scan;
    in.ki.dwExtraInfo = kTag;
    in.ki.dwFlags = flags;
    v.push_back(in);
    in.ki.dwFlags = flags | KEYEVENTF_KEYUP;
    v.push_back(in);
}

// trailingVk: phím Enter/Tab cần gửi lại SAU phần thay thế để giữ đúng thứ tự
void send(const vk::Edit& e, WORD trailingVk = 0) {
    std::vector<INPUT> v;
    for (size_t i = 0; i < e.backspaces; ++i) addKey(v, VK_BACK, 0, 0);
    for (char16_t ch : e.insert) addKey(v, 0, ch, KEYEVENTF_UNICODE);
    if (trailingVk) addKey(v, trailingVk, 0, 0);
    if (!v.empty()) SendInput(static_cast<UINT>(v.size()), v.data(), sizeof(INPUT));
}

char16_t toChar(const KBDLLHOOKSTRUCT& k) {
    BYTE state[256]{};
    if (down(VK_SHIFT)) state[VK_SHIFT] = 0x80;
    if (GetKeyState(VK_CAPITAL) & 1) state[VK_CAPITAL] = 1;
    HKL layout = GetKeyboardLayout(GetWindowThreadProcessId(GetForegroundWindow(), nullptr));
    wchar_t buf[4]{};
    // cờ 4: không làm thay đổi trạng thái bàn phím của Windows
    int n = ToUnicodeEx(k.vkCode, k.scanCode, state, buf, 4, 4, layout);
    return n == 1 && buf[0] >= 0x20 ? static_cast<char16_t>(buf[0]) : 0;
}

// Trả về true nếu chặn phím gốc
bool handleKey(const KBDLLHOOKSTRUCT& k) {
    switch (k.vkCode) {
        case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT: case VK_CAPITAL:
            return false;
    }
    // Sự kiện đổi cửa sổ có thể đến trễ, nên kiểm tra ngay trước khi xử lý phím
    foregroundChanged(GetForegroundWindow());
    if (down(VK_CONTROL) || down(VK_MENU) || down(VK_LWIN) || down(VK_RWIN)) {
        composer().reset();
        return false;
    }
    if (k.vkCode == VK_BACK) {
        vk::Edit e = composer().backspace();
        if (e.passThrough) return false;
        send(e);
        return true;
    }
    if (k.vkCode == VK_RETURN || k.vkCode == VK_TAB) {
        vk::Edit e = composer().delimiter();
        if (e.passThrough) return false;
        send(e, static_cast<WORD>(k.vkCode));
        return true;
    }
    char16_t ch = toChar(k);
    if (!ch) {                 // mũi tên, Home, Delete, F1...
        composer().reset();
        return false;
    }
    vk::Edit e = composer().key(ch);
    if (e.passThrough) return false;
    send(e);
    return true;
}

LRESULT CALLBACK keyboardProc(int code, WPARAM wParam, LPARAM lParam) {
    if (code == HC_ACTION && (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN)) {
        const auto& k = *reinterpret_cast<KBDLLHOOKSTRUCT*>(lParam);
        if (k.dwExtraInfo != kTag && handleKey(k)) return 1;
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

LRESULT CALLBACK mouseProc(int code, WPARAM wParam, LPARAM lParam) {
    if (code == HC_ACTION &&
        (wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN || wParam == WM_MBUTTONDOWN))
        composer().reset();
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

void CALLBACK focusChanged(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD) {
    foregroundChanged(GetForegroundWindow());
}

DWORD processOf(HWND window) {
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    return pid;
}

std::wstring exeName(DWORD pid) {
    std::wstring name;
    if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
        wchar_t path[1024];
        DWORD n = static_cast<DWORD>(std::size(path));
        if (QueryFullProcessImageNameW(p, 0, path, &n)) name = AppRules::normalize(path);
        CloseHandle(p);
    }
    return name;
}

std::wstring appOf(HWND window) {
    DWORD pid = processOf(window);
    std::wstring name = exeName(pid);
    if (name == L"applicationframehost.exe") {
        // Ứng dụng Store nằm trong khung chung: tìm tiến trình thật ở cửa sổ con
        struct Search { DWORD frame, app; } s{pid, 0};
        EnumChildWindows(window, [](HWND child, LPARAM p) -> BOOL {
            auto& search = *reinterpret_cast<Search*>(p);
            DWORD id = processOf(child);
            if (id == search.frame) return TRUE;
            search.app = id;
            return FALSE;
        }, reinterpret_cast<LPARAM>(&s));
        if (s.app) name = exeName(s.app);
    }
    return name;
}

// Thanh tác vụ, khay và cửa sổ của VietKey không tính là ứng dụng đang gõ
bool isShellOrSelf(HWND window) {
    if (processOf(window) == GetCurrentProcessId()) return true;
    wchar_t cls[64]{};
    GetClassNameW(window, cls, static_cast<int>(std::size(cls)));
    for (const wchar_t* s : {L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd", L"NotifyIconOverflowWindow",
                             L"TopLevelWindowForOverflowXamlIsland"})
        if (!wcscmp(cls, s)) return true;
    return false;
}

void updateTray(DWORD action) {
    NOTIFYICONDATAW d{sizeof(d)};
    d.hWnd = g_window;
    d.uID = 1;
    d.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
    d.uCallbackMessage = WM_TRAY;
    d.hIcon = LoadIconW(nullptr, composer().vietnamese ? IDI_INFORMATION : IDI_APPLICATION);
    std::wstring tip = composer().vietnamese ? L"VietKey: tiếng Việt" : L"VietKey: English";
    const Hotkey& hotkey = kHotkeys[g_settings.hotkey];
    if (hotkey.key) tip += std::wstring(L" (") + hotkey.name + L")";
    wcscpy_s(d.szTip, tip.c_str());
    Shell_NotifyIconW(action, &d);
}

void setMode(bool vietnamese) {
    composer().reset();
    if (composer().vietnamese == vietnamese) return;
    composer().vietnamese = vietnamese;
    updateTray(NIM_MODIFY);
}

void applyAppMode() {
    AppMode m = g_rules.mode(g_app);
    setMode(m == AppMode::Default ? g_vietnamese : m == AppMode::On);
}

void foregroundChanged(HWND window) {
    if (!window || window == g_foreground) return;
    g_foreground = window;
    composer().reset();
    if (isShellOrSelf(window)) return;
    std::wstring app = appOf(window);
    if (app == g_app) return;   // cửa sổ khác của cùng ứng dụng: giữ chế độ đang dùng
    g_app = app;
    applyAppMode();
}

// Trong ứng dụng có quy tắc riêng, bật/tắt chỉ có tác dụng tới khi rời ứng dụng đó
void toggle() {
    bool on = !composer().vietnamese;
    if (g_rules.mode(g_app) == AppMode::Default) g_vietnamese = on;
    setMode(on);
}

void toggleRule(AppMode m) {
    g_rules.set(g_app, g_rules.mode(g_app) == m ? AppMode::Default : m);
    applyAppMode();
    if (!saveAppRules(g_rules))
        MessageBoxW(g_window, L"Không ghi được apps.txt cạnh VietKey.exe.", L"VietKey", MB_ICONWARNING);
}

bool registerHotkey(int index) {
    const Hotkey& h = kHotkeys[index];
    return !h.key || RegisterHotKey(g_window, kHotkeyToggle, h.modifiers | MOD_NOREPEAT, h.key);
}

void loadMacroFile() {
    std::ifstream in(macroPath(), std::ios::binary);
    if (in) composer().loadMacros(in);
}

void useSettings(const Settings& s) {
    g_settings = s;
    composer().reset();
    composer().engine.setMethod(static_cast<vk::InputMethod>(s.method));
    composer().engine.setModernTone(s.modernTone);
    composer().macrosEnabled = s.macrosEnabled;
}

std::wstring saveForm(const SettingsForm& f) {
    if (f.settings.hotkey != g_settings.hotkey) {
        UnregisterHotKey(g_window, kHotkeyToggle);
        if (!registerHotkey(f.settings.hotkey)) {
            registerHotkey(g_settings.hotkey);
            return std::wstring(L"Phím ") + kHotkeys[f.settings.hotkey].name +
                   L" đang được ứng dụng khác dùng. Hãy chọn phím khác.";
        }
    }
    useSettings(f.settings);
    g_rules = f.apps;
    applyAppMode();
    updateTray(NIM_MODIFY);
    if (!writeMacroText(f.macros) || !saveSettings(f.settings) || !saveAppRules(g_rules))
        return L"Không ghi được vào thư mục chứa VietKey.exe. Hãy chuyển VietKey sang thư mục khác.";
    loadMacroFile();
    if (f.autostart != autostartEnabled() && !setAutostart(f.autostart))
        return L"Không đổi được cài đặt khởi động cùng Windows.";
    return {};
}

void openSettings() {
    showSettingsWindow(g_instance, {g_settings, autostartEnabled(), readMacroText(), g_rules}, saveForm);
}

LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_HOTKEY:
            toggle();
            return 0;
        case WM_TRAY:
            if (lParam == WM_LBUTTONUP) toggle();
            if (lParam == WM_RBUTTONUP) {
                HMENU menu = CreatePopupMenu();
                const Hotkey& hotkey = kHotkeys[g_settings.hotkey];
                std::wstring label = L"Bật/tắt tiếng Việt";
                if (hotkey.key) label += std::wstring(L"\t") + hotkey.name;
                AppendMenuW(menu, MF_STRING, kMenuToggle, label.c_str());
                if (!g_app.empty()) {
                    // Khoá khi cửa sổ cài đặt đang mở, vì nó sẽ ghi đè lúc lưu
                    AppMode m = g_rules.mode(g_app);
                    UINT flags = MF_STRING | (settingsWindow() ? MF_GRAYED : 0);
                    std::wstring name;
                    for (wchar_t ch : g_app) name += ch == L'&' ? std::wstring(L"&&") : std::wstring(1, ch);
                    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
                    AppendMenuW(menu, flags | (m == AppMode::Off ? MF_CHECKED : 0), kMenuAppOff,
                                (L"Luôn tắt tiếng Việt trong " + name).c_str());
                    AppendMenuW(menu, flags | (m == AppMode::On ? MF_CHECKED : 0), kMenuAppOn,
                                (L"Luôn bật tiếng Việt trong " + name).c_str());
                    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
                }
                AppendMenuW(menu, MF_STRING, kMenuSettings, L"Cài đặt...");
                AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
                AppendMenuW(menu, MF_STRING, kMenuExit, L"Thoát");
                POINT p;
                GetCursorPos(&p);
                SetForegroundWindow(hwnd);
                TrackPopupMenu(menu, TPM_RIGHTBUTTON, p.x, p.y, 0, hwnd, nullptr);
                DestroyMenu(menu);
            }
            return 0;
        case WM_SHOW_SETTINGS:
            openSettings();
            return 0;
        case WM_COMMAND:
            if (LOWORD(wParam) == kMenuToggle) toggle();
            if (LOWORD(wParam) == kMenuSettings) openSettings();
            if (LOWORD(wParam) == kMenuAppOff) toggleRule(AppMode::Off);
            if (LOWORD(wParam) == kMenuAppOn) toggleRule(AppMode::On);
            if (LOWORD(wParam) == kMenuExit) DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            updateTray(NIM_DELETE);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    CreateMutexW(nullptr, TRUE, L"VietKey.SingleInstance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        // Mở lần nữa: hiện cửa sổ cài đặt của bản đang chạy
        HWND running = FindWindowW(L"VietKeyWindow", nullptr);
        DWORD pid = 0;
        GetWindowThreadProcessId(running, &pid);
        AllowSetForegroundWindow(pid);
        PostMessageW(running, WM_SHOW_SETTINGS, 0, 0);
        return 0;
    }

    g_instance = instance;
    useSettings(loadSettings());
    composer().vietnamese = g_vietnamese = g_settings.startVietnamese;
    g_rules = loadAppRules();
    loadMacroFile();

    WNDCLASSW wc{};
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.lpszClassName = L"VietKeyWindow";
    RegisterClassW(&wc);
    g_window = CreateWindowExW(0, wc.lpszClassName, L"VietKey", 0, 0, 0, 0, 0,
                               nullptr, nullptr, instance, nullptr);

    HHOOK keyboard = SetWindowsHookExW(WH_KEYBOARD_LL, keyboardProc, instance, 0);
    HHOOK mouse = SetWindowsHookExW(WH_MOUSE_LL, mouseProc, instance, 0);
    HWINEVENTHOOK focus = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND,
                                          nullptr, focusChanged, 0, 0, WINEVENT_OUTOFCONTEXT);
    if (!keyboard) {
        MessageBoxW(nullptr, L"Không cài được hook bàn phím.", L"VietKey", MB_ICONERROR);
        return 1;
    }
    registerHotkey(g_settings.hotkey);
    updateTray(NIM_ADD);
    foregroundChanged(GetForegroundWindow());

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (settingsWindow() && IsDialogMessageW(settingsWindow(), &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    UnhookWindowsHookEx(keyboard);
    if (mouse) UnhookWindowsHookEx(mouse);
    if (focus) UnhookWinEvent(focus);
    return 0;
}
