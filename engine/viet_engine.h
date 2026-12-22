// Lớp nối giữa LTAKey và ukengine (UniKey). Không để lộ header của ukengine ra ngoài.
#pragma once
#include <array>
#include <memory>
#include <string>

namespace vk {

struct Edit {
    size_t backspaces = 0;
    std::u16string insert;
    bool passThrough = false;  // true: cứ để phím gốc đi tiếp, không sửa gì
    bool macro = false;        // phần chèn đến từ gõ tắt
    bool caret = false;        // gõ tắt có đặt con trỏ: phím vừa bấm bị bỏ, không chèn thêm
    size_t left = 0;           // số đơn vị UTF-16 ở cuối phần chèn mà con trỏ phải đứng trước
};

// Thứ tự được lưu trong settings.ini, chỉ thêm vào cuối
enum class InputMethod { Telex, TelexBrackets, SimpleTelex, Vni, Viqr, TelexVni, User };
constexpr int kInputMethodCount = 7;

struct EngineOptions {
    bool freeMarking = true;         // bỏ dấu tự do ở cuối từ
    bool modernTone = false;         // hoà, thuỷ thay cho hòa, thủy
    bool spellCheck = true;
    bool autoRestore = true;         // trả lại phím gốc khi từ không phải tiếng Việt
    bool foreignConsonants = false;  // cho f, j, w, z đứng đầu từ như phụ âm
};

using KeyMap = std::array<int, 256>;

// Bảng phím tự định nghĩa, mỗi dòng "phím = tác dụng", xem defaultKeyMapText().
// Trả về số dòng sai đầu tiên (từ 1), 0 nếu đúng cả.
int parseKeyMap(const std::u16string& text, KeyMap& out);
std::u16string defaultKeyMapText();

class VietEngine {
public:
    VietEngine();
    ~VietEngine();
    void setMethod(InputMethod m);
    void setUserKeyMap(const KeyMap& map);
    void setOptions(const EngineOptions& o);
    bool escapes(char16_t ch) const;   // ch có thể bị thay thế bởi phím sau (\\ trong VIQR)
    Edit key(char16_t ch);
    Edit backspace();
    Edit restore();                  // trả từ đang gõ về đúng các phím đã bấm
    void reset();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace vk
