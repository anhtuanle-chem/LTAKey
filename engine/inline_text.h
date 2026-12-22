// Phần chữ đang soạn của cơ chế IME: mỗi phím cho ra nội dung mới của từ, thay cho số lần Backspace.
#pragma once
#include <string>

#include "composer.h"

namespace vk {

class InlineText {
public:
    struct Step {
        bool eat = false;      // false: ứng dụng tự nhận phím này, sau khi áp dụng phần dưới
        bool end = false;      // chốt chữ, không sửa nữa
        bool same = false;     // text không đổi so với trước phím này: không cần ghi lại
        std::u16string text;   // nội dung hiện tại của phần đang soạn
        size_t left = 0;       // con trỏ đứng trước chừng này đơn vị cuối của text
    };

    explicit InlineText(Composer& c) : composer_(c) {}
    Step key(char16_t ch);
    Step backspace();
    Step delimiter(bool enter);   // Enter / Tab
    Step restore();               // trả về phím gốc
    Step stop();                  // mũi tên, Ctrl+..., đổi cửa sổ
    void abandon();               // ứng dụng đã tự chốt chữ
    bool active() const { return !text_.empty(); }

private:
    bool apply(const Edit& e);
    Step finish(bool eat, bool same);

    Composer& composer_;
    std::u16string text_;
};

}  // namespace vk
