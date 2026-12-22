#include "theme.h"

#include <algorithm>   // gdiplus.h cần min và max
using std::max;
using std::min;
#include <objidl.h>
#include <gdiplus.h>

#include <dwmapi.h>
#include <uxtheme.h>

#include <map>

namespace {

Theme g_theme;
bool g_loaded = false;
int g_mode = 0;
COLORREF g_accent = CLR_INVALID;

int lightness(COLORREF c) { return (GetRValue(c) * 3 + GetGValue(c) * 6 + GetBValue(c)) / 10; }

// Màu tự chọn phải đủ khác nền thì công tắc và nút mới thấy rõ
COLORREF readable(COLORREF c, bool dark) {
    const int target = dark ? 255 : 0;
    auto step = [&](int v) { return v + (target - v) / 10 + (target > v ? 1 : target < v ? -1 : 0); };
    while (dark ? lightness(c) < 110 : lightness(c) > 165) c = RGB(step(GetRValue(c)), step(GetGValue(c)), step(GetBValue(c)));
    return c;
}

DWORD readDword(const wchar_t* key, const wchar_t* name, DWORD fallback) {
    DWORD v = fallback, size = sizeof(v);
    return RegGetValueW(HKEY_CURRENT_USER, key, name, RRF_RT_REG_DWORD, nullptr, &v, &size) == ERROR_SUCCESS ? v : fallback;
}

// Nền sáng dùng màu nhấn đậm hơn một bậc, nền tối dùng màu nhạt hơn hai bậc, như ứng dụng của Windows 11
COLORREF accentColor(bool dark) {
    BYTE palette[32];
    DWORD size = sizeof(palette);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent", L"AccentPalette",
                     RRF_RT_REG_BINARY, nullptr, palette, &size) == ERROR_SUCCESS && size == sizeof(palette)) {
        const BYTE* c = palette + (dark ? 1 : 4) * 4;
        return RGB(c[0], c[1], c[2]);
    }
    return dark ? RGB(0x4C, 0xC2, 0xFF) : RGB(0x00, 0x5F, 0xB8);
}

// Cho phép thanh cuộn và menu nền tối. Hàm không có tên trong uxtheme, thiếu thì bỏ qua.
void preferDark(bool dark) {
    using SetMode = int(WINAPI*)(int);
    using Flush = void(WINAPI*)();
    static const HMODULE lib = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    static const auto set = lib ? reinterpret_cast<SetMode>(GetProcAddress(lib, MAKEINTRESOURCEA(135))) : nullptr;
    static const auto flush = lib ? reinterpret_cast<Flush>(GetProcAddress(lib, MAKEINTRESOURCEA(136))) : nullptr;
    if (set) set(dark ? 2 : 3);
    if (flush) flush();
}

Gdiplus::Color solid(COLORREF c) { return Gdiplus::Color(255, GetRValue(c), GetGValue(c), GetBValue(c)); }

void startGdiplus() {
    static const ULONG_PTR token = [] {
        ULONG_PTR t = 0;
        Gdiplus::GdiplusStartupInput in;
        Gdiplus::GdiplusStartup(&t, &in, nullptr);
        return t;
    }();
    (void)token;
}

}  // namespace

const Theme& theme() {
    if (!g_loaded) reloadTheme();
    return g_theme;
}

void setThemeChoice(int mode, COLORREF accent) {
    g_mode = mode;
    g_accent = accent;
    reloadTheme();
}

COLORREF systemAccent() { return accentColor(theme().dark); }

