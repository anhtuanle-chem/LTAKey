#include "tray_menu.h"

#include <commctrl.h>
#include <oleacc.h>

#include <deque>

#include "theme.h"

namespace {

// Windows để con trỏ tới Item trong itemData của dòng. msaa ở đầu để trình đọc màn hình đọc được chữ.
struct Item { MSAAMENUINFO msaa; const MenuRow* row; };

struct Style {
    int dpi = 96;
    HFONT font = nullptr, bold = nullptr;
    COLORREF back = 0, hot = 0, text = 0, hotText = 0;
    int px(int v) const { return MulDiv(v, dpi, 96); }
};
Style g_style;
std::deque<Item> g_items;   // deque: thêm phần tử không làm dời các phần tử cũ

constexpr int kLeft = 14, kIcon = 16, kText = 42, kRight = 14, kGap = 28, kArrow = 18;

int widthOf(HDC dc, HFONT font, const std::wstring& s) {
    const HGDIOBJ old = SelectObject(dc, font);
    SIZE size{};
    GetTextExtentPoint32W(dc, s.c_str(), static_cast<int>(s.size()), &size);
    SelectObject(dc, old);
    return size.cx;
}

void measure(MEASUREITEMSTRUCT& m) {
    const MenuRow& r = *reinterpret_cast<const Item*>(m.itemData)->row;
    if (r.text.empty()) {
        m.itemHeight = g_style.px(9);
        return;
    }
    const HDC dc = GetDC(nullptr);
    int w = g_style.px(kText + kRight) + widthOf(dc, r.strong ? g_style.bold : g_style.font, r.text);
    if (!r.value.empty()) w += g_style.px(kGap) + widthOf(dc, g_style.font, r.value);
    if (!r.rows.empty()) w += g_style.px(kArrow);
    ReleaseDC(nullptr, dc);
    // Windows còn cộng thêm chỗ cho dấu tích của nó, nhưng không theo mức phóng màn hình. Đừng trừ đi, kẻo thiếu chỗ cho chữ cuối
    m.itemWidth = w;
    m.itemHeight = g_style.px(30);
}

void draw(const DRAWITEMSTRUCT& d) {
    const MenuRow& r = *reinterpret_cast<const Item*>(d.itemData)->row;
    const Theme& t = theme();
    const Style& s = g_style;
    {
        Canvas canvas(d.hDC, d.rcItem, s.back);
        RECT all = d.rcItem;
        if (r.text.empty()) {
            const int y = (all.top + all.bottom) / 2;
            const RECT line{all.left + s.px(10), y, all.right - s.px(10), y + 1};
            FillRect(canvas.dc(), &line, themeBrush(t.controlBorder));
        } else {
            const bool hot = (d.itemState & ODS_SELECTED) != 0;
            const RECT box{all.left + s.px(4), all.top + 1, all.right - s.px(4), all.bottom - 1};
            if (hot) canvas.round(box, static_cast<float>(s.px(5)), s.hot, s.hot);
            const COLORREF base = hot ? s.hotText : s.text;
            const COLORREF ink = r.grayed ? t.disabled : r.accent && !t.contrast ? t.accent : base;
            const COLORREF dim = r.grayed ? t.disabled : t.contrast ? base : t.dim;
            const wchar_t icon = r.checked ? L'\uE73E' : r.icon;
            if (icon) canvas.icon(icon, {all.left + s.px(kLeft), all.top, all.left + s.px(kLeft + kIcon), all.bottom}, s.px(kIcon),
                                  r.checked && !r.grayed && !t.contrast ? t.accent : ink);
            RECT text{all.left + s.px(kText), all.top, all.right - s.px(kRight), all.bottom};
            if (!r.rows.empty()) {
                canvas.icon(L'\uE76C', {all.right - s.px(kRight + 10), all.top, all.right - s.px(kRight), all.bottom}, s.px(10), dim);
                text.right -= s.px(kArrow);
            }
            const UINT format = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX;
            canvas.text(r.text.c_str(), text, r.strong ? s.bold : s.font, ink, format | DT_LEFT);
            if (!r.value.empty()) canvas.text(r.value.c_str(), text, s.font, dim, format | DT_RIGHT);
        }
    }
    // Windows vẽ thêm mũi tên đen của menu con sau hàm này: chặn lại
    ExcludeClipRect(d.hDC, d.rcItem.left, d.rcItem.top, d.rcItem.right, d.rcItem.bottom);
}

// Bấm chữ đầu của một dòng: tới dòng kế tiếp bắt đầu bằng chữ đó
LRESULT findByLetter(HMENU menu, wchar_t letter) {
    const int count = GetMenuItemCount(menu);
    int from = 0;
    for (int i = 0; i < count; ++i)
        if (GetMenuState(menu, i, MF_BYPOSITION) & MF_HILITE) from = i + 1;
    for (int k = 0; k < count; ++k) {
        const int i = (from + k) % count;
        MENUITEMINFOW info{sizeof(info)};
        info.fMask = MIIM_DATA;
        if (!GetMenuItemInfoW(menu, i, TRUE, &info) || !info.dwItemData) continue;
        const MenuRow& r = *reinterpret_cast<const Item*>(info.dwItemData)->row;
        if (!r.text.empty() && !r.grayed && CompareStringOrdinal(r.text.c_str(), 1, &letter, 1, TRUE) == CSTR_EQUAL) return MAKELRESULT(i, MNC_SELECT);
    }
    return MAKELRESULT(0, MNC_IGNORE);
}

// Có lúc hiệu ứng mờ dần của Windows hỏng, menu của mọi ứng dụng mở ra trắng trơn, rê chuột tới dòng nào mới có dòng đó.
// TPM_NOANIMATION tránh được cho menu chính. Menu con không có cờ đó, nên đợi hiệu ứng (0,2 giây) xong thì vẽ lại,
// rồi vẽ thêm một lần nữa phòng khi máy bận, hiệu ứng xong trễ.
constexpr UINT_PTR kRepaintTimer = 0x4D52;
constexpr UINT kFadeTime = 250;
int g_repaints = 0;

void repaint() {
    EnumThreadWindows(GetCurrentThreadId(), [](HWND h, LPARAM) -> BOOL {
        wchar_t name[16] = L"";
        GetClassNameW(h, name, 16);
        if (!wcscmp(name, L"#32768") && IsWindowVisible(h)) RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_UPDATENOW);
        return TRUE;
    }, 0);
}

