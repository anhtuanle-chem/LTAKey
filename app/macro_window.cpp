#include "macro_window.h"

#include <commctrl.h>
#include <commdlg.h>

#include <algorithm>
#include <iterator>
#include <sstream>
#include <utility>
#include <vector>

#include "settings.h"
#include "theme.h"
#include "ui.h"

namespace {

using Macro = std::pair<std::wstring, std::wstring>;   // từ tắt, nội dung

class MacroWindow : public Dialog {
public:
    MacroWindow(const std::wstring& text, std::function<std::wstring(const std::wstring&)> save) : save_(std::move(save)) {
        merge(text, true);
        current = this;
    }
    ~MacroWindow() override { current = nullptr; }
    static MacroWindow* current;

private:
    enum { kShort = 100, kContent, kAdd, kRemove, kList, kImport, kCount };
    static constexpr int kLeft = 16, kWidth = 528, kColumn = 150;   // cột nội dung bắt đầu ở kLeft + kColumn

    // Đọc các dòng từ_tắt||nội_dung như bộ gõ đọc. Trả về số mục đọc được.
    int merge(const std::wstring& text, bool own) {
        std::wistringstream in(text);
        std::wstring line;
        int count = 0;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == L'\r') line.pop_back();
            const size_t sep = line.find(L"||");
            if (line.rfind(L"<<", 0) == 0 || sep == std::wstring::npos || sep == 0) {
                if (own && !line.empty()) notes_.push_back(line);   // giữ lại dòng ghi chú trong file
                continue;
            }
            set(line.substr(0, sep), line.substr(sep + 2));
            ++count;
        }
        return count;
    }
    int find(const std::wstring& key) const {
        for (int i = 0; i < static_cast<int>(macros_.size()); ++i)
            if (macros_[i].first == key) return i;
        return -1;
    }
    int set(const std::wstring& key, const std::wstring& content) {
        int i = find(key);
        if (i >= 0) macros_[i].second = content;
        else {
            i = static_cast<int>(macros_.size());
            macros_.push_back({key, content});
        }
        return i;
    }

    void build() override {
        label(T(L"Thay thế", L"Replace"), kLeft, 10, kColumn - 12);
        label(T(L"Bằng", L"With"), kLeft + kColumn, 10, 200);
        const DWORD edit = WS_TABSTOP | ES_AUTOHSCROLL;
        tip(add(L"EDIT", L"", edit, kShort, kLeft, 32, kColumn - 8, 30, WS_EX_CLIENTEDGE),
            T(L"Từ tắt bạn sẽ gõ, ví dụ vn.", L"The short form you will type, for example vn."));
        SendMessageW(add(L"EDIT", L"", edit, kContent, kLeft + kColumn, 32, kWidth - kColumn - 176, 30, WS_EX_CLIENTEDGE),
                     EM_SETLIMITTEXT, 0, 0);
        tip(kContent, T(L"Nội dung hiện ra. %dd/MM/yyyy% là ngày hôm nay, %HH:mm% là giờ, một dấu | là chỗ đặt con trỏ.",
                        L"The text that appears. %dd/MM/yyyy% is today's date, %HH:mm% the time, and one | sets the cursor."));
        button(T(L"Thêm", L"Add"), kAdd, kLeft + kWidth - 168, 32, 80, false, 30);
        button(T(L"Xoá", L"Remove"), kRemove, kLeft + kWidth - 80, 32, 80, false, 30);
        HWND list = add(L"LISTBOX", L"", WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS |
                        LBS_NOINTEGRALHEIGHT | LBS_WANTKEYBOARDINPUT, kList, kLeft, 72, kWidth, 256, WS_EX_CLIENTEDGE);
        SendMessageW(list, LB_SETITEMHEIGHT, 0, px(30));
        add(L"STATIC", L"", SS_NOPREFIX, kCount, kLeft, 336, kWidth, 20);
        tip(button(T(L"Tải từ file...", L"Load from file..."), kImport, kLeft, 364, 120),
            T(L"Đọc bảng gõ tắt từ một file khác, ví dụ file macro của UniKey.", L"Reads macros from another file, such as a UniKey macro file."));
        button(T(L"Lưu", L"Save"), IDOK, kLeft + kWidth - 192, 364, 92, true);
        button(T(L"Huỷ", L"Cancel"), IDCANCEL, kLeft + kWidth - 92, 364, 92);
        fill(-1);
    }

    void fill(int chosen) {
        HWND list = item(kList);
        SendMessageW(list, WM_SETREDRAW, FALSE, 0);
        SendMessageW(list, LB_RESETCONTENT, 0, 0);
        // Chuỗi của dòng là để phần mềm đọc màn hình, phần nhìn thấy do drawRow vẽ
        for (const Macro& m : macros_)
            SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>((m.first + L"  " + m.second).c_str()));
        SendMessageW(list, LB_SETCURSEL, chosen, 0);
        SendMessageW(list, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(list, nullptr, TRUE);
        SetWindowTextW(item(kCount), (std::to_wstring(macros_.size()) +
            T(L" mục. Trong nội dung: | là chỗ đặt con trỏ, %dd/MM/yyyy HH:mm% là ngày giờ.",
              L" items. In the content, | places the cursor and %dd/MM/yyyy HH:mm% is the time.")).c_str());
        update();
    }

    void drawRow(const DRAWITEMSTRUCT& d) const override {
        if (d.itemID >= macros_.size()) return;
        const Theme& t = theme();
        const bool chosen = (d.itemState & ODS_SELECTED) != 0;
        Canvas canvas(d.hDC, d.rcItem, t.contrast && chosen ? t.accent : t.control);
        const RECT& r = d.rcItem;
        if (chosen && !t.contrast) drawChosen(canvas, r);
        else {
            const RECT line{r.left + px(8), r.bottom - 1, r.right - px(8), r.bottom};
            FillRect(canvas.dc(), &line, themeBrush(t.line));
        }
        const COLORREF ink = t.contrast && chosen ? t.onAccent : t.text;
        const UINT format = DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX;
        const Macro& m = macros_[d.itemID];
        canvas.text(m.first.c_str(), {r.left + px(12), r.top, r.left + px(kColumn - 8), r.bottom}, bold_, ink, format);
        canvas.text(m.second.c_str(), {r.left + px(kColumn + 8), r.top, r.right - px(8), r.bottom}, font_, ink, format);
    }

    int row() const { return static_cast<int>(SendMessageW(item(kList), LB_GETCURSEL, 0, 0)); }
    void update() {
        const int found = find(text(kShort));
        SetWindowTextW(item(kAdd), found >= 0 ? T(L"Sửa", L"Change") : T(L"Thêm", L"Add"));
        EnableWindow(item(kAdd), pending());
        EnableWindow(item(kRemove), row() >= 0);
    }
    // Hai ô nhập có nội dung chưa đưa vào bảng
    bool pending() const {
        const std::wstring key = text(kShort), content = text(kContent);
        const int i = find(key);
        return !key.empty() && !content.empty() && (i < 0 || macros_[i].second != content);
    }

    bool commit() {
        const std::wstring key = text(kShort);
        if (key.find_first_of(L" \t") != std::wstring::npos || key.find(L"||") != std::wstring::npos || key.rfind(L"<<", 0) == 0) {
            warn(T(L"Từ tắt không được có dấu cách hoặc \"||\", và không bắt đầu bằng \"<<\".",
                   L"The shortcut cannot contain spaces or \"||\", or start with \"<<\"."));
            SetFocus(item(kShort));
            return false;
        }
        // Từ tắt kết thúc bằng | sẽ dính với dấu ngăn || khi đọc lại
        if (key.back() == L'|') {
            warn(T(L"Từ tắt không được kết thúc bằng \"|\".", L"The shortcut cannot end with \"|\"."));
            SetFocus(item(kShort));
            return false;
        }
        fill(set(key, text(kContent)));
        return true;
    }

    void remove() {
        const int i = row();
        if (i < 0) return;
        macros_.erase(macros_.begin() + i);
        const int next = (std::min)(i, static_cast<int>(macros_.size()) - 1);
        fill(next);
        show(next);
        if (!IsWindowEnabled(item(kRemove))) SetFocus(item(kShort));
    }
    void show(int i) {   // đưa dòng i lên hai ô nhập
        quiet_ = true;
        SetWindowTextW(item(kShort), i >= 0 ? macros_[i].first.c_str() : L"");
        SetWindowTextW(item(kContent), i >= 0 ? macros_[i].second.c_str() : L"");
        quiet_ = false;
        update();
    }

    void import() {
        wchar_t path[MAX_PATH] = L"";
        OPENFILENAMEW o{sizeof(o)};
        o.hwndOwner = hwnd_;
        o.lpstrFilter = L"*.txt\0*.txt\0*.*\0*.*\0";
        o.lpstrFile = path;
        o.nMaxFile = static_cast<DWORD>(std::size(path));
        o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;
        if (!GetOpenFileNameW(&o)) return;
        const int count = merge(readText(path), false);
        if (!count)
            return warn(T(L"File này không có dòng nào dạng từ_tắt||nội_dung.", L"This file has no shortcut||content lines."));
        fill(-1);
        show(-1);
    }

    std::wstring content() const {
        std::wstring out;
        for (const std::wstring& n : notes_) out += n + L"\r\n";
        for (const Macro& m : macros_) out += m.first + L"||" + m.second + L"\r\n";
        return out;
    }

    void command(int id, int code) override {
        switch (id) {
            case IDCANCEL: return close();
            case IDOK: {
                // Enter khi đang nhập là thêm vào bảng, bấm nút Lưu mới lưu và đóng
                const HWND focus = GetFocus();
                const bool typing = focus == item(kShort) || focus == item(kContent);
                if (pending() && !commit()) return;
                if (typing) {
                    show(-1);
                    SetFocus(item(kShort));
                    return;
                }
                const std::wstring error = save_(content());
                return error.empty() ? close() : warn(error);
            }
            case kAdd:
                if (code == BN_CLICKED && pending() && commit()) {
                    show(-1);
                    SetFocus(item(kShort));
                }
                return;
            case kRemove: return code == BN_CLICKED ? remove() : void();
            case kImport: return import();
            case kList:
                if (code == LBN_SELCHANGE) show(row());
                return;
            case kShort:
            case kContent:
                if (code != EN_CHANGE || quiet_) return;
                if (id == kShort) SendMessageW(item(kList), LB_SETCURSEL, find(text(kShort)), 0);
                return update();
        }
    }
    void listKey(int key) override {
        if (key == VK_DELETE) remove();
    }

    std::vector<Macro> macros_;
    std::vector<std::wstring> notes_;
    std::function<std::wstring(const std::wstring&)> save_;
    bool quiet_ = false;
};
MacroWindow* MacroWindow::current = nullptr;

}  // namespace

void showMacroWindow(HINSTANCE instance, const std::wstring& text, std::function<std::wstring(const std::wstring&)> save) {
    if (MacroWindow::current) return MacroWindow::current->front();
    (new MacroWindow(text, std::move(save)))->open(instance, T(L"Bảng gõ tắt", L"Macro table"), 560, 404);
}
