#include "live_check.h"

#include <algorithm>

#include "spelling.h"

namespace vk {
namespace {

constexpr size_t kLongest = 300;    // số chữ cái tối đa mỗi lần gửi
constexpr size_t kReach = 200;      // lỗi cách con trỏ xa hơn thì không gợi ý, vì phải xoá lùi và gõ lại quá nhiều
constexpr size_t kFewestWords = 3;

bool wordChar(char16_t c) { return (c >= u'0' && c <= u'9') || isVietnameseLetter(c); }

size_t countWords(const std::u16string& s) {
    size_t n = 0;
    for (size_t i = 0; i < s.size(); ++i) n += wordChar(s[i]) && (!i || !wordChar(s[i - 1]));
    return n;
}

bool sentenceEnd(char16_t c) { return c == u'.' || c == u'!' || c == u'?'; }

}  // namespace

std::u16string LiveCheck::passage(const std::u16string& recent, bool paused) {
    // Câu đang gõ và câu trước đó, để AI có ngữ cảnh
    size_t start = recent.size() > kLongest ? recent.size() - kLongest : 0;
    if (start) {
        const size_t space = recent.find(u' ', start);
        start = space == std::u16string::npos ? recent.size() : space + 1;
    }
    size_t ends = 0;
    for (size_t i = recent.size(); i > start + 1; --i)
        if (recent[i - 1] == u' ' && sentenceEnd(recent[i - 2]) && i < recent.size() && ++ends == 2) {
            start = i;
            break;
        }
    std::u16string text = recent.substr(start);
    if (!paused)
        while (!text.empty() && wordChar(text.back())) text.pop_back();
    while (!text.empty() && text.back() == u' ') text.pop_back();
    const bool accents = std::any_of(text.begin(), text.end(), [](char16_t c) { return c >= 0x80 && isVietnameseLetter(c); });
    if (!accents || countWords(text) < kFewestWords || text == sent_.text) return {};
    sent_ = {text, recent, start, place_};
    return text;
}

// Chỗ sai giờ nằm đâu. Phía trước nó có thể đã được sửa (nhận gợi ý khác), nhưng chữ sát hai bên phải còn nguyên.
static size_t whereNow(const std::u16string& recent, const LiveCheck::Sent& sent, size_t pos, size_t length) {
    constexpr size_t kBefore = 15, kAfter = 8;
    const std::u16string after = sent.text.substr(pos + length, kAfter);
    auto same = [&](size_t p) { return p + length + after.size() <= recent.size() && !recent.compare(p + length, after.size(), after); };
    const size_t was = sent.start + pos;
    if (!recent.compare(0, was + length, sent.context, 0, was + length) && same(was)) return was;
    const size_t from = pos > kBefore ? pos - kBefore : 0;
    if (from == pos) return std::u16string::npos;
    const size_t p = recent.rfind(sent.text.substr(from, pos + length - from));
    return p != std::u16string::npos && same(p + pos - from) ? p + pos - from : std::u16string::npos;
}

void LiveCheck::answered(const std::u16string& recent, const Sent& sent, const std::vector<AiFix>& fixes) {
    if (sent.text.empty() || sent.place != place_) return;
    for (const FoundFix& f : locateFixes(sent.text, fixes)) {
        const Hint h{whereNow(recent, sent, f.pos, fixes[f.fix].wrong.size()), fixes[f.fix].wrong, fixes[f.fix].right};
        // Câu trả lời của AI là chữ lạ: chỉ nhận một cụm ngắn, không có xuống dòng
        const bool sane = h.pos != std::u16string::npos && h.right.size() <= h.wrong.size() + 20 && std::none_of(h.right.begin(), h.right.end(), [](char16_t c) { return c < u' '; });
        if (!sane || ignores(h.wrong)) continue;
        waiting_.erase(std::remove_if(waiting_.begin(), waiting_.end(), [&](const Hint& w) { return w.pos < h.pos + h.wrong.size() && h.pos < w.pos + w.wrong.size(); }), waiting_.end());
        waiting_.insert(std::find_if(waiting_.begin(), waiting_.end(), [&](const Hint& w) { return w.pos > h.pos; }), h);
    }
}

Hint LiveCheck::next(const std::u16string& recent) {
    while (!waiting_.empty()) {
        const Hint h = waiting_.back();   // gần con trỏ nhất trước: sửa xong thì các chỗ phía trước không bị xê dịch
        waiting_.pop_back();
        if (hintFits(recent, h) && !ignores(h.wrong)) return h;
    }
    return {};
}

void LiveCheck::ignore(const Hint& h) {
    if (h.wrong.empty() || ignores(h.wrong)) return;
    ignored_.push_back(h.wrong);
    if (ignored_.size() > 50) ignored_.pop_front();
}

bool LiveCheck::ignores(const std::u16string& wrong) const { return std::find(ignored_.begin(), ignored_.end(), wrong) != ignored_.end(); }

void LiveCheck::reset() {
    ++place_;
    sent_ = {};
    waiting_.clear();
}

bool hintFits(const std::u16string& recent, const Hint& h) {
    const size_t end = h.pos + h.wrong.size();
    return h && end <= recent.size() && recent.size() - h.pos <= kReach && recent.compare(h.pos, h.wrong.size(), h.wrong) == 0 &&
           (!h.pos || !wordChar(recent[h.pos - 1])) && (end == recent.size() || !wordChar(recent[end]));
}

}  // namespace vk
