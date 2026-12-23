// Theo dõi chữ đang gõ, ghép dấu (qua VietEngine) và gõ tắt.
#pragma once
#include <ctime>
#include <istream>
#include <map>
#include <string>

#include "charset_out.h"
#include "viet_engine.h"

namespace vk {

class Composer {
public:
    Edit key(char16_t ch);     // ký tự in được (kể cả dấu cách)
    Edit delimiter(bool enter = false);    // Enter / Tab: chỉ trả về phần cần sửa trước phím đó
    Edit restoreWord();        // trả từ đang gõ về phím gốc; passThrough nếu không có gì để trả
    Edit backspace();
    // Thay một đoạn trong recent(); phần sau đoạn đó được xoá lùi rồi gõ lại
    Edit fix(size_t pos, size_t length, const std::u16string& right);
    void reset();
    bool newLine() const { return capNext_ && screen_.empty(); }   // vừa Enter, chưa gõ gì
    const std::u16string& recent() const { return screen_; }   // chữ vừa gõ, để kiểm tra chính tả
    // Từ vừa gõ xong nếu cứ bỏ dấu theo phím đã bấm, khi engine đã để nguyên phím vì không phải tiếng Việt ("nhuwg" là "nhưg").
    // Rỗng nếu không có, hoặc findSlips tắt
    const std::u16string& undone() const { return undone_; }
    bool macroStarts() const;  // các phím vừa gõ có thể là phần đầu của một từ gõ tắt
    void loadMacros(std::istream& utf8);   // định dạng evkmacro.txt: tắt||nội dung

    bool vietnamese = true;
    bool macrosEnabled = true;
    bool macrosWhenOff = true;             // vẫn dùng gõ tắt khi tắt tiếng Việt
    bool autoCapitalize = false;           // viết hoa sau Enter và sau . ! ?
    Charset charset = Charset::Unicode;    // đổi xong phải gọi reset()
    VietEngine engine;
    bool findSlips = false;                // tính undone(), để nhắc chính tả
    VietEngine loose;                      // như engine nhưng không kiểm tra cấu tạo từ, chỉ dùng cho undone()

private:
    Edit type(char16_t ch, char16_t shown);
    std::u16string slipOf(const std::u16string& keys);
    std::u16string token() const;          // phần sau dấu cách cuối cùng
    const std::u16string* findMacro() const;
    Edit apply(const Edit& e, char16_t typed);
    Edit expand(const std::u16string& content, const char16_t* tail);
    Edit change(const std::u16string& before, const std::u16string& after) const;

    // Chữ đã hiện trên màn hình kể từ lần reset gần nhất, luôn là Unicode.
    // Chỉ đổi sang bảng mã đích khi tính phần cần sửa.
    std::u16string screen_;
    std::u16string raw_;       // các phím đã gõ của từ hiện tại
    std::u16string undone_;
    bool sentenceEnd_ = false; // vừa gõ . ! ?
    bool capNext_ = false;     // chữ cái tiếp theo cần viết hoa
    bool rawValid_ = true;     // false khi đã xoá lùi nên không còn biết chắc phím gốc
    std::map<std::u16string, std::u16string> macros_;
};

// Nội dung gõ tắt sau khi thay %dd/MM/yyyy%... bằng ngày giờ và bỏ dấu | đánh dấu con trỏ.
struct Expanded {
    std::u16string text;
    bool caret = false;
    size_t after = 0;   // số đơn vị UTF-16 nằm sau con trỏ
};
Expanded expandMacro(const std::u16string& content, const std::tm& now);

// Số lần bấm mũi tên trái để qua phần đuôi dài units: dấu tổ hợp và cặp thay thế tính là một
size_t arrowsFor(const std::u16string& text, size_t units);

Edit diff(const std::u16string& before, const std::u16string& after);
std::u16string fromUtf8(const std::string& s);

}  // namespace vk
