// Kiểm tra chính tả bằng AI: soạn câu hỏi, đọc câu trả lời, tìm lại vị trí lỗi trong văn bản.
// Không gọi mạng ở đây, xem app/ai_check.
#pragma once
#include <string>
#include <vector>

namespace vk {

// Cách nói chuyện với máy chủ. Trừ Claude, các hãng khác đều nhận kiểu "chat completions" của OpenAI,
// chỉ khác mức ép câu trả lời theo mẫu: theo đúng mẫu, chỉ cần là JSON, hoặc không ép.
enum class AiApi { Claude, ChatSchema, ChatJson, ChatPlain };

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
    int waitSeconds = 0;     // máy chủ bảo đợi bao lâu khi hết lượt, 0: không nói
    bool daily = false;      // hết lượt của cả ngày
};

struct FoundFix { size_t pos, fix; };   // fix: chỉ số trong danh sách

// typing: người dùng còn đang gõ nên cần trả lời nhanh, câu hỏi và câu trả lời đều rút gọn, không có lý do
// grammar: tìm cả lỗi ngữ pháp
std::string aiRequest(AiApi api, const std::u16string& text, const std::string& model, bool modernTone, bool english,
                      bool typing = false, bool lowEffort = false, bool grammar = false);
bool aiUsesFallback(const std::string& model);   // cần thêm header anthropic-beta
AiReply readAiReply(AiApi api, int httpStatus, const std::string& body);
// Máy chủ không nhận yêu cầu (không có model đó, không hiểu mẫu trả lời...) mà không phải vì key: nên hỏi lại bằng ChatPlain
bool aiFormatRejected(int httpStatus, const std::string& body);
// Tên các model viết được chữ trong câu trả lời của GET /models
std::vector<std::string> readAiModels(const std::string& body);
// Vị trí từng lỗi, xếp theo thứ tự trong văn bản. Lỗi không chắc nằm ở đâu thì bỏ, không đoán.
std::vector<FoundFix> locateFixes(const std::u16string& text, const std::vector<AiFix>& fixes);

}  // namespace vk
