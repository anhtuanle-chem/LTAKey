#include "spell_window.h"

#include <commctrl.h>

#include <algorithm>
#include <utility>
#include <vector>

#include "ai_check.h"
#include "guide_window.h"
#include "ui.h"

namespace {

std::wstring wide(const std::u16string& s) { return {s.begin(), s.end()}; }

class SpellWindow : public Dialog {
public:
    SpellWindow(const vk::Speller& s, SpellActions a) : speller_(s), actions_(std::move(a)) { current = this; }
    ~SpellWindow() override { current = nullptr; }
    static SpellWindow* current;
    void refreshIntro() { showIntro(); }

    // Đoạn vừa bôi đen ở cửa sổ khác: soát ngay bằng từ điển, rồi bằng AI nếu đã có key
    void take(const std::wstring& s, HWND from) {
        if (job_) finishWaiting();
        from_ = from;
        rows_.clear();
        SetWindowTextW(item(kText), s.c_str());
        SetWindowTextW(item(kCopy), from ? T(L"Thay chỗ cũ", L"Replace") : T(L"Chép văn bản", L"Copy text"));
        check();
        if (s.size() <= kAiTextLimit && !loadAiConfig().key.empty()) askAi();
    }

private:
    enum { kText = 100, kList, kClipboard, kFix, kCopy, kWords, kStatus, kAi, kAiSettings, kGuide, kFixOne, kIgnore, kIntro };
    struct Row { size_t pos; std::u16string wrong, right, reason; };

