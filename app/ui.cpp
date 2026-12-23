#include "ui.h"

#include <commctrl.h>
#include <uxtheme.h>

#include <algorithm>
#include <utility>
#include <vector>

#include "hotkey.h"
#include "theme.h"

namespace {
bool g_english = false;
int g_zoom = 100;
std::vector<Dialog*> g_dialogs;
constexpr wchar_t kClass[] = L"LTAKeyDialog";

// Kiểu vẽ của nút, để trong GWLP_USERDATA. Phần cao là extra.
enum Look { kPlainButton, kAccentButton, kSwitch, kNav, kSegment, kSwatch, kKeyBox };
// extra: mã biểu tượng của mục điều hướng, hoặc màu của ô màu
void setLook(HWND button, Look look, DWORD extra = 0) {
    SetWindowLongPtrW(button, GWLP_USERDATA, look | (static_cast<LONG_PTR>(extra) << 8));
}

bool isClass(HWND h, const wchar_t* name) {
    wchar_t cls[32] = L"";
    GetClassNameW(h, cls, 32);
    return !lstrcmpiW(cls, name);
}

bool showsFocus(HWND h) { return GetFocus() == h && !(SendMessageW(h, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS); }

// Ô nhập của Windows coi chữ có dấu là chỗ ngắt nên xuống dòng giữa từ ("kh|ác"). Ở đây chỉ ngắt ở khoảng trắng.
bool g_doubleClick = false;   // Ctrl+mũi tên trái phải lùi sang từ trước, còn bấm đúp vào chữ đầu thì giữ nguyên từ đó

int CALLBACK breakAtSpaces(LPWSTR s, int i, int length, int code) {
    auto space = [&](int k) { return s[k] == L' ' || s[k] == L'\t' || s[k] == L'\r' || s[k] == L'\n'; };
    if (code == WB_ISDELIMITER) return i < length && space(i);
    if (code == WB_LEFT) {
        if (g_doubleClick && i < length && !space(i) && (i == 0 || space(i - 1))) return i;
        while (i > 0 && space(i - 1)) --i;
        while (i > 0 && !space(i - 1)) --i;
    } else {
        while (i < length && !space(i)) ++i;
        while (i < length && space(i)) ++i;
    }
    return i;
}

LRESULT CALLBACK wordProc(HWND h, UINT msg, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR) {
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(h, wordProc, id);
    g_doubleClick = msg == WM_LBUTTONDBLCLK;
    const LRESULT result = DefSubclassProc(h, msg, w, l);
    g_doubleClick = false;
    return result;
}

RECT inset(RECT r, int x, int y) { InflateRect(&r, -x, -y); return r; }
}  // namespace

void setEnglishUi(bool on) { g_english = on; }
void setUiZoom(int percent) { g_zoom = percent; }
const wchar_t* T(const wchar_t* vi, const wchar_t* en) { return g_english ? en : vi; }

bool getClipboardText(HWND owner, std::wstring& text) {
    if (!OpenClipboard(owner)) return false;
    bool ok = false;
    if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
        if (auto* p = static_cast<const wchar_t*>(GlobalLock(h))) {
            text = p;
            ok = true;
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return ok;
}

bool setClipboardText(HWND owner, const std::wstring& text, bool hideFromHistory) {
    size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!h) return false;
    if (void* p = GlobalLock(h)) {
        memcpy(p, text.c_str(), bytes);
        GlobalUnlock(h);
    }
    if (!OpenClipboard(owner)) {
        GlobalFree(h);
        return false;
    }
    EmptyClipboard();
    bool ok = SetClipboardData(CF_UNICODETEXT, h) != nullptr;
    if (!ok) GlobalFree(h);
    if (ok && hideFromHistory) {
        static const UINT format = RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing");
        if (HGLOBAL mark = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(DWORD)))
            if (!SetClipboardData(format, mark)) GlobalFree(mark);
    }
    CloseClipboard();
    return ok;
}

Dialog::~Dialog() {
    if (font_) DeleteObject(font_);
    if (bold_) DeleteObject(bold_);
    if (icons_) DeleteObject(icons_);
}

