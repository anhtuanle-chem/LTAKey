// Theo dõi chữ đang gõ, ghép dấu (qua VietEngine) và gõ tắt.
#pragma once
#include <istream>
#include <map>
#include <string>

#include "viet_engine.h"

namespace vk {

class Composer {
public:
    Edit key(char16_t ch);     // ký tự in được (kể cả dấu cách)
    Edit delimiter();          // Enter / Tab: chỉ trả về phần cần sửa trước phím đó
    Edit backspace();
    void reset();
    void loadMacros(std::istream& utf8);   // định dạng evkmacro.txt: tắt||nội dung

    bool vietnamese = true;
    bool macrosEnabled = true;
    VietEngine engine;

private:
    std::u16string token() const;          // phần sau dấu cách cuối cùng
    const std::u16string* findMacro() const;
    Edit apply(const Edit& e, char16_t typed);

    std::u16string screen_;    // chữ đã hiện trên màn hình kể từ lần reset gần nhất
    std::u16string raw_;       // các phím đã gõ của từ hiện tại
    bool rawValid_ = true;     // false khi đã xoá lùi nên không còn biết chắc phím gốc
    std::map<std::u16string, std::u16string> macros_;
};

Edit diff(const std::u16string& before, const std::u16string& after);
std::u16string fromUtf8(const std::string& s);

}  // namespace vk
