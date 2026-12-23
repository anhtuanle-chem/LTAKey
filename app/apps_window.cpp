#include "apps_window.h"

#include <commctrl.h>
#include <commdlg.h>

#include <algorithm>
#include <iterator>
#include <sstream>
#include <utility>

#include "settings.h"
#include "store_package.h"
#include "ui.h"

namespace {

class AppsWindow : public Dialog {
public:
    AppsWindow(const AppRules& rules, AppsActions a) : actions_(std::move(a)) {
        for (const auto& r : rules.all()) rows_.push_back(r);
        current = this;
    }
    ~AppsWindow() override { current = nullptr; }
    static AppsWindow* current;

private:
    enum { kList = 100, kName, kAdd, kBrowse, kRemove, kText, kTitle, kField = 200 };
    static constexpr int kFields = 7, kEngine = 5;   // kEngine: ô Cơ chế

    static const wchar_t* fieldName(int f) {
        switch (f) {
            case 0: return T(L"Tiếng Việt", L"Vietnamese");
            case 1: return T(L"Bảng mã", L"Charset");
            case 2: return T(L"Kiểu gõ", L"Input method");
            case 3: return T(L"Gõ tắt", L"Macros");
            case 4: return T(L"Gửi phím", L"Sending");
            case 6: return T(L"Sửa gợi ý", L"Suggest fix");
            default: return T(L"Cơ chế", L"Mechanism");
        }
    }
    static const wchar_t* heading(int f) {   // tên ngắn cho vừa cột
        switch (f) {
            case 0: return T(fieldName(f), L"V/E");
            case 2: return T(fieldName(f), L"Method");
            case kEngine: return T(fieldName(f), L"Engine");
            case 6: return T(fieldName(f), L"Suggest");
            default: return fieldName(f);
        }
    }
    static const wchar_t* fieldTip(int f) {
        switch (f) {
            case 0: return T(L"Luôn bật hoặc luôn tắt tiếng Việt khi vào ứng dụng này.", L"Always turn Vietnamese on or off in this app.");
            case 1: return T(L"Bảng mã riêng, ví dụ TCVN3 cho tài liệu dùng font .VnTime.", L"Its own charset, for example TCVN3 for documents in .VnTime fonts.");
            case 2: return T(L"Kiểu gõ riêng cho ứng dụng này.", L"Its own input method.");
            case 3: return T(L"Bật hoặc tắt gõ tắt trong ứng dụng này.", L"Turn macros on or off in this app.");
            case 4: return T(L"Ứng dụng bị mất chữ hay nhảy chữ thì thử \"Từng phím\", sau đó thử \"Clipboard\".", L"If the app drops or reorders letters, try \"Key by key\", then \"Clipboard\".");
            case 6: return T(L"Chữa lỗi lặp chữ do gợi ý tự điền.", L"Fixes doubled letters caused by autocomplete.");
            default: return T(L"Dùng Hook cho riêng ứng dụng này khi cơ chế chung là IME.", L"Use the hook in this app while the general mechanism is the IME.");
        }
    }
    // Giá trị hiện trong ô chọn: 0 là theo cài đặt chung
    static std::vector<const wchar_t*> choices(int f) {
        std::vector<const wchar_t*> v{T(L"Theo cài đặt chung", L"Use general setting")};
        const wchar_t *on = T(L"Bật", L"On"), *off = T(L"Tắt", L"Off");
        if (f == 0) v.insert(v.end(), {T(L"Luôn tắt", L"Always off"), T(L"Luôn bật", L"Always on")});
        if (f == 1) v.insert(v.end(), kCharsets, kCharsets + kCharsetCount);
        if (f == 2) v.insert(v.end(), kMethods, kMethods + kMethodCount);
        if (f == 3) v.insert(v.end(), {off, on});
        if (f == 4) v.insert(v.end(), {T(L"Một lượt", L"One batch"), T(L"Từng phím", L"Key by key"), L"Clipboard"});
        if (f == kEngine) v.insert(v.end(), {L"Hook"});
        if (f == 6) v.insert(v.end(), {off, T(L"Ký tự đệm", L"Filler"), T(L"Bôi đen", L"Select")});
        return v;
    }
    static int get(const AppRule& r, int f) {
        const int values[] = {static_cast<int>(r.mode) - 1, r.charset, r.method, r.macros, r.send, r.engine, r.suggestFix};
        return values[f] + 1;
    }
    static void set(AppRule& r, int f, int index) {
        if (f == 0) r.mode = static_cast<AppMode>(index);
        int* targets[] = {nullptr, &r.charset, &r.method, &r.macros, &r.send, &r.engine, &r.suggestFix};
        if (targets[f]) *targets[f] = index - 1;
    }