void Dialog::open(HINSTANCE instance, const wchar_t* title, int width, int height) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    static const HICON icon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    wc.hIcon = icon;
    wc.lpszClassName = kClass;
    RegisterClassW(&wc);   // lần gọi sau thất bại vô hại vì lớp đã có

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    if (!CreateWindowExW(WS_EX_CONTROLPARENT, kClass, title, style, CW_USEDEFAULT, CW_USEDEFAULT, 100, 100,
                         nullptr, nullptr, instance, this)) {
        delete this;
        return;
    }
    UINT dpi = GetDpiForWindow(hwnd_);
    RECT work{}, border{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    AdjustWindowRectExForDpi(&border, style, FALSE, WS_EX_CONTROLPARENT, dpi);
    // Phóng to vừa phải để cửa sổ không lớn hơn màn hình
    const int fit = (std::min)(MulDiv(work.right - work.left - (border.right - border.left), 9600, width * static_cast<int>(dpi)),
                               MulDiv(work.bottom - work.top - (border.bottom - border.top), 9600, height * static_cast<int>(dpi)));
    zoom_ = (std::max)(100, (std::min)(g_zoom, fit));
    NONCLIENTMETRICSW m{};
    m.cbSize = sizeof(m);
    SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(m), &m, 0, dpi);
    m.lfMessageFont.lfHeight = MulDiv(m.lfMessageFont.lfHeight, zoom_, 100);
    font_ = CreateFontIndirectW(&m.lfMessageFont);
    m.lfMessageFont.lfWeight = FW_SEMIBOLD;
    bold_ = CreateFontIndirectW(&m.lfMessageFont);
    LOGFONTW glyphs{};
    glyphs.lfHeight = -px(15);
    glyphs.lfCharSet = DEFAULT_CHARSET;
    // Windows 10 không có bộ biểu tượng mới nhưng mã các hình dùng ở đây giống nhau
    wcscpy_s(glyphs.lfFaceName, L"Segoe Fluent Icons");
    HDC dc = GetDC(hwnd_);
    const bool fluent = !EnumFontFamiliesExW(dc, &glyphs, [](const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM) { return 0; }, 0, 0);
    ReleaseDC(hwnd_, dc);
    if (!fluent) wcscpy_s(glyphs.lfFaceName, L"Segoe MDL2 Assets");
    icons_ = CreateFontIndirectW(&glyphs);
    build();
    retheme();
    SendMessageW(hwnd_, WM_CHANGEUISTATE, UIS_INITIALIZE, 0);

    RECT r{0, 0, px(width), px(height)};
    AdjustWindowRectExForDpi(&r, style, FALSE, WS_EX_CONTROLPARENT, dpi);
    int w = r.right - r.left, h = r.bottom - r.top;
    SetWindowPos(hwnd_, nullptr, (std::max)(work.left, (work.left + work.right - w) / 2),
                 (std::max)(work.top, (work.top + work.bottom - h) / 2), w, h, SWP_NOZORDER);
    ShowWindow(hwnd_, SW_SHOW);
    SetForegroundWindow(hwnd_);
    if (!focus_) SetFocus(GetNextDlgTabItem(hwnd_, nullptr, FALSE));
}

void Dialog::front() {
    if (IsIconic(hwnd_)) ShowWindow(hwnd_, SW_RESTORE);
    SetForegroundWindow(hwnd_);
}

void Dialog::rethemeAll() {
    for (Dialog* d : g_dialogs) d->retheme();
}

bool Dialog::handleMessage(MSG* msg) {
    for (Dialog* d : g_dialogs)
        if (IsDialogMessageW(d->hwnd_, msg)) return true;
    return false;
}

HWND Dialog::add(const wchar_t* cls, const wchar_t* text, DWORD style, int id, int x, int y, int w, int h,
                 DWORD exStyle) {
    // Ô nhập và danh sách: khung bo góc do cửa sổ vẽ thay cho viền lõm kiểu cũ
    const bool framed = (exStyle & WS_EX_CLIENTEDGE) && !theme().contrast;
    const RECT frame{px(x), px(y), px(x + w), px(y + h)};
    if (framed) {
        exStyle &= ~WS_EX_CLIENTEDGE;
        const bool edit = !lstrcmpiW(cls, L"EDIT");
        x += edit ? 8 : 2, w -= edit ? 10 : 4;   // thanh cuộn sát mép phải
        y += edit ? 6 : 2, h -= edit ? 12 : 4;
    }
    // Phím mũi tên chỉ đi giữa các mục điều hướng, nên mỗi ô khác là một nhóm riêng
    if (lstrcmpiW(cls, L"BUTTON") || (style & BS_TYPEMASK) != BS_AUTORADIOBUTTON) style |= WS_GROUP;
    HWND c = CreateWindowExW(exStyle, cls, text, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style, px(x), px(y),
                             px(w), px(h), hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), nullptr,
                             nullptr);
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font_), FALSE);
    if (framed) cards_.push_back({frame, 1, 0, -1, c});
    if (!lstrcmpiW(cls, L"EDIT") && (style & ES_MULTILINE)) {
        SetWindowSubclass(c, wordProc, 2, 0);
        SendMessageW(c, EM_SETWORDBREAKPROC, 0, reinterpret_cast<LPARAM>(static_cast<EDITWORDBREAKPROCW>(breakAtSpaces)));
    }
    return c;
}

// Chiều cao của ô chọn chỉ đổi được qua chiều cao phần chữ
void Dialog::fitCombo(HWND combo, int height) {
    RECT r;
    SetWindowLongPtrW(combo, GWLP_USERDATA, height);   // đổi theme làm mất chiều cao, retheme() đặt lại
    SendMessageW(combo, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), height);
    GetWindowRect(combo, &r);
    SendMessageW(combo, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), 2 * height - (r.bottom - r.top));
    SendMessageW(combo, CB_SETITEMHEIGHT, 0, px(24));
}

