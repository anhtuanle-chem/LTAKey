// Kiểm tra chính tả bằng Claude: soạn câu hỏi, đọc câu trả lời, tìm lại vị trí lỗi trong văn bản.
// Không gọi mạng ở đây, xem app/ai_check.
#pragma once
#include <string>
#include <vector>

namespace vk {

struct AiFix {
    std::u16string before, wrong, right, reason;   // before: đoạn ngay trước chỗ sai, để biết là chỗ nào
};

enum class AiStatus {
    Ok, NoConnection, BadKey, NoMoney, NotAllowed, NoModel, TooLong, TooMany, Busy, Refused, Unreadable, Other
};

struct AiReply {
    AiStatus status = AiStatus::Other;
    std::vector<AiFix> fixes;
    std::u16string detail;   // câu báo lỗi của máy chủ
    int tokens = 0;          // tổng số token đã dùng
};

struct FoundFix { size_t pos, fix; };   // fix: chỉ số trong danh sách

std::string aiRequest(const std::u16string& text, const std::string& model, bool modernTone, bool english);
bool aiUsesFallback(const std::string& model);   // cần thêm header anthropic-beta
AiReply readAiReply(int httpStatus, const std::string& body);
// Vị trí từng lỗi, xếp theo thứ tự trong văn bản. Lỗi không chắc nằm ở đâu thì bỏ, không đoán.
std::vector<FoundFix> locateFixes(const std::u16string& text, const std::vector<AiFix>& fixes);

}  // namespace vk