void reloadTheme() {
    g_loaded = true;
    Theme t;
    HIGHCONTRASTW hc{sizeof(hc)};
    t.contrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) && (hc.dwFlags & HCF_HIGHCONTRASTON);
    t.dark = !t.contrast && (g_mode ? g_mode == 2
        : !readDword(L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", 1));
    if (t.contrast) {
        t.back = t.card = t.control = t.controlHot = t.controlDown = GetSysColor(COLOR_WINDOW);
        t.border = t.line = t.text = t.dim = t.controlBorder = t.strong = GetSysColor(COLOR_WINDOWTEXT);
        t.disabled = GetSysColor(COLOR_GRAYTEXT);
        t.accent = GetSysColor(COLOR_HIGHLIGHT);
        t.onAccent = GetSysColor(COLOR_HIGHLIGHTTEXT);
    } else if (t.dark) {
        t.back = RGB(0x20, 0x20, 0x20); t.card = RGB(0x2B, 0x2B, 0x2B); t.border = RGB(0x38, 0x38, 0x38); t.line = RGB(0x36, 0x36, 0x36);
        t.text = RGB(0xFF, 0xFF, 0xFF); t.dim = RGB(0xC5, 0xC5, 0xC5); t.disabled = RGB(0x78, 0x78, 0x78);
        t.control = RGB(0x37, 0x37, 0x37); t.controlHot = RGB(0x3F, 0x3F, 0x3F); t.controlDown = RGB(0x32, 0x32, 0x32);
        t.controlBorder = RGB(0x47, 0x47, 0x47); t.strong = RGB(0x9E, 0x9E, 0x9E);
        t.accent = accentColor(true); t.onAccent = RGB(0, 0, 0);
    } else {
        t.back = RGB(0xF3, 0xF3, 0xF3); t.card = RGB(0xFD, 0xFD, 0xFD); t.border = RGB(0xE3, 0xE3, 0xE3); t.line = RGB(0xEE, 0xEE, 0xEE);
        t.text = RGB(0x1B, 0x1B, 0x1B); t.dim = RGB(0x5D, 0x5D, 0x5D); t.disabled = RGB(0xA0, 0xA0, 0xA0);
        t.control = RGB(0xFF, 0xFF, 0xFF); t.controlHot = RGB(0xF6, 0xF6, 0xF6); t.controlDown = RGB(0xF0, 0xF0, 0xF0);
        t.controlBorder = RGB(0xD2, 0xD2, 0xD2); t.strong = RGB(0x86, 0x86, 0x86);
        t.accent = accentColor(false); t.onAccent = RGB(0xFF, 0xFF, 0xFF);
    }
    if (g_accent != CLR_INVALID && !t.contrast) {
        t.accent = readable(g_accent, t.dark);
        t.onAccent = lightness(t.accent) > 140 ? RGB(0, 0, 0) : RGB(0xFF, 0xFF, 0xFF);
    }
    g_theme = t;
    preferDark(t.dark);
}

void themeWindow(HWND hwnd) {
    const Theme& t = theme();
    BOOL dark = t.dark;
    DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
    COLORREF caption = t.contrast ? 0xFFFFFFFF /* DWMWA_COLOR_DEFAULT */ : t.back;
    DwmSetWindowAttribute(hwnd, 35 /* DWMWA_CAPTION_COLOR */, &caption, sizeof(caption));   // Windows 10 bỏ qua
}

void themeControl(HWND control) { SetWindowTheme(control, theme().dark ? L"DarkMode_Explorer" : L"Explorer", nullptr); }

HBRUSH themeBrush(COLORREF color) {
    static std::map<COLORREF, HBRUSH> brushes;   // chỉ vài màu
    HBRUSH& b = brushes[color];
    if (!b) b = CreateSolidBrush(color);
    return b;
}

Canvas::Canvas(HDC target, const RECT& area, COLORREF back) : target_(target), area_(area) {
    dc_ = CreateCompatibleDC(target);
    bitmap_ = CreateCompatibleBitmap(target, max(1L, area.right - area.left), max(1L, area.bottom - area.top));
    old_ = SelectObject(dc_, bitmap_);
    SetViewportOrgEx(dc_, -area.left, -area.top, nullptr);
    FillRect(dc_, &area_, themeBrush(back));
}

Canvas::~Canvas() {
    BitBlt(target_, area_.left, area_.top, area_.right - area_.left, area_.bottom - area_.top, dc_, area_.left, area_.top, SRCCOPY);
    SelectObject(dc_, old_);
    DeleteObject(bitmap_);
    DeleteDC(dc_);
}

void Canvas::round(const RECT& r, float radius, COLORREF fill, COLORREF border, float width) {
    startGdiplus();
    Gdiplus::Graphics g(dc_);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    const float half = width / 2, x = r.left + half, y = r.top + half;
    const float w = r.right - r.left - width, h = r.bottom - r.top - width, d = min(radius * 2, min(w, h));
    Gdiplus::GraphicsPath path;
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x + w - d, y, d, d, 270, 90);
    path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    path.AddArc(x, y + h - d, d, d, 90, 90);
    path.CloseFigure();
    Gdiplus::SolidBrush brush(solid(fill));
    g.FillPath(&brush, &path);
    Gdiplus::Pen pen(solid(border), width);
    g.DrawPath(&pen, &path);
}

void Canvas::text(const wchar_t* s, RECT r, HFONT font, COLORREF color, UINT format) {
    HGDIOBJ old = SelectObject(dc_, font);
    SetBkMode(dc_, TRANSPARENT);
    SetTextColor(dc_, color);
    DrawTextW(dc_, s, -1, &r, format);
    SelectObject(dc_, old);
}

HICON makeLetterIcon(wchar_t letter, COLORREF color, COLORREF outline, int size) {
    using namespace Gdiplus;
    startGdiplus();
    Bitmap image(size, size, PixelFormat32bppARGB);
    {
        // Phóng nét chữ cho vừa khít khung, chừa chỗ cho viền
        GraphicsPath path;
        FontFamily family(L"Segoe UI");
        path.AddString(&letter, 1, &family, FontStyleBold, 100, PointF(0, 0), nullptr);
        RectF box;
        path.GetBounds(&box);
        if (box.Width <= 0 || box.Height <= 0) return nullptr;
        const float border = max(1.0f, size / 12.0f), room = size - 2 * border;
        const float sy = room / box.Height, sx = min(room / box.Width, sy * 1.15f);
        Matrix fit(sx, 0, 0, sy, size / 2.0f - (box.X + box.Width / 2) * sx, size / 2.0f - (box.Y + box.Height / 2) * sy);
        path.Transform(&fit);
        Graphics g(&image);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        if (outline != CLR_INVALID) {
            Pen pen(solid(outline), border * 2);
            pen.SetLineJoin(LineJoinRound);
            g.DrawPath(&pen, &path);
        }
        SolidBrush fill(solid(color));
        g.FillPath(&fill, &path);
    }
    HICON icon = nullptr;
    image.GetHICON(&icon);
    return icon;
}
