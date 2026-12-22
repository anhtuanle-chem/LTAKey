// Lớp nối giữa VietKey và ukengine (UniKey). Không để lộ header của ukengine ra ngoài.
#pragma once
#include <memory>
#include <string>

namespace vk {

struct Edit {
    size_t backspaces = 0;
    std::u16string insert;
    bool passThrough = false;  // true: cứ để phím gốc đi tiếp, không sửa gì
};

enum class InputMethod { Telex, TelexBrackets, SimpleTelex, Vni, Viqr };

class VietEngine {
public:
    VietEngine();
    ~VietEngine();
    void setMethod(InputMethod m);
    void setModernTone(bool on);   // false: hòa, thủy   true: hoà, thuỷ
    Edit key(char16_t ch);
    Edit backspace();
    void reset();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace vk
