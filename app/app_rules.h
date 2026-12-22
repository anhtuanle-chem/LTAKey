// Chế độ gõ riêng cho từng ứng dụng, theo tên file .exe. Không gọi Windows API.
#pragma once
#include <map>
#include <string>

enum class AppMode { Default, Off, On };   // theo chế độ chung / luôn tắt / luôn bật

class AppRules {
public:
    AppMode mode(const std::wstring& exe) const;
    void set(const std::wstring& exe, AppMode m);

    std::wstring list(AppMode m) const;    // mỗi dòng một tên, xuống dòng \r\n
    // Thêm mọi tên trong danh sách. Trả về tên đầu tiên đã có ở chế độ khác, rỗng nếu ổn.
    std::wstring addList(const std::wstring& text, AppMode m);

    std::wstring serialize() const;        // dạng "code.exe=off"
    static AppRules parse(const std::wstring& text);

    // "  C:\Apps\Code.EXE " -> "code.exe", "code" -> "code.exe"
    static std::wstring normalize(const std::wstring& name);

private:
    std::map<std::wstring, AppMode> rules_;
};
