// Kiểm tra chính tả tiếng Việt: luật cấu tạo âm tiết và danh sách lỗi thường gặp.
// Nếu có từ điển thì thêm: cụm hai chữ không có trong từ điển nhưng rất gần một từ có thật.
// Không hiểu ngữ cảnh, nên hai từ đều có thật mà dùng lẫn thì không bắt được.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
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
    bool checkTail(const std::u16string& text, std::u16string& wrong, std::u16string& right, size_t* pos = nullptr) const;
    // Từ cuối là các phím gốc, vì ghép dấu thì sai cấu tạo ("dugj" là "dụng" thiếu n). typed: Composer::undone().
    // Trả về chữ đúng khi khá chắc, rỗng nếu có thể là tiếng Anh.
    std::u16string meant(const std::u16string& text, const std::u16string& typed) const;

private:
    bool lastWord(const std::u16string& tail, std::u16string& wrong, std::u16string& right) const;
    const std::u16string* find(const std::u16string& phrase) const;
    // Từ gần giống nhất với cụm hai chữ này, rỗng nếu cụm đó ổn hoặc không có gì gần
    std::u16string nearWord(const std::u16string& a, const std::u16string& b) const;
    // Chữ này không phải tiếng Việt (sai cấu tạo hoặc không từ nào dùng); before, after: chữ đứng cạnh, rỗng nếu không có
    bool misspelled(const std::u16string& word, const std::u16string& before, const std::u16string& after) const;
    // Chữ đúng gần nhất với một chữ gõ sai, ưu tiên chữ ghép được với chữ đứng cạnh
    std::u16string nearest(const std::u16string& word, const std::u16string& before, const std::u16string& after) const;
    std::u16string unglue(const std::u16string& w, size_t pieces) const;
    bool known(const std::u16string& phrase) const;
    std::u16string swapped(const std::u16string& w) const;
    bool joins(const std::u16string& word, const std::u16string& before, const std::u16string& after) const;
    size_t uses(const std::u16string& key) const;   // số từ trong từ điển có âm tiết này
    bool known(const std::u16string* words, size_t count) const;
    std::u16string lookUp(const std::u16string& key) const;

    std::map<std::u16string, std::u16string> common_, user_;
    struct Entry { uint64_t hash; uint32_t offset; };
    std::vector<Entry> words_;      // từ 1-4 chữ, xếp theo hash
    std::unordered_map<std::u16string, uint32_t> uses_;
    std::string source_;            // nội dung từ điển, để lấy lại cách viết của từ
};

// Đổi cách đặt dấu ở vần oa, oe, uy: hòa <-> hoà. Chữ khác giữ nguyên.
bool isVietnameseLetter(char16_t c);   // gồm cả chữ Latin không dấu
std::u16string withToneStyle(const std::u16string& text, bool modern);
bool validSyllable(const std::u16string& word);   // chữ hoa hay thường đều được

}  // namespace vk