HWND Dialog::label(const wchar_t* text, int x, int y, int w, int h) {
    return add(L"STATIC", text, SS_NOPREFIX, -1, x, y, w, h);
}
HWND Dialog::button(const wchar_t* text, int id, int x, int y, int w, bool isDefault, int h) {
    HWND c = add(L"BUTTON", text, WS_TABSTOP | (isDefault ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON), id, x, y, w, h);
    if (isDefault) setLook(c, kAccentButton);
    return c;
}
HWND Dialog::check(const wchar_t* text, int id, int x, int y, int w) {
    return add(L"BUTTON", text, WS_TABSTOP | BS_AUTOCHECKBOX, id, x, y, w, 22);
}
HWND Dialog::combo(int id, int x, int y, int w, int h) {
    HWND c = add(L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS, id, x, y, w, 420);
    fitCombo(c, px(h));
    SetWindowSubclass(c, comboProc, 1, reinterpret_cast<DWORD_PTR>(this));
    return c;
}
// Chữ gợi ý có sẵn của Windows gần như không đọc được trên nền tối, nên tự vẽ
void Dialog::hint(HWND edit, const wchar_t* text) {
    SetWindowSubclass(edit, [](HWND h, UINT msg, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR text) -> LRESULT {
        const LRESULT result = DefSubclassProc(h, msg, w, l);
        if ((msg == WM_PAINT || msg == WM_PRINTCLIENT) && !GetWindowTextLengthW(h)) {
            HDC dc = msg == WM_PAINT ? GetDC(h) : reinterpret_cast<HDC>(w);
            RECT r;
            SendMessageW(h, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&r));
            HGDIOBJ old = SelectObject(dc, reinterpret_cast<HFONT>(SendMessageW(h, WM_GETFONT, 0, 0)));
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, theme().dim);
            DrawTextW(dc, reinterpret_cast<const wchar_t*>(text), -1, &r, DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
            SelectObject(dc, old);
            if (msg == WM_PAINT) ReleaseDC(h, dc);
        }
        if (msg == WM_CHAR || msg == WM_KEYDOWN || msg == WM_SETTEXT) InvalidateRect(h, nullptr, TRUE);
        return result;
    }, 1, reinterpret_cast<DWORD_PTR>(text));
}
void Dialog::tip(HWND control, const wchar_t* text) {
    if (!tips_) {
        INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_BAR_CLASSES};
        InitCommonControlsEx(&icc);
        tips_ = CreateWindowExW(0, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP, CW_USEDEFAULT, CW_USEDEFAULT,
                                CW_USEDEFAULT, CW_USEDEFAULT, hwnd_, nullptr, nullptr, nullptr);
        SendMessageW(tips_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), FALSE);
        SendMessageW(tips_, TTM_SETMAXTIPWIDTH, 0, px(340));
        SendMessageW(tips_, TTM_SETDELAYTIME, TTDT_AUTOPOP, 30000);   // đủ lâu để đọc hết
        const RECT margin{px(6), px(4), px(6), px(4)};
        SendMessageW(tips_, TTM_SETMARGIN, 0, reinterpret_cast<LPARAM>(&margin));
    }
    // Nhãn thường để chuột đi xuyên qua, phải bật SS_NOTIFY mới nhận được
    if (isClass(control, L"STATIC")) SetWindowLongPtrW(control, GWL_STYLE, GetWindowLongPtrW(control, GWL_STYLE) | SS_NOTIFY);
    TTTOOLINFOW t{sizeof(t)};
    t.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    t.hwnd = hwnd_;
    t.uId = reinterpret_cast<UINT_PTR>(control);
    t.lpszText = const_cast<wchar_t*>(text);
    SendMessageW(tips_, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&t));
    COMBOBOXINFO info{sizeof(info)};   // ô chọn gõ được: phần gõ là một cửa sổ con
    if (isClass(control, L"COMBOBOX") && GetComboBoxInfo(control, &info) && info.hwndItem && info.hwndItem != control) {
        t.uId = reinterpret_cast<UINT_PTR>(info.hwndItem);
        SendMessageW(tips_, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&t));
    }
}
HWND Dialog::toggle(const wchar_t* text, int id, int x, int y, int w, int h) {
    HWND c = add(L"BUTTON", text, WS_TABSTOP | BS_AUTOCHECKBOX, id, x, y, w, h);
    setLook(c, kSwitch);
    return c;
}
HWND Dialog::segment(const wchar_t* text, int id, int x, int y, int w, int h, bool first) {
    HWND c = add(L"BUTTON", text, BS_AUTORADIOBUTTON | (first ? WS_GROUP : 0), id, x, y, w, h);
    setLook(c, kSegment);
    return c;
}
HWND Dialog::swatch(const wchar_t* text, int id, int x, int y, int w, int h, COLORREF color, bool radio, bool first) {
    HWND c = add(L"BUTTON", text, radio ? BS_AUTORADIOBUTTON | (first ? WS_GROUP : 0) : WS_TABSTOP | BS_PUSHBUTTON, id, x, y, w, h);
    setLook(c, kSwatch, color);
    return c;
}
HWND Dialog::keyBox(int id, int x, int y, int w, int h, bool single) {
    HWND c = add(L"BUTTON", L"", WS_TABSTOP | BS_PUSHBUTTON, id, x, y, w, h);
    setLook(c, kKeyBox);
    keys_[id] = {0, single, false, {}};
    SetWindowSubclass(c, keyProc, static_cast<UINT_PTR>(id), reinterpret_cast<DWORD_PTR>(this));
    setKey(id, 0);
    return c;
}
void Dialog::setKey(int id, int code) {
    keys_.at(id).code = code;
    SetWindowTextW(item(id), code ? hotkeyName(code).c_str() : T(L"Không", L"None"));
}
void Dialog::record(int id, bool on) {
    KeyBox& k = keys_.at(id);
    if (k.recording == on) return;
    k.recording = on;
    k.chord.cancel();
    if (on) {
        SetFocus(item(id));
        SetWindowTextW(item(id), k.single ? T(L"Bấm một phím...", L"Press a key...") : T(L"Bấm tổ hợp phím...", L"Press the keys..."));
    } else {
        setKey(id, k.code);
    }
    recordingKey(on);
}
// Phím bấm khi ô đang chờ. Trả về false nếu ô không chờ phím.
bool Dialog::recordKey(int id, UINT msg, UINT vk) {
    KeyBox& k = keys_.at(id);
    if (!k.recording) return false;
    UINT held = 0;
    for (const UINT m : {VK_CONTROL, VK_SHIFT, VK_MENU, VK_LWIN, VK_RWIN})
        if (GetKeyState(static_cast<int>(m)) < 0) held |= modifierOf(m);
    const UINT self = modifierOf(vk);
    int code = -1;
    if (msg == WM_KEYUP || msg == WM_SYSKEYUP) {
        if (const UINT chord = k.chord.release(self)) code = packHotkey(chord, 0);
    } else {
        k.chord.press(held & ~self, self);
        if (!self) code = packHotkey(held, vk);
    }
    if (code < 0) return true;
    if (!held && (vk == VK_BACK || vk == VK_DELETE)) {   // bỏ phím tắt
        k.code = 0;
    } else if (hotkeyAllowed(code, k.single)) {
        k.code = code;
    } else if (code != VK_ESCAPE) {   // Esc: thôi, giữ phím cũ
        MessageBeep(MB_ICONWARNING);
        return true;
    }
    record(id, false);
    return true;
}
LRESULT CALLBACK Dialog::keyProc(HWND h, UINT msg, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data) {
    auto* self = reinterpret_cast<Dialog*>(data);
    const int box = static_cast<int>(id);
    switch (msg) {
        case WM_GETDLGCODE:
            if (self->keys_.at(box).recording) return DLGC_WANTALLKEYS | DLGC_WANTMESSAGE;
            break;
        case WM_KEYDOWN: case WM_SYSKEYDOWN: case WM_KEYUP: case WM_SYSKEYUP:
            if (self->recordKey(box, msg, static_cast<UINT>(w))) return 0;
            break;
        case WM_CHAR: case WM_SYSCHAR:
            if (self->keys_.at(box).recording) return 0;
            break;
        case WM_KILLFOCUS: self->record(box, false); break;
        case WM_NCDESTROY:
            self->record(box, false);
            RemoveWindowSubclass(h, keyProc, id);
    }
    return DefSubclassProc(h, msg, w, l);
}
void Dialog::setSwatch(int id, COLORREF color) {
    setLook(item(id), kSwatch, color);
    InvalidateRect(item(id), nullptr, FALSE);
}
HWND Dialog::navItem(const wchar_t* text, wchar_t icon, int id, int x, int y, int w) {
    HWND c = add(L"BUTTON", text, BS_AUTORADIOBUTTON, id, x, y, w, 34);
    setLook(c, kNav, icon);
    return c;
}
void Dialog::card(int x, int y, int w, int rows, int rowHeight, int page) {
    cards_.push_back({{px(x), px(y), px(x + w), px(y + rows * rowHeight)}, rows, px(rowHeight), page, nullptr});
}

