#include "spell_window.h"

#include <commctrl.h>

#include <utility>
#include <vector>

#include "ui.h"

namespace {

class SpellWindow : public Dialog {
public:
    SpellWindow(const vk::Speller& s, std::function<void()> edit) : speller_(s), editWords_(std::move(edit)) { current = this; }
    ~SpellWindow() override { current = nullptr; }
    static SpellWindow* current;

private:
    enum { kText = 100, kList, kClipboard, kFix, kCopy, kWords, kStatus };

    void build() override {
        INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_LISTVIEW_CLASSES};
        InitCommonControlsEx(&icc);
        label(T(L"Dán hoặc gõ văn bản vào đây rồi bấm Kiểm tra. Mọi thứ chạy trên máy bạn.",
                L"Paste or type text here, then click Check. Everything runs on your computer."), 16, 12, 568);
        SendMessageW(add(L"EDIT", L"", WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL | ES_NOHIDESEL,
                         kText, 16, 36, 568, 180, WS_EX_CLIENTEDGE), EM_SETLIMITTEXT, 0, 0);
        button(T(L"Lấy từ clipboard", L"From clipboard"), kClipboard, 16, 226, 130);
        button(T(L"Kiểm tra", L"Check"), IDOK, 154, 226, 92, true);
        add(L"STATIC", L"", SS_NOPREFIX, kStatus, 262, 232, 322, 20);
        HWND list = add(WC_LISTVIEWW, L"", WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS, kList, 16, 264, 568, 150,
                        WS_EX_CLIENTEDGE);
        ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT);
        const wchar_t* names[] = {T(L"Chưa đúng", L"Problem"), T(L"Gợi ý", L"Suggestion")};
        for (int i = 0; i < 2; ++i) {
            LVCOLUMNW c{};
            c.mask = LVCF_TEXT | LVCF_WIDTH;
            c.cx = px(268);
            c.pszText = const_cast<wchar_t*>(names[i]);
            ListView_InsertColumn(list, i, &c);
        }
        button(T(L"Sửa các lỗi có gợi ý", L"Fix all with suggestions"), kFix, 16, 426, 156);
        button(T(L"Chép văn bản", L"Copy text"), kCopy, 180, 426, 110);
        button(T(L"Từ của tôi...", L"My words..."), kWords, 298, 426, 110);
        button(T(L"Đóng", L"Close"), IDCANCEL, 492, 426, 92);
    }

    std::u16string content() const {
        std::wstring s = text(kText);
        return {s.begin(), s.end()};
    }

    void check() {
        const std::u16string s = content();
        issues_ = speller_.check(s);
        HWND list = item(kList);
        ListView_DeleteAllItems(list);
        for (int i = 0; i < static_cast<int>(issues_.size()); ++i) {
            std::u16string wrong = s.substr(issues_[i].pos, issues_[i].length);
            std::wstring a(wrong.begin(), wrong.end()), b(issues_[i].suggestion.begin(), issues_[i].suggestion.end());
            if (b.empty()) b = T(L"(không có gợi ý)", L"(no suggestion)");
            LVITEMW row{};
            row.mask = LVIF_TEXT;
            row.iItem = i;
            row.pszText = a.data();
            ListView_InsertItem(list, &row);
            ListView_SetItemText(list, i, 1, b.data());
        }
        std::wstring status = issues_.empty() ? T(L"Không thấy lỗi nào.", L"No problems found.")
                                              : std::to_wstring(issues_.size()) + T(L" chỗ cần xem lại.", L" places to review.");
        if (!speller_.hasDictionary()) status += T(L" (thiếu tudien.txt)", L" (tudien.txt missing)");
        SetWindowTextW(item(kStatus), status.c_str());
    }

    void notify(NMHDR* n) override {
        if (n->idFrom != kList || n->code != LVN_ITEMCHANGED) return;
        auto* c = reinterpret_cast<NMLISTVIEW*>(n);
        if (!(c->uNewState & LVIS_SELECTED) || c->iItem < 0 || c->iItem >= static_cast<int>(issues_.size())) return;
        const vk::SpellIssue& i = issues_[c->iItem];
        SendMessageW(item(kText), EM_SETSEL, i.pos, i.pos + i.length);
        SendMessageW(item(kText), EM_SCROLLCARET, 0, 0);
    }

    void command(int id, int) override {
        switch (id) {
            case IDCANCEL: return close();
            case IDOK: return check();
            case kWords: return editWords_();
            case kClipboard: {
                std::wstring s;
                if (!getClipboardText(hwnd_, s)) return warn(T(L"Clipboard không có chữ.", L"There is no text on the clipboard."));
                SetWindowTextW(item(kText), s.c_str());
                return check();
            }
            case kCopy:
                if (!setClipboardText(hwnd_, text(kText)))
                    warn(T(L"Không mở được clipboard, hãy thử lại.", L"Could not open the clipboard, try again."));
                return;
            case kFix: {
                std::u16string s = content();
                issues_ = speller_.check(s);
                for (size_t i = issues_.size(); i--;)   // từ cuối lên để vị trí không bị lệch
                    if (!issues_[i].suggestion.empty()) s.replace(issues_[i].pos, issues_[i].length, issues_[i].suggestion);
                SetWindowTextW(item(kText), std::wstring(s.begin(), s.end()).c_str());
                return check();
            }
        }
    }

    const vk::Speller& speller_;
    std::function<void()> editWords_;
    std::vector<vk::SpellIssue> issues_;
};
SpellWindow* SpellWindow::current = nullptr;

}  // namespace

void showSpellWindow(HINSTANCE instance, const vk::Speller& speller, std::function<void()> editWords) {
    if (SpellWindow::current) return SpellWindow::current->front();
    (new SpellWindow(speller, std::move(editWords)))->open(instance, T(L"Kiểm tra chính tả", L"Spelling check"), 600, 468);
}
