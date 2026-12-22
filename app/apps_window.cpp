#include "apps_window.h"

#include <commctrl.h>
#include <commdlg.h>

#include <algorithm>
#include <iterator>
#include <utility>

#include "settings.h"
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
    enum { kList = 100, kName, kAdd, kBrowse, kRemove, kText, kField = 200 };
    static constexpr int kFields = 6;

    static const wchar_t* fieldName(int f) {
        switch (f) {
            case 0: return T(L"Tiếng Việt", L"Vietnamese");
            case 1: return T(L"Bảng mã", L"Charset");
            case 2: return T(L"Kiểu gõ", L"Input method");
            case 3: return T(L"Gõ tắt", L"Macros");
            case 4: return T(L"Gửi phím", L"Sending");
            default: return T(L"Cơ chế", L"Mechanism");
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
        if (f == 5) v.insert(v.end(), {T(L"Luôn dùng hook", L"Always hook")});
        return v;
    }
    static int get(const AppRule& r, int f) {
        const int values[] = {static_cast<int>(r.mode) - 1, r.charset, r.method, r.macros, r.send, r.engine};
        return values[f] + 1;
    }
    static void set(AppRule& r, int f, int index) {
        if (f == 0) r.mode = static_cast<AppMode>(index);
        int* targets[] = {nullptr, &r.charset, &r.method, &r.macros, &r.send, &r.engine};
        if (targets[f]) *targets[f] = index - 1;
    }

    void build() override {
        INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_LISTVIEW_CLASSES};
        InitCommonControlsEx(&icc);
        label(T(L"Thêm ứng dụng:", L"Add app:"), 16, 17, 110);
        add(L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWN | CBS_AUTOHSCROLL, kName, 128, 13, 280, 320);
        fitCombo(item(kName), px(28));
        for (const std::wstring& name : actions_.running()) addItem(kName, name.c_str());
        button(T(L"Thêm", L"Add"), kAdd, 416, 13, 80);
        button(T(L"Chọn file...", L"Browse..."), kBrowse, 504, 13, 120);

        HWND list = add(WC_LISTVIEWW, L"", WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS, kList, 16, 52, 608, 210,
                        WS_EX_CLIENTEDGE);
        ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT);
        const int widths[] = {130, 78, 96, 96, 58, 66, 70};
        for (int i = 0; i <= kFields; ++i) {
            LVCOLUMNW c{};
            c.mask = LVCF_TEXT | LVCF_WIDTH;
            c.cx = px(widths[i]);
            c.pszText = const_cast<wchar_t*>(i ? fieldName(i - 1) : T(L"Ứng dụng", L"App"));
            ListView_InsertColumn(list, i, &c);
        }
        for (int f = 0; f < kFields; ++f) {
            int x = 16 + (f % 3) * 206, y = 274 + (f / 3) * 56;
            label(fieldName(f), x, y, 190);
            combo(kField + f, x, y + 20, 196);
            for (const wchar_t* c : choices(f)) addItem(kField + f, c);
        }
        button(T(L"Xoá khỏi danh sách", L"Remove from list"), kRemove, 16, 396, 150);
        button(T(L"Sửa dạng chữ...", L"Edit as text..."), kText, 174, 396, 130);
        button(T(L"Lưu", L"Save"), IDOK, 432, 396, 92, true);
        button(T(L"Huỷ", L"Cancel"), IDCANCEL, 532, 396, 92);
        for (int i = 0; i < static_cast<int>(rows_.size()); ++i) insertRow(i);
        choose(rows_.empty() ? -1 : 0);
    }

    void insertRow(int i) {
        LVITEMW row{};
        row.mask = LVIF_TEXT;
        row.iItem = i;
        row.pszText = rows_[i].first.data();
        ListView_InsertItem(item(kList), &row);
        for (int f = 0; f < kFields; ++f) showCell(i, f);
    }
    void showCell(int i, int f) {
        int v = get(rows_[i].second, f);
        ListView_SetItemText(item(kList), i, f + 1, const_cast<wchar_t*>(v ? choices(f)[v] : L"-"));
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

    void addApp(const std::wstring& typed) {
        std::wstring name = AppRules::normalize(typed);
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
    (new AppsWindow(rules, std::move(actions)))->open(instance, T(L"Cài đặt riêng theo ứng dụng", L"Per-app settings"), 640, 438);
}

bool appsWindowOpen() { return AppsWindow::current != nullptr; }