COLORREF Dialog::backOf(HWND control) const {
    RECT r;
    GetWindowRect(control, &r);
    MapWindowPoints(nullptr, hwnd_, reinterpret_cast<POINT*>(&r), 2);
    const POINT p{(r.left + r.right) / 2, (r.top + r.bottom) / 2};
    for (const Card& c : cards_)
        if ((c.page < 0 || c.page == page_) && !c.owner && PtInRect(&c.r, p)) return theme().card;
    return theme().back;
}

void Dialog::paint(HDC dc) {
    RECT all;
    GetClientRect(hwnd_, &all);
    const Theme& t = theme();
    Canvas canvas(dc, all, t.back);
    for (const Card& c : cards_) {
        if (c.page >= 0 && c.page != page_) continue;
        if (c.owner) {
            const bool focus = GetFocus() == c.owner && isClass(c.owner, L"EDIT");
            canvas.round(c.r, static_cast<float>(px(4)), t.control, focus ? t.accent : t.controlBorder, focus ? static_cast<float>(px(2)) : 1);
            continue;
        }
        canvas.round(c.r, static_cast<float>(px(6)), t.card, t.border);
        for (int i = 1; i < c.rows; ++i) {
            RECT line{c.r.left + 1, c.r.top + i * c.rowHeight, c.r.right - 1, c.r.top + i * c.rowHeight + 1};
            FillRect(canvas.dc(), &line, themeBrush(t.line));
        }
    }
}