    void build() override {
        INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_LISTVIEW_CLASSES};
        InitCommonControlsEx(&icc);
        label(T(L"Thêm ứng dụng:", L"Add app:"), 16, 17, 110);
        add(L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWN | CBS_AUTOHSCROLL, kName, 128, 13, 170, 320);
        fitCombo(item(kName), px(28));
        for (const std::wstring& name : actions_.running()) addItem(kName, name.c_str());
        HWND title = add(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, kTitle, 306, 13, 194, 28, WS_EX_CLIENTEDGE);
        hint(title, T(L"Tiêu đề có chữ... (tuỳ chọn)", L"Title contains... (optional)"));
        tip(kName, T(L"Chọn ứng dụng đang mở hoặc gõ tên file, ví dụ winword.exe.", L"Choose an open app or type its file name, for example winword.exe."));
        tip(title, T(L"Chỉ áp dụng khi tiêu đề cửa sổ có chữ này, ví dụ Google Docs. Nhiều tiêu đề thì cách nhau bằng dấu chấm phẩy.",
                     L"Applies only when the window title contains this, for example Google Docs. Separate several titles with semicolons."));
        button(T(L"Thêm", L"Add"), kAdd, 508, 13, 72);
        button(T(L"Chọn file...", L"Browse..."), kBrowse, 588, 13, 100);

