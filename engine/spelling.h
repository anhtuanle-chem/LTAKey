// Kiểm tra chính tả tiếng Việt: luật cấu tạo âm tiết và danh sách lỗi thường gặp.
// Nếu có từ điển thì thêm: cụm hai chữ không có trong từ điển nhưng rất gần một từ có thật.
// Không hiểu ngữ cảnh, nên hai từ đều có thật mà dùng lẫn thì không bắt được.
#pragma once
#include <cstdint>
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
    // Từ điển UTF-8, mỗi dòng một từ. Trả về số từ ghép đọc được.
    size_t loadDictionary(std::string utf8);
    bool hasDictionary() const { return !words_.empty(); }
    std::vector<SpellIssue> check(const std::u16string& text) const;
    // Người dùng đã ghi "từ = từ", nghĩa là không báo lỗi từ này
    bool accepts(const std::u16string& phrase) const;
    bool modernTone = false;        // cách đặt dấu của phần gợi ý
    // Lỗi thường gặp nằm ngay cuối đoạn chữ (dùng khi đang gõ); false nếu không có
    bool checkTail(const std::u16string& text, std::u16string& wrong, std::u16string& right) const;

private:
    const std::u16string* find(const std::u16string& phrase) const;
    // Từ gần giống nhất với cụm hai chữ này, rỗng nếu cụm đó ổn hoặc không có gì gần
    std::u16string nearWord(const std::u16string& a, const std::u16string& b) const;
    bool known(const std::u16string* words, size_t count) const;
    std::u16string lookUp(const std::u16string& key) const;

    std::map<std::u16string, std::u16string> common_, user_;
    struct Entry { uint64_t hash; uint32_t offset; };
    std::vector<Entry> words_;      // từ ghép 2-4 chữ, xếp theo hash
    std::string source_;            // nội dung từ điển, để lấy lại cách viết của từ
};

// Đổi cách đặt dấu ở vần oa, oe, uy: hòa <-> hoà. Chữ khác giữ nguyên.
std::u16string withToneStyle(const std::u16string& text, bool modern);
bool validSyllable(const std::u16string& word);   // chữ hoa hay thường đều được

}  // namespace vk