    void build() override {
        INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_LISTVIEW_CLASSES};
        InitCommonControlsEx(&icc);
        add(L"STATIC", L"", SS_NOPREFIX, kIntro, 16, 10, 608, 38);
        showIntro();
        SendMessageW(add(L"EDIT", L"", WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL | ES_NOHIDESEL,
                         kText, 16, 52, 608, 164, WS_EX_CLIENTEDGE), EM_SETLIMITTEXT, 0, 0);
        tip(button(T(L"Lấy từ clipboard", L"From clipboard"), kClipboard, 16, 226, 130),
            T(L"Dán chữ đang có trong clipboard vào ô trên rồi kiểm tra trên máy. Chưa gửi gì cho AI.",
              L"Puts the clipboard text in the box and checks it on your computer. Nothing is sent to the AI."));
        tip(button(T(L"Kiểm tra", L"Check"), IDOK, 154, 226, 92, true),
            T(L"Tìm chữ viết sai cấu tạo và các lỗi thường gặp bằng từ điển trên máy. Nhanh, không cần mạng, nhưng không hiểu nghĩa của câu.",
              L"Finds malformed words and common mistakes with the built-in dictionary. Fast and offline, but does not understand the sentence."));
        tip(button(T(L"Kiểm tra bằng AI", L"Check with AI"), kAi, 254, 226, 140),
            T(L"Gửi văn bản trong ô tới AI bạn đã chọn để tìm cả lỗi sai theo ngữ cảnh, ví dụ \"dành\" và \"giành\". Cần API key. "
              L"Đừng gửi mật khẩu hay nội dung cần giữ kín.",
              L"Sends the text to the AI you chose, which also finds words that are wrong in context. Needs an API key. "
              L"Do not send passwords or confidential text."));
        tip(button(T(L"Trợ lý AI...", L"AI setup..."), kAiSettings, 402, 226, 98),
            T(L"Chọn Gemini, ChatGPT, Claude hoặc AI khác, nhập API key và chọn model.", L"Choose Gemini, ChatGPT, Claude or another AI, enter its API key and pick a model."));
        button(T(L"Hướng dẫn", L"Guide"), kGuide, 508, 226, 116);
        add(L"STATIC", L"", SS_NOPREFIX | SS_ENDELLIPSIS, kStatus, 16, 263, 608, 20);
        HWND list = add(WC_LISTVIEWW, L"", WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS, kList, 16, 288, 608, 150,
                        WS_EX_CLIENTEDGE);
        ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_LABELTIP);
        const wchar_t* names[] = {T(L"Chưa đúng", L"Problem"), T(L"Gợi ý", L"Suggestion"), T(L"Lý do", L"Reason")};
        for (int i = 0; i < 3; ++i) {
            LVCOLUMNW c{};
            c.mask = LVCF_TEXT | LVCF_WIDTH;
            c.cx = 0;
            c.pszText = const_cast<wchar_t*>(names[i]);
            ListView_InsertColumn(list, i, &c);
        }
        tip(button(T(L"Sửa tất cả", L"Fix all"), kFix, 16, 450, 100),
            T(L"Thay mọi chỗ có gợi ý. Bấm Ctrl+Z trong ô văn bản để hoàn tác.", L"Applies every suggestion. Press Ctrl+Z in the text box to undo."));
        tip(button(T(L"Sửa chỗ này", L"Fix this"), kFixOne, 124, 450, 96),
            T(L"Chỉ thay chỗ đang chọn trong danh sách rồi chuyển sang chỗ kế tiếp. Bấm đúp vào một dòng cũng được.",
              L"Applies only the selected suggestion and moves to the next one. Double-clicking a row does the same."));
        tip(button(T(L"Bỏ qua từ này", L"Ignore word"), kIgnore, 228, 450, 108),
            T(L"Thêm từ này vào \"Từ của tôi\" để không báo lỗi nữa.", L"Adds the word to \"My words\" so it is no longer reported."));
        tip(button(T(L"Chép văn bản", L"Copy text"), kCopy, 344, 450, 104),
            T(L"Chép văn bản đã sửa vào clipboard. Nếu mở cửa sổ này bằng phím tắt soát chữ đang chọn thì dán luôn vào chỗ cũ.",
              L"Copies the corrected text. If you opened this window with the shortcut for selected text, it also replaces the selection."));
        tip(button(T(L"Từ của tôi...", L"My words..."), kWords, 456, 450, 92),
            T(L"Sửa danh sách từ riêng: từ không báo lỗi và cách sửa của bạn.", L"Edit your own list: accepted words and your own corrections."));
        button(T(L"Đóng", L"Close"), IDCANCEL, 556, 450, 68);
        show({});
    }

    std::u16string content() const {
        std::wstring s = text(kText);
        return {s.begin(), s.end()};
    }
    void status(const std::wstring& s) { SetWindowTextW(item(kStatus), s.c_str()); }

    // Vẽ lại danh sách theo rows_
    void show(const std::wstring& message) {
        HWND list = item(kList);
        ListView_DeleteAllItems(list);
        const int widths[] = {ai_ ? 150 : 292, ai_ ? 150 : 292, ai_ ? 284 : 0};
        for (int i = 0; i < 3; ++i) ListView_SetColumnWidth(list, i, px(widths[i]));
        for (int i = 0; i < static_cast<int>(rows_.size()); ++i) {
            std::wstring a = wide(rows_[i].wrong), b = wide(rows_[i].right), c = wide(rows_[i].reason);
            if (b.empty()) b = T(L"(không có gợi ý)", L"(no suggestion)");
            LVITEMW row{};
            row.mask = LVIF_TEXT;
            row.iItem = i;
            row.pszText = a.data();
            ListView_InsertItem(list, &row);
            ListView_SetItemText(list, i, 1, b.data());
            ListView_SetItemText(list, i, 2, c.data());
        }
        status(message);
        showButtons();
    }
    int chosen() const { return ListView_GetNextItem(item(kList), -1, LVNI_SELECTED); }
    void showButtons() {
        const int i = chosen();
        const bool any = std::any_of(rows_.begin(), rows_.end(), [](const Row& r) { return !r.right.empty(); });
        enable(kFix, any);
        enable(kFixOne, i >= 0 && !rows_[i].right.empty());
        enable(kIgnore, i >= 0);
    }
    void enable(int id, bool on) {
        if (!on && GetFocus() == item(id)) SetFocus(item(kText));   // nút đang có tiêu điểm mà tắt thì bàn phím mất tác dụng
        EnableWindow(item(id), on);
    }
    std::wstring count() const {
        return rows_.empty() ? T(L"Không còn chỗ nào cần xem lại.", L"Nothing left to review.")
                             : std::to_wstring(rows_.size()) + T(L" chỗ cần xem lại.", L" places to review.");
    }

    void check() {
        ai_ = false;
        checked_ = content();
        rows_.clear();
        for (const vk::SpellIssue& i : speller_.check(checked_)) rows_.push_back({i.pos, checked_.substr(i.pos, i.length), i.suggestion, {}});
        std::wstring message = rows_.empty() ? T(L"Không thấy lỗi nào.", L"No problems found.") : count();
        if (!speller_.hasDictionary()) message += T(L" (thiếu tudien.txt)", L" (tudien.txt missing)");
        show(message);
    }

    void askAi() {
        if (job_) {   // đang chờ: bấm lần nữa để thôi
            finishWaiting();
            return status(T(L"Đã thôi chờ. Yêu cầu đã gửi có thể vẫn bị tính phí.", L"Stopped waiting. The request may still be billed."));
        }
        const std::u16string s = content();
        if (s.find_first_not_of(u" \t\r\n") == std::u16string::npos) return status(T(L"Chưa có chữ để kiểm tra.", L"There is no text to check."));
        if (s.size() > kAiTextLimit)
            return warn(T(L"Mỗi lần chỉ gửi được khoảng 20.000 ký tự. Hãy chia văn bản thành nhiều phần.",
                          L"About 20,000 characters can be sent at a time. Split the text into parts."));
        const AiConfig c = loadAiConfig();
        if (c.key.empty()) {
            status(T(L"Cần API key để dùng AI. Nhập key rồi bấm lại nút này.", L"The AI needs an API key. Enter it, then click again."));
            return aiSettings();
        }
        if (actions_.mayAskAi && !actions_.mayAskAi(hwnd_, c.provider)) return status(T(L"Chưa gửi gì cho AI.", L"Nothing was sent to the AI."));
        provider_ = c.provider;
        job_ = startAiSpelling(hwnd_, kPosted, c, s, speller_.modernTone);
        if (!job_) return warn(T(L"Không bắt đầu được, hãy thử lại.", L"Could not start, try again."));
        SetWindowTextW(item(kAi), T(L"Thôi chờ", L"Stop waiting"));
        status(T(L"Đang chờ AI. Văn bản dài có thể mất vài phút...", L"Waiting for the AI. Long texts can take a few minutes..."));
    }
    void showIntro() {
        const std::wstring ai = aiProviders()[loadAiConfig().provider].name;
        SetWindowTextW(item(kIntro), (T(L"Nên dùng \"Kiểm tra bằng AI\" để soát chính xác nhất, vì AI hiểu nghĩa của câu. \"Kiểm tra\" chạy trên máy, nhanh nhưng bỏ sót "
                                        L"nhiều hơn. Khi dùng AI, văn bản trong ô được gửi tới ",
                                        L"\"Check with AI\" is the most accurate because it understands the sentence. \"Check\" runs on your computer: fast, but it "
                                        L"misses more. With AI, the text in this box is sent to ") + ai + L".").c_str());
    }
    void aiSettings() { actions_.aiSettings(); }
    void finishWaiting() {
        job_.reset();
        SetWindowTextW(item(kAi), T(L"Kiểm tra bằng AI", L"Check with AI"));
    }
    void posted(WPARAM, LPARAM) override {
        if (!job_ || !job_->done) return;   // kết quả của lần đã thôi chờ
        const vk::AiReply reply = job_->reply;
        finishWaiting();
        if (reply.status != vk::AiStatus::Ok) {
            status(T(L"AI chưa kiểm tra được.", L"The AI check did not finish."));
            return warn(aiErrorText(reply, provider_));
        }
        ai_ = true;
        checked_ = content();   // có thể đã sửa trong lúc chờ
        rows_.clear();
        const std::vector<vk::FoundFix> found = vk::locateFixes(checked_, reply.fixes);
        for (const vk::FoundFix& f : found) {
            const vk::AiFix& x = reply.fixes[f.fix];
            if (!speller_.accepts(x.wrong)) rows_.push_back({f.pos, x.wrong, x.right, x.reason});
        }
        std::wstring message = rows_.empty() ? T(L"AI không thấy lỗi nào.", L"The AI found no problems.")
                                             : count() + T(L" AI có thể sai, hãy đọc lại từng chỗ.", L" The AI can be wrong, so review each one.");
        if (const size_t lost = reply.fixes.size() - found.size())
            message += L" " + std::to_wstring(lost) + T(L" chỗ không tìm lại được trong văn bản.", L" could not be found in the text.");
        show(message + T(L" Đã dùng ", L" Used ") + std::to_wstring(reply.tokens) + L" token.");
    }

    // Văn bản vừa đổi: dời các lỗi phía sau, bỏ những lỗi nằm ở chỗ vừa sửa
    void sync() {
        if (rows_.empty() || busy_) return;
        const std::u16string now = content();
        const size_t least = (std::min)(now.size(), checked_.size());
        size_t head = 0, tail = 0;
        while (head < least && now[head] == checked_[head]) ++head;
        while (tail < least - head && now[now.size() - 1 - tail] == checked_[checked_.size() - 1 - tail]) ++tail;
        const size_t until = checked_.size() - tail, before = rows_.size();
        rows_.erase(std::remove_if(rows_.begin(), rows_.end(), [&](const Row& r) { return r.pos + r.wrong.size() >= head && r.pos <= until && now != checked_; }), rows_.end());
        for (Row& r : rows_)
            if (r.pos > until) r.pos = r.pos - checked_.size() + now.size();
        checked_ = now;
        if (rows_.size() != before) show(count());
    }

    void replaceSelection(const std::u16string& s) {   // giữ được Ctrl+Z
        SendMessageW(item(kText), EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(wide(s).c_str()));
    }
    void fixOne() {
        const int i = chosen();
        if (i < 0 || rows_[i].right.empty()) return;
        const Row r = rows_[i];
        busy_ = true;
        SendMessageW(item(kText), EM_SETSEL, r.pos, r.pos + r.wrong.size());
        replaceSelection(r.right);
        busy_ = false;
        rows_.erase(rows_.begin() + i);
        for (size_t k = i; k < rows_.size(); ++k) rows_[k].pos = rows_[k].pos - r.wrong.size() + r.right.size();
        checked_ = content();
        show(count());
        if (rows_.empty()) return;
        const int next = (std::min)(i, static_cast<int>(rows_.size()) - 1);
        ListView_SetItemState(item(kList), next, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(item(kList), next, FALSE);
    }
    void fixAll() {
        std::u16string s = checked_;
        std::vector<Row> left;
        size_t fixed = 0, shift = 0;   // shift: độ dời, cộng dồn theo số học không dấu
        for (Row r : rows_) {
            r.pos += shift;
            if (r.right.empty()) {
                left.push_back(r);
                continue;
            }
            s.replace(r.pos, r.wrong.size(), r.right);
            shift += r.right.size() - r.wrong.size();
            ++fixed;
        }
        busy_ = true;
        SendMessageW(item(kText), EM_SETSEL, 0, -1);
        replaceSelection(s);
        SendMessageW(item(kText), EM_SETSEL, 0, 0);
        SendMessageW(item(kText), EM_SCROLLCARET, 0, 0);
        busy_ = false;
        rows_ = std::move(left);
        checked_ = content();
        show(T(L"Đã sửa ", L"Fixed ") + std::to_wstring(fixed) + T(L" chỗ. ", L" places. ") + (rows_.empty() ? L"" : count()));
    }
    void ignoreWord() {
        const int i = chosen();
        if (i < 0) return;
        const std::wstring error = actions_.ignoreWord(wide(rows_[i].wrong));
        if (!error.empty()) return warn(error);
        rows_.erase(std::remove_if(rows_.begin(), rows_.end(), [&](const Row& r) { return speller_.accepts(r.wrong); }), rows_.end());
        show(count());
    }

    void notify(NMHDR* n) override {
        if (n->idFrom != kList) return;
        if (n->code == NM_DBLCLK) return fixOne();
        if (n->code != LVN_ITEMCHANGED) return;
        auto* c = reinterpret_cast<NMLISTVIEW*>(n);
        if (!((c->uNewState ^ c->uOldState) & LVIS_SELECTED)) return;
        showButtons();
        if (!(c->uNewState & LVIS_SELECTED) || c->iItem < 0 || c->iItem >= static_cast<int>(rows_.size())) return;
        const Row& r = rows_[c->iItem];
        SendMessageW(item(kText), EM_SETSEL, r.pos, r.pos + r.wrong.size());
        SendMessageW(item(kText), EM_SCROLLCARET, 0, 0);
        if (!r.reason.empty()) status(wide(r.reason));
    }
    void help() override { showGuide(ai_ || job_ ? Guide::Ai : Guide::Spelling); }

    void command(int id, int code) override {
        switch (id) {
            case IDCANCEL: return close();
            case IDOK: return check();
            case kText:
                if (code == EN_CHANGE) sync();
                return;
            case kWords: return actions_.editWords();
            case kAi: return askAi();
            case kAiSettings: return aiSettings();
            case kGuide: return help();
            case kClipboard: {
                std::wstring s;
                if (!getClipboardText(hwnd_, s)) return warn(T(L"Clipboard không có chữ.", L"There is no text on the clipboard."));
                rows_.clear();
                from_ = nullptr;
                SetWindowTextW(item(kCopy), T(L"Chép văn bản", L"Copy text"));
                SetWindowTextW(item(kText), s.c_str());
                return check();
            }
            case kCopy:
                if (from_) {
                    const std::wstring s = text(kText);
                    const HWND from = from_;
                    const auto paste = actions_.pasteBack;
                    close();
                    return paste(from, s);
                }
                if (!setClipboardText(hwnd_, text(kText)))
                    warn(T(L"Không mở được clipboard, hãy thử lại.", L"Could not open the clipboard, try again."));
                return;
            case kFix: return fixAll();
            case kFixOne: return fixOne();
            case kIgnore: return ignoreWord();
        }
    }

    const vk::Speller& speller_;
    SpellActions actions_;
    std::vector<Row> rows_;       // xếp theo vị trí
    std::u16string checked_;      // văn bản mà vị trí trong rows_ đang tính theo
    bool ai_ = false, busy_ = false;
    std::shared_ptr<AiJob> job_;
    int provider_ = 0;            // hãng mà job_ đang hỏi
    HWND from_ = nullptr;         // cửa sổ có đoạn đang soát
};
SpellWindow* SpellWindow::current = nullptr;

}  // namespace

void refreshSpellWindow() { if (SpellWindow::current) SpellWindow::current->refreshIntro(); }

void showSpellWindow(HINSTANCE instance, const vk::Speller& speller, SpellActions actions, const std::wstring& text, HWND from) {
    if (SpellWindow::current) SpellWindow::current->front();
    else (new SpellWindow(speller, std::move(actions)))->open(instance, T(L"Kiểm tra chính tả", L"Spelling check"), 640, 494);
    if (!text.empty() && SpellWindow::current) SpellWindow::current->take(text, from);
}
