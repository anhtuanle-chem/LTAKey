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
    // Một đoạn đã gửi, để đặt câu trả lời về đúng chỗ dù trong lúc chờ đã gõ thêm hay đã gửi đoạn khác
    struct Sent {
        std::u16string text, context;   // context: toàn bộ chữ vừa gõ lúc gửi
        size_t start = 0;               // text bắt đầu ở đâu trong context
        unsigned place = 0;             // lần thứ mấy sang chỗ gõ khác, xem reset()
    };
    // Trả về đoạn nên gửi, rỗng nếu chưa đáng gửi: quá ngắn, không phải tiếng Việt, chưa có gì mới.
    // paused: đã ngừng tay. Còn đang gõ thì bỏ chữ cuối nếu nó đang dở.
    std::u16string passage(const std::u16string& recent, bool paused = true);
    const Sent& sent() const { return sent_; }   // đoạn passage() trả về gần nhất
    void answered(const std::u16string& recent, const Sent& sent, const std::vector<AiFix>& fixes);
    Hint next(const std::u16string& recent);   // gợi ý kế tiếp còn đúng chỗ, rỗng nếu hết
    void ignore(const Hint& h);                // đừng gợi ý lại lỗi này
    bool ignores(const std::u16string& wrong) const;
    void retry() { sent_.text.clear(); }       // lần gửi vừa rồi hỏng: cho gửi lại đúng đoạn đó
    unsigned place() const { return place_; }
    void reset();                              // người dùng đã sang chỗ khác

private:
    Sent sent_;
    unsigned place_ = 0;
    std::vector<Hint> waiting_;       // theo thứ tự trong chữ vừa gõ
    std::deque<std::u16string> ignored_;
};

// Chỗ này còn nguyên và là trọn từ
bool hintFits(const std::u16string& recent, const Hint& h);

}  // namespace vk