LRESULT CALLBACK ownerProc(HWND h, UINT msg, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
    if (msg == WM_INITMENUPOPUP) {
        g_repaints = 2;
        SetTimer(h, kRepaintTimer, kFadeTime, nullptr);
    }
    if (msg == WM_TIMER && w == kRepaintTimer) {
        if (--g_repaints <= 0) KillTimer(h, kRepaintTimer);
        repaint();
        return 0;
    }
    if (msg == WM_MEASUREITEM && reinterpret_cast<MEASUREITEMSTRUCT*>(l)->CtlType == ODT_MENU) {
        measure(*reinterpret_cast<MEASUREITEMSTRUCT*>(l));
        return TRUE;
    }
    if (msg == WM_DRAWITEM && reinterpret_cast<const DRAWITEMSTRUCT*>(l)->CtlType == ODT_MENU) {
        draw(*reinterpret_cast<const DRAWITEMSTRUCT*>(l));
        return TRUE;
    }
    if (msg == WM_MENUCHAR) return findByLetter(reinterpret_cast<HMENU>(l), static_cast<wchar_t>(LOWORD(w)));
    return DefSubclassProc(h, msg, w, l);
}

HMENU build(const std::vector<MenuRow>& rows) {
    const HMENU menu = CreatePopupMenu();
    for (const MenuRow& r : rows) {
        g_items.push_back({{MSAA_MENU_SIG, static_cast<DWORD>(r.text.size()), const_cast<wchar_t*>(r.text.c_str())}, &r});
        MENUITEMINFOW info{sizeof(info)};
        info.fMask = MIIM_FTYPE | MIIM_STATE | MIIM_ID | MIIM_DATA | (r.rows.empty() ? 0 : MIIM_SUBMENU);
        info.fType = MFT_OWNERDRAW | (r.text.empty() ? MFT_SEPARATOR : 0);
        info.fState = (r.grayed ? MFS_GRAYED : 0) | (r.checked ? MFS_CHECKED : 0) | (r.strong ? MFS_DEFAULT : 0);
        info.wID = r.id;
        info.dwItemData = reinterpret_cast<ULONG_PTR>(&g_items.back());
        info.hSubMenu = r.rows.empty() ? nullptr : build(r.rows);
        InsertMenuItemW(menu, static_cast<UINT>(GetMenuItemCount(menu)), TRUE, &info);
    }
    MENUINFO look{sizeof(look)};
    look.fMask = MIM_BACKGROUND;
    look.hbrBack = themeBrush(g_style.back);
    SetMenuInfo(menu, &look);
    return menu;
}

}  // namespace

UINT showTrayMenu(HWND owner, const std::vector<MenuRow>& rows) {
    static bool open = false;
    if (open) return 0;
    open = true;
    const Theme& t = theme();
    Style s;
    s.dpi = static_cast<int>(taskbarDpi());
    s.back = t.contrast ? t.back : t.dark ? RGB(0x2C, 0x2C, 0x2C) : RGB(0xF9, 0xF9, 0xF9);
    s.hot = t.contrast ? t.accent : t.dark ? RGB(0x3D, 0x3D, 0x3D) : RGB(0xEB, 0xEB, 0xEB);
    s.text = t.text;
    s.hotText = t.contrast ? t.onAccent : t.text;
    NONCLIENTMETRICSW m{};
    m.cbSize = sizeof(m);
    SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(m), &m, 0, s.dpi);
    s.font = CreateFontIndirectW(&m.lfMenuFont);
    m.lfMenuFont.lfWeight = FW_SEMIBOLD;
    s.bold = CreateFontIndirectW(&m.lfMenuFont);
    g_style = s;

    const HMENU menu = build(rows);
    SetWindowSubclass(owner, ownerProc, 1, 0);
    POINT p;
    GetCursorPos(&p);
    SetForegroundWindow(owner);   // không có thì menu không tự đóng khi bấm ra ngoài
    const UINT chosen = static_cast<UINT>(TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NOANIMATION, p.x, p.y, 0, owner, nullptr));
    PostMessageW(owner, WM_NULL, 0, 0);
    KillTimer(owner, kRepaintTimer);
    RemoveWindowSubclass(owner, ownerProc, 1);
    DestroyMenu(menu);
    g_items.clear();
    DeleteObject(s.font);
    DeleteObject(s.bold);
    open = false;
    return chosen;
}