        HWND list = add(WC_LISTVIEWW, L"", WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS, kList, 16, 52, 672, 210,
                        WS_EX_CLIENTEDGE);
        ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT);
        const int widths[] = {106, 72, 70, 86, 70, 54, 66, 54, 72};
        for (int i = 0; i <= kFields + 1; ++i) {
            LVCOLUMNW c{};
            c.mask = LVCF_TEXT | LVCF_WIDTH;
            c.cx = packaged() && i == kEngine + 2 ? 0 : px(widths[i]);
            c.pszText = const_cast<wchar_t*>(i > 1 ? heading(i - 2) : i ? T(L"Tiêu đề", L"Title") : T(L"Ứng dụng", L"App"));
            ListView_InsertColumn(list, i, &c);
        }
        for (int f = 0; f < kFields; ++f) {
            if (packaged() && f == kEngine) continue;   // bản Store chỉ có Hook
            const int at = packaged() && f > kEngine ? f - 1 : f, x = 16 + (at % 4) * 170, y = 274 + (at / 4) * 56;
            label(fieldName(f), x, y, 160);
            combo(kField + f, x, y + 20, 162);
            for (const wchar_t* c : choices(f)) addItem(kField + f, c);
            tip(kField + f, fieldTip(f));
        }
        button(T(L"Xoá khỏi danh sách", L"Remove from list"), kRemove, 16, 396, 150);
        button(T(L"Sửa dạng chữ...", L"Edit as text..."), kText, 174, 396, 130);
        button(T(L"Lưu", L"Save"), IDOK, 496, 396, 92, true);
        button(T(L"Huỷ", L"Cancel"), IDCANCEL, 596, 396, 92);
        for (int i = 0; i < static_cast<int>(rows_.size()); ++i) insertRow(i);
        choose(rows_.empty() ? -1 : 0);
    }

    void insertRow(int i) {
        LVITEMW row{};
        row.mask = LVIF_TEXT;
        row.iItem = i;
        auto [exe, title] = AppRules::split(rows_[i].first);
        row.pszText = exe.data();
        ListView_InsertItem(item(kList), &row);
        ListView_SetItemText(item(kList), i, 1, title.empty() ? const_cast<wchar_t*>(L"-") : title.data());
        for (int f = 0; f < kFields; ++f) showCell(i, f);
    }
    void showCell(int i, int f) {
        int v = get(rows_[i].second, f);
        ListView_SetItemText(item(kList), i, f + 2, const_cast<wchar_t*>(v ? choices(f)[v] : L"-"));
    }
    void choose(int i) {
        if (i >= 0) {
            ListView_SetItemState(item(kList), i, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
            ListView_EnsureVisible(item(kList), i, FALSE);
        }
        showFields();
    }
    int row() const { return ListView_GetNextItem(item(kList), -1, LVNI_SELECTED); }
    void showFields() {
        int i = row();
        for (int f = 0; f < kFields; ++f) {
            EnableWindow(item(kField + f), i >= 0);
            select(kField + f, i >= 0 ? get(rows_[i].second, f) : 0);
        }
        EnableWindow(item(kRemove), i >= 0);
    }
    void notify(NMHDR* n) override {
        if (n->idFrom == kList && n->code == LVN_ITEMCHANGED) showFields();
    }

    // "Google Docs; Gmail" -> "*Google Docs*;*Gmail*"; phần đã có * hoặc ? thì giữ nguyên
    static std::wstring pattern(const std::wstring& typed) {
        std::wistringstream in(typed);
        std::wstring one, out;
        while (std::getline(in, one, L';')) {
            for (wchar_t& c : one) if (c == L'"') c = L'?';   // dấu " dùng để ngăn cách trong apps.txt
            const size_t a = one.find_first_not_of(L" \t");
            if (a == std::wstring::npos) continue;
            one = one.substr(a, one.find_last_not_of(L" \t") - a + 1);
            if (one.find_first_of(L"*?") == std::wstring::npos) one = L"*" + one + L"*";
            out += (out.empty() ? L"" : L";") + one;
        }
        return out;
    }

    void addApp(const std::wstring& typed) {
        std::wstring name = AppRules::key(typed, pattern(text(kTitle)));
        SetWindowTextW(item(kTitle), L"");
        if (name.empty()) return warn(T(L"Hãy chọn hoặc nhập tên ứng dụng, ví dụ code.exe.", L"Choose or type an app name, such as code.exe."));
        for (int i = 0; i < static_cast<int>(rows_.size()); ++i)
            if (rows_[i].first == name) return choose(i);
        AppRule rule;
        rule.mode = AppMode::Off;   // lý do thường gặp nhất để thêm một ứng dụng
        rows_.push_back({name, rule});
        insertRow(static_cast<int>(rows_.size()) - 1);
        choose(static_cast<int>(rows_.size()) - 1);
    }

    void command(int id, int code) override {
        if (id >= kField && id < kField + kFields) {
            int i = row();
            if (code != CBN_SELCHANGE || i < 0) return;
            set(rows_[i].second, id - kField, selected(id));
            return showCell(i, id - kField);
        }
        switch (id) {
            case IDCANCEL: return close();
            case IDOK: {
                AppRules rules;
                for (const auto& [name, rule] : rows_) rules.set(name, rule);
                std::wstring error = actions_.save(rules);
                return error.empty() ? close() : warn(error);
            }
            case kAdd: return addApp(text(kName));
            case kBrowse: {
                wchar_t path[MAX_PATH] = L"";
                OPENFILENAMEW o{sizeof(o)};
                o.hwndOwner = hwnd_;
                o.lpstrFilter = L"*.exe\0*.exe\0";
                o.lpstrFile = path;
                o.nMaxFile = static_cast<DWORD>(std::size(path));
                o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;
                if (GetOpenFileNameW(&o)) addApp(path);
                return;
            }
            case kRemove: {
                int i = row();
                if (i < 0) return;
                rows_.erase(rows_.begin() + i);
                ListView_DeleteItem(item(kList), i);
                return choose((std::min)(i, static_cast<int>(rows_.size()) - 1));
            }
            case kText: {
                auto next = actions_.editAsText;
                close();   // đối tượng này không còn sau dòng này
                return next();
            }
        }
    }

    std::vector<std::pair<std::wstring, AppRule>> rows_;
    AppsActions actions_;
};
AppsWindow* AppsWindow::current = nullptr;

}  // namespace

void showAppsWindow(HINSTANCE instance, const AppRules& rules, AppsActions actions) {
    if (AppsWindow::current) return AppsWindow::current->front();
    (new AppsWindow(rules, std::move(actions)))->open(instance, T(L"Cài đặt riêng theo ứng dụng", L"Per-app settings"), 704, 438);
}

bool appsWindowOpen() { return AppsWindow::current != nullptr; }
