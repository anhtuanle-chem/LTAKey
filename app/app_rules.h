// Cài đặt riêng cho từng ứng dụng, theo tên file .exe. Không gọi Windows API.
// Mỗi dòng: "code.exe = off", "winword.exe = on charset=tcvn3 method=vni macro=off send=clipboard"
#pragma once
#include <map>
#include <string>

enum class AppMode { Default, Off, On };   // theo chế độ chung / luôn tắt / luôn bật

struct AppRule {
    AppMode mode = AppMode::Default;
    int charset = -1, method = -1;         // -1: theo cài đặt chung
    int macros = -1;                       // 0 tắt, 1 bật
    int engine = -1;                       // 0: luôn dùng hook, kể cả khi đang chọn cơ chế IME
    int send = -1;                         // 0 một lượt, 1 từng phím, 2 clipboard
    bool empty() const {
        return mode == AppMode::Default && charset < 0 && method < 0 && macros < 0 && send < 0 && engine < 0;
    }
};

extern const wchar_t* const kCharsetKeys[];   // tên dùng trong apps.txt, theo thứ tự vk::Charset
extern const int kCharsetKeyCount;
extern const wchar_t* const kMethodKeys[];    // theo thứ tự vk::InputMethod
extern const int kMethodKeyCount;

class AppRules {
public:
    AppRule find(const std::wstring& exe) const;
    void setMode(const std::wstring& exe, AppMode m);   // giữ các mục khác của ứng dụng đó

    void set(const std::wstring& exe, const AppRule& rule);
    const std::map<std::wstring, AppRule>& all() const { return rules_; }

    std::wstring serialize() const;
    // Dòng sai bị bỏ qua; badLine nhận số dòng sai đầu tiên (từ 1), 0 nếu đúng cả
    static AppRules parse(const std::wstring& text, int* badLine = nullptr);

    // "  C:\Apps\Code.EXE " -> "code.exe", "code" -> "code.exe"
    static std::wstring normalize(const std::wstring& name);

private:
    std::map<std::wstring, AppRule> rules_;
};
