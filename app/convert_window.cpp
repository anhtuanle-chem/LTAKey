#include "convert_window.h"

#include <commdlg.h>

#include <cwctype>
#include <fstream>
#include <iterator>
#include <utility>

#include "charset_out.h"
#include "settings.h"
#include "spelling.h"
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

// Bảng mã mà mỗi ký tự là một byte trong file
bool byteCharset(vk::Charset c) {
    switch (c) {
        case vk::Charset::Unicode: case vk::Charset::Compound: case vk::Charset::Viqr: case vk::Charset::NcrDecimal:
        case vk::Charset::NcrHex: case vk::Charset::CString: return false;
        default: return true;
    }
}

std::wstring fromBytes(const std::string& s, UINT page, DWORD flags) {
    std::wstring out(MultiByteToWideChar(page, flags, s.data(), static_cast<int>(s.size()), nullptr, 0), L'\0');
    MultiByteToWideChar(page, flags, s.data(), static_cast<int>(s.size()), out.data(), static_cast<int>(out.size()));
    return out;
}

std::wstring decodeFile(const std::string& raw, vk::Charset from) {
    if (raw.size() >= 2 && raw[0] == '\xFF' && raw[1] == '\xFE') {
        std::wstring s((raw.size() - 2) / 2, L'\0');
        memcpy(s.data(), raw.data() + 2, s.size() * 2);
        return s;
    }
    if (raw.rfind("\xEF\xBB\xBF", 0) == 0) return fromBytes(raw.substr(3), CP_UTF8, 0);
    // "UTF-8 Literal" nghĩa là lấy từng byte của UTF-8, nên không giải mã trước
    if (from != vk::Charset::Utf8 && from != vk::Charset::XUtf8) {
        std::wstring s = fromBytes(raw, CP_UTF8, MB_ERR_INVALID_CHARS);
        if (!s.empty()) return s;
    }
    return fromBytes(raw, from == vk::Charset::Cp1258 ? 1258 : 1252, 0);
}

std::string encodeFile(const std::wstring& s, vk::Charset to) {
    const bool bytes = byteCharset(to);
    const UINT page = !bytes ? CP_UTF8 : to == vk::Charset::Cp1258 ? 1258 : 1252;
    std::string out(WideCharToMultiByte(page, 0, s.data(), static_cast<int>(s.size()), nullptr, 0, nullptr, nullptr), '\0');
    WideCharToMultiByte(page, 0, s.data(), static_cast<int>(s.size()), out.data(), static_cast<int>(out.size()), nullptr, nullptr);
    return bytes ? out : "\xEF\xBB\xBF" + out;
}

class ConvertWindow : public Dialog {
public:
    ConvertWindow(int from, int to, std::function<void(int, int)> remember)
        : from_(from), to_(to), remember_(std::move(remember)) { current = this; }
    ~ConvertWindow() override { current = nullptr; }
    static ConvertWindow* current;

private:
    enum { kFrom = 100, kTo, kSwap, kCase, kPlain, kInput, kOutput, kConvert, kCopy, kClipboard, kFile, kTone };

    void build() override {
        label(T(L"Từ bảng mã", L"From"), 16, 18, 80);
        combo(kFrom, 100, 14, 200);
        label(T(L"sang", L"to"), 346, 18, 34);
        tip(button(L"\u21C4", kSwap, 306, 14, 34), T(L"Đổi chỗ hai bảng mã.", L"Swaps the two charsets."));
        combo(kTo, 384, 14, 200);
        for (int i = 0; i < kCharsetCount; ++i) {
            addItem(kFrom, kCharsets[i]);
            addItem(kTo, kCharsets[i]);
        }
        tip(kFrom, T(L"Bảng mã của văn bản gốc. Chữ dùng font .VnTime là TCVN3, font VNI-Times là VNI Windows.",
                     L"Charset of the source. Text in .VnTime fonts is TCVN3, in VNI-Times it is VNI Windows."));
        tip(kTo, T(L"Bảng mã muốn đổi sang, thường là Unicode.", L"The charset you want, usually Unicode."));
        select(kFrom, from_);
        select(kTo, to_);

        const DWORD edit = WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL;
        label(T(L"Văn bản gốc", L"Source text"), 16, 54, 300);
        SendMessageW(add(L"EDIT", L"", edit, kInput, 16, 76, 568, 130, WS_EX_CLIENTEDGE), EM_SETLIMITTEXT, 0, 0);
        label(T(L"Kiểu chữ", L"Letter case"), 16, 218, 80);
        combo(kCase, 100, 214, 200);
        for (const wchar_t* c : {T(L"Giữ nguyên", L"Keep"), T(L"CHỮ HOA", L"UPPERCASE"), T(L"chữ thường", L"lowercase"),
                                 T(L"Hoa đầu câu", L"Sentence case"), T(L"Hoa Đầu Mỗi Từ", L"Title Case")})
            addItem(kCase, c);
        select(kCase, 0);
        check(T(L"Bỏ dấu tiếng Việt", L"Remove diacritics"), kPlain, 318, 217, 170);
        tip(kPlain, T(L"Ví dụ \"Tiếng Việt\" thành \"Tieng Viet\".", L"For example \"Tiếng Việt\" becomes \"Tieng Viet\"."));
        label(T(L"Kết quả", L"Result"), 16, 254, 200);
        label(T(L"Đặt dấu", L"Tones"), 318, 250, 62);
        combo(kTone, 384, 246, 200);
        for (const wchar_t* c : {T(L"Giữ nguyên", L"Keep"), T(L"Kiểu cũ (hòa, thủy)", L"Old style (hòa, thủy)"),
                                 T(L"Kiểu mới (hoà, thuỷ)", L"New style (hoà, thuỷ)")})
            addItem(kTone, c);
        select(kTone, 0);
        SendMessageW(add(L"EDIT", L"", edit | ES_READONLY, kOutput, 16, 280, 568, 126, WS_EX_CLIENTEDGE),
                     EM_SETLIMITTEXT, 0, 0);
        tip(button(T(L"Chuyển clipboard", L"Convert clipboard"), kClipboard, 16, 418, 132),
            T(L"Đổi ngay chữ đang có trong clipboard, sau đó chỉ cần dán ra.", L"Converts the text on the clipboard, ready to paste."));
        tip(button(T(L"Chuyển file...", L"Convert file..."), kFile, 156, 418, 112),
            T(L"Chuyển cả một file văn bản .txt.", L"Converts a whole .txt file."));
        button(T(L"Chuyển", L"Convert"), kConvert, 280, 418, 92, true);
        button(T(L"Chép kết quả", L"Copy result"), kCopy, 380, 418, 104);
        button(T(L"Đóng", L"Close"), IDCANCEL, 492, 418, 92);
    }

