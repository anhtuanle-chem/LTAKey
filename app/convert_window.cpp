#include "convert_window.h"

#include <cwctype>
#include <utility>

#include "charset_out.h"
#include "settings.h"
#include "ui.h"

namespace {

std::wstring mapCase(const std::wstring& s, DWORD flag) {
    if (s.empty()) return s;
    std::wstring out(s.size(), L'\0');
    LCMapStringEx(LOCALE_NAME_INVARIANT, flag, s.data(), static_cast<int>(s.size()), out.data(),
                  static_cast<int>(out.size()), nullptr, nullptr, 0);
    return out;
}

// mode: 0 giữ nguyên, 1 HOA, 2 thường, 3 Hoa đầu câu, 4 Hoa Đầu Từ
std::wstring changeCase(const std::wstring& s, int mode) {
    if (mode == 0) return s;
    if (mode == 1) return mapCase(s, LCMAP_UPPERCASE);
    std::wstring out = mapCase(s, LCMAP_LOWERCASE);
    if (mode == 2) return out;
    const std::wstring upper = mapCase(s, LCMAP_UPPERCASE);
    bool start = true, sentence = false;
    for (size_t i = 0; i < out.size(); ++i) {
        wchar_t c = out[i];
        if (iswalnum(c)) {
            if (start) out[i] = upper[i];
            start = sentence = false;
        } else if (c == L'\n' || (mode == 4 && iswspace(c))) {
            start = true;
        } else if (c == L'.' || c == L'!' || c == L'?') {
            sentence = true;
        } else if (iswspace(c) && sentence) {
            start = true;
        }
    }
    return out;
}

std::wstring removeMarks(const std::wstring& s) {
    std::wstring out;
    for (wchar_t c : s) {
        if (c == L'đ') { out += L'd'; continue; }
        if (c == L'Đ') { out += L'D'; continue; }
        wchar_t parts[8];
        int n = NormalizeString(NormalizationD, &c, 1, parts, 8);
        if (n <= 0) { out += c; continue; }
        for (int i = 0; i < n; ++i)
            if (parts[i] < 0x300 || parts[i] > 0x36F) out += parts[i];
    }
    return out;
}

std::u16string to16(const std::wstring& s) { return {s.begin(), s.end()}; }
std::wstring toW(const std::u16string& s) { return {s.begin(), s.end()}; }

class ConvertWindow : public Dialog {
public:
    ConvertWindow(int from, int to, std::function<void(int, int)> remember)
        : from_(from), to_(to), remember_(std::move(remember)) { current = this; }
    ~ConvertWindow() override { current = nullptr; }
    static ConvertWindow* current;

private:
    enum { kFrom = 100, kTo, kSwap, kCase, kPlain, kInput, kOutput, kConvert, kCopy, kClipboard };

    void build() override {
        label(T(L"Từ bảng mã", L"From"), 16, 20, 80);
        combo(kFrom, 100, 16, 200);
        label(T(L"sang", L"to"), 346, 20, 34);
        button(L"\u21C4", kSwap, 306, 14, 34);
        combo(kTo, 384, 16, 200);
        for (int i = 0; i < kCharsetCount; ++i) {
            addItem(kFrom, kCharsets[i]);
            addItem(kTo, kCharsets[i]);
        }
        select(kFrom, from_);
        select(kTo, to_);

        const DWORD edit = WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL;
        label(T(L"Văn bản gốc", L"Source text"), 16, 54, 300);
        SendMessageW(add(L"EDIT", L"", edit, kInput, 16, 76, 568, 130, WS_EX_CLIENTEDGE), EM_SETLIMITTEXT, 0, 0);
        label(T(L"Kiểu chữ", L"Letter case"), 16, 220, 80);
        combo(kCase, 100, 216, 200);
        for (const wchar_t* c : {T(L"Giữ nguyên", L"Keep"), T(L"CHỮ HOA", L"UPPERCASE"), T(L"chữ thường", L"lowercase"),
                                 T(L"Hoa đầu câu", L"Sentence case"), T(L"Hoa Đầu Mỗi Từ", L"Title Case")})
            addItem(kCase, c);
        select(kCase, 0);
        check(T(L"Bỏ dấu tiếng Việt", L"Remove diacritics"), kPlain, 318, 218, 170);
        label(T(L"Kết quả", L"Result"), 16, 252, 300);
        SendMessageW(add(L"EDIT", L"", edit | ES_READONLY, kOutput, 16, 274, 568, 130, WS_EX_CLIENTEDGE),
                     EM_SETLIMITTEXT, 0, 0);
        button(T(L"Chuyển clipboard", L"Convert clipboard"), kClipboard, 16, 418, 140);
        button(T(L"Chuyển", L"Convert"), kConvert, 280, 418, 92, true);
        button(T(L"Chép kết quả", L"Copy result"), kCopy, 380, 418, 104);
        button(T(L"Đóng", L"Close"), IDCANCEL, 492, 418, 92);
    }

    std::wstring convert(const std::wstring& text) {
        remember_(selected(kFrom), selected(kTo));
        std::wstring s = toW(vk::decode(to16(text), static_cast<vk::Charset>(selected(kFrom))));
        if (checked(kPlain)) s = removeMarks(s);
        s = changeCase(s, selected(kCase));
        return toW(vk::encode(to16(s), static_cast<vk::Charset>(selected(kTo))));
    }

    void command(int id, int) override {
        switch (id) {
            case IDCANCEL: return close();
            case IDOK:
            case kConvert:
                SetWindowTextW(item(kOutput), convert(text(kInput)).c_str());
                return;
            case kSwap: {
                int from = selected(kFrom);
                select(kFrom, selected(kTo));
                return select(kTo, from);
            }
            case kCopy:
                if (!setClipboardText(hwnd_, text(kOutput)))
                    warn(T(L"Không mở được clipboard, hãy thử lại.", L"Could not open the clipboard, try again."));
                return;
            case kClipboard: {
                std::wstring source;
                if (!getClipboardText(hwnd_, source))
                    return warn(T(L"Clipboard không có chữ.", L"There is no text on the clipboard."));
                std::wstring result = convert(source);
                SetWindowTextW(item(kInput), source.c_str());
                SetWindowTextW(item(kOutput), result.c_str());
                if (!setClipboardText(hwnd_, result))
                    warn(T(L"Không mở được clipboard, hãy thử lại.", L"Could not open the clipboard, try again."));
                return;
            }
        }
    }

    int from_, to_;
    std::function<void(int, int)> remember_;
};
ConvertWindow* ConvertWindow::current = nullptr;

}  // namespace

std::wstring convertText(const std::wstring& text, int from, int to) {
    return toW(vk::encode(vk::decode(to16(text), static_cast<vk::Charset>(from)), static_cast<vk::Charset>(to)));
}

void showConvertWindow(HINSTANCE instance, int from, int to, std::function<void(int, int)> remember) {
    if (ConvertWindow::current) return ConvertWindow::current->front();
    (new ConvertWindow(from, to, std::move(remember)))
        ->open(instance, T(L"Chuyển mã tiếng Việt", L"Vietnamese converter"), 600, 460);
}
