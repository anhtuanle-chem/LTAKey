// Quyết định khi nào nhờ AI soát chữ vừa gõ, và gợi ý nào còn đúng chỗ khi câu trả lời về.
// Không gọi mạng và không ghi lại gì, chỉ nhớ trong bộ nhớ.
#pragma once
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

#include "ai_spelling.h"

namespace vk {

// Chỗ cần sửa trong chữ vừa gõ (Composer::recent)
struct Hint {
    size_t pos = 0;
    std::u16string wrong, right;
    explicit operator bool() const { return !wrong.empty(); }
};

class LiveCheck {
public:
    // Trả về đoạn nên gửi, rỗng nếu chưa đáng gửi: quá ngắn, không phải tiếng Việt, chưa có gì mới.
    // paused: đã ngừng tay. Còn đang gõ thì bỏ chữ cuối nếu nó đang dở.
    std::u16string passage(const std::u16string& recent, bool paused = true);
    void answered(const std::u16string& recent, const std::vector<AiFix>& fixes);   // cho đoạn passage() trả về gần nhất
    Hint next(const std::u16string& recent);   // gợi ý kế tiếp còn đúng chỗ, rỗng nếu hết
    void ignore(const Hint& h);                // đừng gợi ý lại lỗi này
    bool ignores(const std::u16string& wrong) const;
    void reset();                              // người dùng đã sang chỗ khác

private:
    std::u16string sent_, context_;   // context_: toàn bộ chữ vừa gõ lúc gửi
    size_t start_ = 0;                // sent_ bắt đầu ở đâu trong context_
    std::deque<Hint> waiting_;
    std::deque<std::u16string> ignored_;
};

// Chỗ này còn nguyên và là trọn từ
bool hintFits(const std::u16string& recent, const Hint& h);

}  // namespace vk