void Dialog::drawButton(const NMCUSTOMDRAW& d) {
    const HWND h = d.hdr.hwndFrom;
    const LONG_PTR data = GetWindowLongPtrW(h, GWLP_USERDATA);
    const Look look = static_cast<Look>(data & 0xFF);
    const LONG_PTR type = GetWindowLongPtrW(h, GWL_STYLE) & BS_TYPEMASK;
    const bool enabled = IsWindowEnabled(h) != FALSE, hot = enabled && (d.uItemState & CDIS_HOT),
               down = enabled && (d.uItemState & CDIS_SELECTED), on = SendMessageW(h, BM_GETCHECK, 0, 0) == BST_CHECKED;
    const Theme& t = theme();
    auto mix = [](COLORREF a, COLORREF b, int percent) {   // percent phần của b
        auto m = [&](int x, int y) { return (x * (100 - percent) + y * percent) / 100; };
        return RGB(m(GetRValue(a), GetRValue(b)), m(GetGValue(a), GetGValue(b)), m(GetBValue(a), GetBValue(b)));
    };
    RECT r;
    GetClientRect(h, &r);
    const COLORREF back = backOf(h);
    Canvas canvas(d.hdc, r, back);
    const std::wstring caption = [&] {
        std::wstring s(GetWindowTextLengthW(h) + 1, L'\0');
        s.resize(GetWindowTextW(h, s.data(), static_cast<int>(s.size())));
        return s;
    }();
    const COLORREF ink = enabled ? t.text : t.disabled;
    const COLORREF accent = !enabled ? t.disabled : down ? mix(t.accent, back, 20) : hot ? mix(t.accent, back, 10) : t.accent;
    const UINT left = DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX;
    const float corner = static_cast<float>(px(4));

    if (look == kSwitch) {
        const int w = px(36), ht = px(18), y = (r.bottom - ht) / 2;
        const RECT track{r.right - w, y, r.right, y + ht};
        if (on) canvas.round(track, ht / 2.0f, accent, accent);
        else canvas.round(track, ht / 2.0f, hot ? mix(back, t.text, 6) : back, enabled ? t.strong : t.disabled);
        const int knob = px(hot ? 12 : 10), gap = (ht - knob) / 2, x = on ? track.right - gap - knob : track.left + gap;
        const COLORREF dot = on ? t.onAccent : enabled ? t.dim : t.disabled;
        canvas.round({x, y + gap, x + knob, y + gap + knob}, knob / 2.0f, dot, dot);
        canvas.text(caption.c_str(), {0, 0, track.left - px(8), r.bottom}, font_, ink, left);
    } else if (look == kSegment) {
        const COLORREF fill = on ? accent : down ? t.controlDown : hot ? mix(back, t.text, 6) : back;
        canvas.round(r, corner, fill, fill);
        canvas.text(caption.c_str(), r, font_, on ? t.onAccent : ink, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
    } else if (look == kSwatch) {
        const COLORREF color = static_cast<COLORREF>(data >> 8 & 0xFFFFFF);
        if (on) canvas.round(r, static_cast<float>(px(6)), back, t.text, static_cast<float>(px(2)));
        const RECT inner = type == BS_AUTORADIOBUTTON ? inset(r, px(4), px(4)) : inset(r, 1, 1);
        canvas.round(inner, corner, color, hot ? t.text : t.controlBorder);
        if (type == BS_AUTORADIOBUTTON && !caption.empty() && caption.back() == L'.')   // bấm vào sẽ mở bảng chọn màu
            canvas.text(L"+", inner, bold_, (GetRValue(color) * 3 + GetGValue(color) * 6 + GetBValue(color)) / 10 > 160 ? RGB(0, 0, 0) : RGB(255, 255, 255),
                        DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
    } else if (look == kNav) {
        const COLORREF fill = on ? mix(back, t.text, hot ? 7 : 5) : down ? mix(back, t.text, 3) : hot ? mix(back, t.text, 4) : back;
        canvas.round(r, corner, fill, fill);
        if (on) {
            const int bar = px(16), y = (r.bottom - bar) / 2;
            canvas.round({0, y, px(3), y + bar}, px(3) / 2.0f, t.accent, t.accent);
        }
        const wchar_t icon[] = {static_cast<wchar_t>(data >> 8), 0};
        canvas.text(icon, {px(12), 0, px(32), r.bottom}, icons_, ink, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
        canvas.text(caption.c_str(), {px(40), 0, r.right - px(4), r.bottom}, font_, ink, left);
    } else if (look == kKeyBox) {
        const auto key = keys_.find(GetDlgCtrlID(h));
        const bool waiting = key != keys_.end() && key->second.recording, none = key != keys_.end() && !key->second.code;
        canvas.round(r, corner, down ? t.controlDown : hot ? t.controlHot : t.control, waiting ? t.accent : t.controlBorder,
                     waiting ? static_cast<float>(px(2)) : 1);
        canvas.text(caption.c_str(), {px(10), 0, r.right - px(28), r.bottom}, font_, waiting || none ? t.dim : ink, left);
        LOGFONTW f{};
        GetObjectW(icons_, sizeof(f), &f);
        f.lfHeight = -px(12);
        HFONT pen = CreateFontIndirectW(&f);
        canvas.text(L"\uE70F", {r.right - px(28), 0, r.right - px(4), r.bottom}, pen, t.dim, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
        DeleteObject(pen);
    } else if (type == BS_AUTOCHECKBOX) {
        const int box = px(18), y = (r.bottom - box) / 2;
        const RECT square{0, y, box, y + box};
        if (on) canvas.round(square, corner, accent, accent);
        else canvas.round(square, corner, hot ? mix(back, t.text, 6) : t.control, enabled ? t.strong : t.disabled);
        if (on) {
            LOGFONTW f{};
            GetObjectW(icons_, sizeof(f), &f);
            f.lfHeight = -px(12);
            HFONT tick = CreateFontIndirectW(&f);
            canvas.text(L"\uE73E", square, tick, t.onAccent, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
            DeleteObject(tick);
        }
        canvas.text(caption.c_str(), {box + px(8), 0, r.right, r.bottom}, font_, ink, left);
    } else {
        const bool primary = look == kAccentButton;
        const COLORREF fill = primary ? accent : !enabled ? back : down ? t.controlDown : hot ? t.controlHot : t.control;
        canvas.round(r, corner, fill, primary ? fill : t.controlBorder);
        canvas.text(caption.c_str(), r, font_, primary ? (enabled ? t.onAccent : back) : down ? t.dim : ink,
                    DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
    }
    if (showsFocus(h)) {   // viền khi đi bằng phím Tab
        const RECT ring = look == kSwitch || type == BS_AUTOCHECKBOX ? inset(r, 0, px(3)) : r;
        HBRUSH none = static_cast<HBRUSH>(GetStockObject(NULL_BRUSH));
        HPEN pen = CreatePen(PS_INSIDEFRAME, px(2), t.text);
        HGDIOBJ oldBrush = SelectObject(canvas.dc(), none), oldPen = SelectObject(canvas.dc(), pen);
        RoundRect(canvas.dc(), ring.left, ring.top, ring.right, ring.bottom, px(8), px(8));
        SelectObject(canvas.dc(), oldBrush);
        SelectObject(canvas.dc(), oldPen);
        DeleteObject(pen);
    }
}

void Dialog::drawCombo(HWND combo, HDC dc) const {
    const Theme& t = theme();
    RECT r;
    GetClientRect(combo, &r);
    POINT p;
    GetCursorPos(&p);
    const bool enabled = IsWindowEnabled(combo) != FALSE, open = SendMessageW(combo, CB_GETDROPPEDSTATE, 0, 0) != 0,
               hot = enabled && WindowFromPoint(p) == combo;
    Canvas canvas(dc, r, backOf(combo));
    const bool focus = showsFocus(combo);
    canvas.round(r, static_cast<float>(px(4)), !enabled ? t.back : open ? t.controlDown : hot ? t.controlHot : t.control,
                 focus ? t.text : t.controlBorder, focus ? static_cast<float>(px(2)) : 1);
    std::wstring s(GetWindowTextLengthW(combo) + 1, L'\0');
    s.resize(GetWindowTextW(combo, s.data(), static_cast<int>(s.size())));
    canvas.text(s.c_str(), {px(10), 0, r.right - px(28), r.bottom}, font_, enabled ? t.text : t.disabled,
                DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
    LOGFONTW f{};
    GetObjectW(icons_, sizeof(f), &f);
    f.lfHeight = -px(10);
    HFONT chevron = CreateFontIndirectW(&f);
    canvas.text(L"\uE70D", {r.right - px(28), 0, r.right - px(4), r.bottom}, chevron, enabled ? t.dim : t.disabled,
                DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
    DeleteObject(chevron);
}

void Dialog::drawChosen(Canvas& canvas, const RECT& r) const {
    const Theme& t = theme();
    const COLORREF fill = t.dark ? RGB(0x4A, 0x4A, 0x4A) : RGB(0xEB, 0xEB, 0xEB);
    canvas.round(inset(r, px(3), px(1)), static_cast<float>(px(4)), fill, fill);
    const int middle = (r.top + r.bottom) / 2;
    canvas.round({r.left + px(3), middle - px(7), r.left + px(6), middle + px(7)}, px(3) / 2.0f, t.accent, t.accent);
}

// Một dòng trong danh sách xổ xuống
void Dialog::drawItem(const DRAWITEMSTRUCT& d) const {
    if (d.itemID == static_cast<UINT>(-1)) return;
    if (d.CtlType == ODT_LISTBOX) return drawRow(d);
    const Theme& t = theme();
    const bool chosen = (d.itemState & ODS_SELECTED) != 0, field = (d.itemState & ODS_COMBOBOXEDIT) != 0;
    Canvas canvas(d.hDC, d.rcItem, t.contrast && chosen ? t.accent : t.control);
    if (chosen && !t.contrast) {
        drawChosen(canvas, d.rcItem);
    }
    std::wstring s(SendMessageW(d.hwndItem, CB_GETLBTEXTLEN, d.itemID, 0) + 1, L'\0');
    SendMessageW(d.hwndItem, CB_GETLBTEXT, d.itemID, reinterpret_cast<LPARAM>(s.data()));
    RECT r = d.rcItem;
    r.left += px(field ? 4 : 12);
    canvas.text(s.c_str(), r, font_, t.contrast && chosen ? t.onAccent : (d.itemState & ODS_DISABLED) ? t.disabled : t.text,
                DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
}

LRESULT CALLBACK Dialog::comboProc(HWND h, UINT msg, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR self) {
    if (theme().contrast) return DefSubclassProc(h, msg, w, l);
    switch (msg) {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            reinterpret_cast<Dialog*>(self)->drawCombo(h, dc);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_PRINTCLIENT:
            reinterpret_cast<Dialog*>(self)->drawCombo(h, reinterpret_cast<HDC>(w));
            return 0;
        // Windows tự vẽ lại ô ở các lúc này, nên vẽ đè theo kiểu của mình
        case WM_MOUSEMOVE: case WM_MOUSELEAVE: case WM_SETFOCUS: case WM_KILLFOCUS: case WM_ENABLE: case WM_LBUTTONDOWN:
        case WM_LBUTTONUP: case CB_SETCURSEL: case CB_SHOWDROPDOWN: case WM_KEYDOWN: case WM_MOUSEWHEEL: case WM_UPDATEUISTATE:
        case WM_COMMAND: case WM_CAPTURECHANGED: {
            const LRESULT result = DefSubclassProc(h, msg, w, l);
            RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | (msg == WM_MOUSEMOVE ? 0 : RDW_UPDATENOW));
            return result;
        }
        case WM_NCDESTROY: RemoveWindowSubclass(h, comboProc, 1);
    }
    return DefSubclassProc(h, msg, w, l);
}

// Tên cột của danh sách trên nền tối
LRESULT CALLBACK Dialog::listProc(HWND h, UINT msg, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
    if (msg == WM_NOTIFY && theme().dark) {
        auto* d = reinterpret_cast<NMCUSTOMDRAW*>(l);
        if (d->hdr.code == NM_CUSTOMDRAW && d->hdr.hwndFrom == ListView_GetHeader(h)) {
            if (d->dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
            if (d->dwDrawStage == CDDS_ITEMPREPAINT) {
                SetTextColor(d->hdc, theme().text);
                return CDRF_DODEFAULT;
            }
        }
    }
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(h, listProc, 1);
    return DefSubclassProc(h, msg, w, l);
}

void Dialog::retheme() {
    const Theme& t = theme();
    themeWindow(hwnd_);
    if (tips_) SetWindowTheme(tips_, t.dark ? L"DarkMode_Explorer" : nullptr, nullptr);
    for (HWND c = GetWindow(hwnd_, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) {
        if (isClass(c, WC_LISTVIEWW)) {
            themeControl(c);
            SetWindowTheme(ListView_GetHeader(c), t.dark ? L"DarkMode_ItemsView" : L"ItemsView", nullptr);
            ListView_SetBkColor(c, t.control);
            ListView_SetTextBkColor(c, t.control);
            ListView_SetTextColor(c, t.text);
            SetWindowSubclass(c, listProc, 1, 0);
        } else if (isClass(c, L"EDIT") || isClass(c, L"LISTBOX")) {
            themeControl(c);
        } else if (isClass(c, L"COMBOBOX")) {
            COMBOBOXINFO info{sizeof(info)};
            if (GetComboBoxInfo(c, &info)) themeControl(info.hwndList);
            SetWindowTheme(c, t.dark ? L"DarkMode_CFD" : L"CFD", nullptr);
            if (const LONG_PTR height = GetWindowLongPtrW(c, GWLP_USERDATA)) fitCombo(c, static_cast<int>(height));
        }
    }
    RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

std::wstring Dialog::text(int id) const {
    std::wstring s(GetWindowTextLengthW(item(id)) + 1, L'\0');
    s.resize(GetWindowTextW(item(id), s.data(), static_cast<int>(s.size())));
    return s;
}

void Dialog::warn(const std::wstring& message) { MessageBoxW(hwnd_, message.c_str(), L"LTAKey", MB_ICONWARNING); }

LRESULT CALLBACK Dialog::proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_NCCREATE) {
        auto* self = static_cast<Dialog*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        g_dialogs.push_back(self);
    }
    auto* self = reinterpret_cast<Dialog*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!self) return DefWindowProcW(hwnd, msg, wParam, lParam);
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            self->paint(BeginPaint(hwnd, &ps));
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_PRINTCLIENT:
            self->paint(reinterpret_cast<HDC>(wParam));
            return 0;
        case WM_VKEYTOITEM:
            self->listKey(LOWORD(wParam));
            return -1;   // vẫn để danh sách xử lý phím
        case WM_DRAWITEM:
            self->drawItem(*reinterpret_cast<const DRAWITEMSTRUCT*>(lParam));
            return TRUE;
        case WM_SETTINGCHANGE:
        case WM_SYSCOLORCHANGE:
            if (msg == WM_SYSCOLORCHANGE || (lParam && !wcscmp(reinterpret_cast<const wchar_t*>(lParam), L"ImmersiveColorSet"))) {
                reloadTheme();
                self->retheme();
            }
            return 0;
        case WM_COMMAND:
            if (lParam && (HIWORD(wParam) == EN_SETFOCUS || HIWORD(wParam) == EN_KILLFOCUS) &&
                isClass(reinterpret_cast<HWND>(lParam), L"EDIT"))
                InvalidateRect(hwnd, nullptr, FALSE);   // viền của ô đang nhập
            if (lParam && HIWORD(wParam) == BN_CLICKED)
                if (const auto key = self->keys_.find(LOWORD(wParam)); key != self->keys_.end()) {
                    self->record(key->first, !key->second.recording);
                    return 0;
                }
            self->command(LOWORD(wParam), HIWORD(wParam));
            return 0;
        case WM_NOTIFY:
        {
            auto* n = reinterpret_cast<NMHDR*>(lParam);
            if (n->code == NM_CUSTOMDRAW && !theme().contrast && isClass(n->hwndFrom, L"BUTTON")) {
                auto* d = reinterpret_cast<NMCUSTOMDRAW*>(lParam);
                if (d->dwDrawStage != CDDS_PREPAINT) return CDRF_DODEFAULT;
                self->drawButton(*d);
                return CDRF_SKIPDEFAULT;
            }
            self->notify(n);
            return 0;
        }
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN: {
            const HWND control = reinterpret_cast<HWND>(lParam);
            const bool field = msg == WM_CTLCOLOREDIT || msg == WM_CTLCOLORLISTBOX || isClass(control, L"EDIT");
            const COLORREF back = field ? theme().control : self->backOf(control);
            SetBkColor(reinterpret_cast<HDC>(wParam), back);
            SetTextColor(reinterpret_cast<HDC>(wParam), theme().text);
            return reinterpret_cast<LRESULT>(themeBrush(back));
        }
        case WM_ACTIVATE:   // nhớ ô đang nhập khi chuyển sang cửa sổ khác rồi quay lại
            if (LOWORD(wParam) == WA_INACTIVE) {
                HWND focus = GetFocus();
                if (focus && IsChild(hwnd, focus)) self->focus_ = focus;
            } else if (self->focus_ && !HIWORD(wParam)) {
                SetFocus(self->focus_);
            }
            return 0;
        case WM_HELP:
            self->help();
            return TRUE;
        case kPosted:
            self->posted(wParam, lParam);
            return 0;
        case WM_NCDESTROY:
            g_dialogs.erase(std::remove(g_dialogs.begin(), g_dialogs.end(), self), g_dialogs.end());
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            delete self;
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

namespace {

class TextEditor : public Dialog {
public:
    TextEditor(std::wstring hint, std::wstring text, SaveText save)
        : hint_(std::move(hint)), text_(std::move(text)), save_(std::move(save)) { current = this; }
    ~TextEditor() override { current = nullptr; }
    static TextEditor* current;

private:
    enum { kEdit = 100 };
    void build() override {
        // Lời hướng dẫn dài ngắn khác nhau, ô sửa lấy phần còn lại
        RECT r{0, 0, px(488), 0};
        HDC dc = GetDC(hwnd_);
        HGDIOBJ old = SelectObject(dc, font_);
        DrawTextW(dc, hint_.c_str(), -1, &r, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
        SelectObject(dc, old);
        ReleaseDC(hwnd_, dc);
        const int hint = MulDiv(r.bottom, 96, px(96)) + 2, top = 8 + hint + 10;
        HWND edit = add(L"EDIT", L"",
                        WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL, kEdit, 16, top, 488,
                        344 - top, WS_EX_CLIENTEDGE);
        SendMessageW(edit, EM_SETLIMITTEXT, 0, 0);
        SetWindowTextW(edit, text_.c_str());
        label(hint_.c_str(), 16, 8, 488, hint);
        button(T(L"Lưu", L"Save"), IDOK, 312, 356, 92, true);
        button(T(L"Huỷ", L"Cancel"), IDCANCEL, 412, 356, 92);
    }
    void command(int id, int) override {
        if (id == IDCANCEL) return close();
        if (id != IDOK) return;
        int bad = 0;
        std::wstring error = save_(text(kEdit), bad);
        if (error.empty()) return close();
        if (bad > 0) {
            int from = static_cast<int>(SendMessageW(item(kEdit), EM_LINEINDEX, bad - 1, 0));
            int len = static_cast<int>(SendMessageW(item(kEdit), EM_LINELENGTH, from, 0));
            SendMessageW(item(kEdit), EM_SETSEL, from, from + len);
            SendMessageW(item(kEdit), EM_SCROLLCARET, 0, 0);
        }
        SetFocus(item(kEdit));
        warn(error);
    }
    std::wstring hint_, text_;
    SaveText save_;
};
TextEditor* TextEditor::current = nullptr;

}  // namespace

void showTextEditor(HINSTANCE instance, const std::wstring& title, const std::wstring& hint,
                    const std::wstring& text, SaveText save) {
    if (TextEditor::current) return TextEditor::current->front();
    (new TextEditor(hint, text, std::move(save)))->open(instance, title.c_str(), 520, 400);
}

bool textEditorOpen() { return TextEditor::current != nullptr; }