    std::wstring convert(const std::wstring& text) {
        remember_(selected(kFrom), selected(kTo));
        std::wstring s = toW(vk::decode(to16(text), static_cast<vk::Charset>(selected(kFrom))));
        if (int tone = selected(kTone)) s = toW(vk::withToneStyle(to16(s), tone == 2));
        if (checked(kPlain)) s = removeMarks(s);
        s = changeCase(s, selected(kCase));
        return toW(vk::encode(to16(s), static_cast<vk::Charset>(selected(kTo))));
    }

    bool pickFile(bool save, std::wstring& path) {
        wchar_t buffer[MAX_PATH] = L"";
        wcsncpy_s(buffer, path.c_str(), _TRUNCATE);
        OPENFILENAMEW o{sizeof(o)};
        o.hwndOwner = hwnd_;
        o.lpstrFilter = L"*.txt\0*.txt\0*.*\0*.*\0";
        o.lpstrFile = buffer;
        o.nMaxFile = static_cast<DWORD>(std::size(buffer));
        o.Flags = OFN_NOCHANGEDIR | (save ? OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST : OFN_FILEMUSTEXIST);
        if (!(save ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o))) return false;
        path = buffer;
        return true;
    }

    void convertFile() {
        std::wstring path;
        if (!pickFile(false, path)) return;
        std::ifstream in(path, std::ios::binary | std::ios::ate);
        const std::streamoff size = in ? static_cast<std::streamoff>(in.tellg()) : -1;
        if (size < 0) return warn(T(L"Không mở được file này.", L"Could not open this file."));
        if (size > 50 * 1024 * 1024) return warn(T(L"File quá lớn, tối đa 50 MB.", L"The file is too large (50 MB at most)."));
        std::string raw(static_cast<size_t>(size), '\0');
        in.seekg(0);
        in.read(raw.data(), size);
        in.close();
        if (raw.find('\0') != std::string::npos && raw.compare(0, 2, "\xFF\xFE") != 0)
            return warn(T(L"Đây không phải file văn bản thuần (.txt). File Word hãy chép chữ rồi dùng \"Chuyển clipboard\".",
                          L"This is not a plain text file. For Word files, copy the text and use \"Convert clipboard\"."));
        const std::wstring result = convert(decodeFile(raw, static_cast<vk::Charset>(selected(kFrom))));
        size_t dot = path.find_last_of(L'.'), slash = path.find_last_of(L'\\');
        if (dot == std::wstring::npos || (slash != std::wstring::npos && dot < slash)) dot = path.size();
        path.insert(dot, L"_moi");   // không ghi đè file gốc
        if (!pickFile(true, path)) return;
        const std::string out = encodeFile(result, static_cast<vk::Charset>(selected(kTo)));
        std::ofstream file(path, std::ios::binary);
        file.write(out.data(), static_cast<std::streamsize>(out.size()));
        file.close();
        if (!file) return warn(T(L"Không ghi được file.", L"Could not write the file."));
        MessageBoxW(hwnd_, (std::wstring(T(L"Đã lưu: ", L"Saved: ")) + path).c_str(), T(L"Chuyển mã", L"Converter"), MB_ICONINFORMATION);
    }

    void command(int id, int) override {
        switch (id) {
            case IDCANCEL: return close();
            case IDOK:
            case kConvert:
                SetWindowTextW(item(kOutput), convert(text(kInput)).c_str());
                return;
            case kFile: return convertFile();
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
