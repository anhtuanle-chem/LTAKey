#include "ui.h"

#include <algorithm>
#include <utility>
#include <vector>

#include "tray.h"

namespace {
bool g_english = false;
std::vector<Dialog*> g_dialogs;
constexpr wchar_t kClass[] = L"VietKeyDialog";
}  // namespace

void setEnglishUi(bool on) { g_english = on; }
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
}

void Dialog::open(HINSTANCE instance, const wchar_t* title, int width, int height) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    static const HICON icon = makeLetterIcon(L'V', RGB(0xC8, 0x28, 0x3C), 32);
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
    NONCLIENTMETRICSW m{};
    m.cbSize = sizeof(m);
    SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(m), &m, 0, dpi);
    font_ = CreateFontIndirectW(&m.lfMessageFont);
    m.lfMessageFont.lfWeight = FW_SEMIBOLD;
    bold_ = CreateFontIndirectW(&m.lfMessageFont);
    build();

    RECT r{0, 0, px(width), px(height)}, work{};
    AdjustWindowRectExForDpi(&r, style, FALSE, WS_EX_CONTROLPARENT, dpi);
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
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

bool Dialog::handleMessage(MSG* msg) {
    for (Dialog* d : g_dialogs)
        if (IsDialogMessageW(d->hwnd_, msg)) return true;
    return false;
}

HWND Dialog::add(const wchar_t* cls, const wchar_t* text, DWORD style, int id, int x, int y, int w, int h,
                 DWORD exStyle) {
    HWND c = CreateWindowExW(exStyle, cls, text, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style, px(x), px(y),
                             px(w), px(h), hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), nullptr,
                             nullptr);
    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font_), FALSE);
    return c;
}

HWND Dialog::label(const wchar_t* text, int x, int y, int w, int h) {
    return add(L"STATIC", text, SS_NOPREFIX, -1, x, y, w, h);
}
HWND Dialog::button(const wchar_t* text, int id, int x, int y, int w, bool isDefault) {
    return add(L"BUTTON", text, WS_TABSTOP | (isDefault ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON), id, x, y, w, 28);
}
HWND Dialog::check(const wchar_t* text, int id, int x, int y, int w) {
    return add(L"BUTTON", text, WS_TABSTOP | BS_AUTOCHECKBOX, id, x, y, w, 22);
}
HWND Dialog::combo(int id, int x, int y, int w) {
    return add(L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, id, x, y, w, 420);
}

std::wstring Dialog::text(int id) const {
    std::wstring s(GetWindowTextLengthW(item(id)) + 1, L'\0');
    s.resize(GetWindowTextW(item(id), s.data(), static_cast<int>(s.size())));
    return s;
}

void Dialog::warn(const std::wstring& message) { MessageBoxW(hwnd_, message.c_str(), L"VietKey", MB_ICONWARNING); }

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
        case WM_COMMAND:
            self->command(LOWORD(wParam), HIWORD(wParam));
            return 0;
        case WM_NOTIFY:
            self->notify(reinterpret_cast<NMHDR*>(lParam));
            return 0;
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
            SetBkColor(reinterpret_cast<HDC>(wParam), GetSysColor(COLOR_WINDOW));
            SetTextColor(reinterpret_cast<HDC>(wParam), GetSysColor(COLOR_WINDOWTEXT));
            return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
        case WM_ACTIVATE:   // nhớ ô đang nhập khi chuyển sang cửa sổ khác rồi quay lại
            if (LOWORD(wParam) == WA_INACTIVE) {
                HWND focus = GetFocus();
                if (focus && IsChild(hwnd, focus)) self->focus_ = focus;
            } else if (self->focus_ && !HIWORD(wParam)) {
                SetFocus(self->focus_);
            }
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
        HWND edit = add(L"EDIT", L"",
                        WS_TABSTOP | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL |
                            ES_AUTOHSCROLL, kEdit, 16, 96, 528, 300, WS_EX_CLIENTEDGE);
        SendMessageW(edit, EM_SETLIMITTEXT, 0, 0);
        SetWindowTextW(edit, text_.c_str());
        label(hint_.c_str(), 16, 12, 528, 80);
        button(T(L"Lưu", L"Save"), IDOK, 350, 410, 92, true);
        button(T(L"Huỷ", L"Cancel"), IDCANCEL, 452, 410, 92);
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
    (new TextEditor(hint, text, std::move(save)))->open(instance, title.c_str(), 560, 452);
}

bool textEditorOpen() { return TextEditor::current != nullptr; }
