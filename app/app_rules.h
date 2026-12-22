// Cài đặt riêng cho từng ứng dụng, theo tên file .exe. Không gọi Windows API.
// Có thể kèm mẫu tiêu đề cửa sổ: chrome.exe "*Google Docs*;*Gmail*" = off
// Mỗi dòng: "code.exe = off", "winword.exe = on charset=tcvn3 method=vni macro=off send=clipboard"
#pragma once
#include <map>
#include <string>
#include <utility>

enum class AppMode { Default, Off, On };   // theo chế độ chung / luôn tắt / luôn bật

struct AppRule {
    AppMode mode = AppMode::Default;
    int charset = -1, method = -1;         // -1: theo cài đặt chung
    int macros = -1;                       // 0 tắt, 1 bật
    int engine = -1;                       // 0: luôn dùng hook, kể cả khi đang chọn cơ chế IME
    int send = -1;                         // 0 một lượt, 1 từng phím, 2 clipboard
    int suggestFix = -1;                   // sửa lỗi dấu khi có gợi ý: 0 tắt, 1 ký tự đệm, 2 bôi đen
    bool empty() const {
        return mode == AppMode::Default && charset < 0 && method < 0 && macros < 0 && send < 0 && engine < 0 && suggestFix < 0;
    }
    bool operator==(const AppRule& o) const {
        return mode == o.mode && charset == o.charset && method == o.method && macros == o.macros && send == o.send &&
               engine == o.engine && suggestFix == o.suggestFix;
    }
};

extern const wchar_t* const kCharsetKeys[];   // tên dùng trong apps.txt, theo thứ tự vk::Charset
extern const int kCharsetKeyCount;
extern const wchar_t* const kMethodKeys[];    // theo thứ tự vk::InputMethod
extern const int kMethodKeyCount;

class AppRules {
public:
    AppRule find(const std::wstring& exe) const;
    // Quy tắc theo tiêu đề đè lên từng mục của quy tắc chung của ứng dụng
    AppRule find(const std::wstring& exe, const std::wstring& title) const;
    bool usesTitles(const std::wstring& exe) const;

    // Khoá trong all(): "code.exe" hoặc "code.exe|mẫu tiêu đề" (tên file không thể có dấu |)
    static std::wstring key(const std::wstring& exe, const std::wstring& title);
    static std::pair<std::wstring, std::wstring> split(const std::wstring& key);
    static bool matches(const std::wstring& patterns, const std::wstring& title);   // * ? và ; ngăn các mẫu
    void setMode(const std::wstring& exe, AppMode m);   // giữ các mục khác của ứng dụng đó

    void set(const std::wstring& key, const AppRule& rule);
    const std::map<std::wstring, AppRule>& all() const { return rules_; }

    std::wstring serialize() const;
    // Dòng sai bị bỏ qua; badLine nhận số dòng sai đầu tiên (từ 1), 0 nếu đúng cả
    static AppRules parse(const std::wstring& text, int* badLine = nullptr);

    // "  C:\Apps\Code.EXE " -> "code.exe", "code" -> "code.exe"
    static std::wstring normalize(const std::wstring& name);

private:
    std::map<std::wstring, AppRule> rules_;
};
