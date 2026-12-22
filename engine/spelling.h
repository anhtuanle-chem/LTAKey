// Kiểm tra chính tả tiếng Việt: luật cấu tạo âm tiết và danh sách lỗi thường gặp.
// Không có từ điển đầy đủ, nên từ đúng cấu tạo mà dùng sai nghĩa chỉ bắt được nếu có trong danh sách.
#pragma once
#include <map>
#include <string>
#include <vector>

namespace vk {

struct SpellIssue {
    size_t pos, length;
    std::u16string suggestion;   // rỗng: không có gợi ý
};

class Speller {
public:
    Speller();
    // Thêm từ file người dùng, mỗi dòng "sai = đúng"; "từ = từ" để không báo lỗi từ đó nữa.
    // Trả về số dòng sai đầu tiên, 0 nếu đúng cả.
    int setUserWords(const std::u16string& text);
    std::vector<SpellIssue> check(const std::u16string& text) const;
    // Lỗi thường gặp nằm ngay cuối đoạn chữ (dùng khi đang gõ); false nếu không có
    bool checkTail(const std::u16string& text, std::u16string& wrong, std::u16string& right) const;

private:
    const std::u16string* find(const std::u16string& phrase) const;
    std::map<std::u16string, std::u16string> common_, user_;
};

bool validSyllable(const std::u16string& word);   // chữ hoa hay thường đều được

}  // namespace vk
