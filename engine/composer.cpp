#include "composer.h"

#include <algorithm>

namespace vk {

std::u16string fromUtf8(const std::string& s) {
    std::u16string out;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = s[i];
        int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
        char32_t cp = extra ? c & (0x3F >> extra) : c;
        if (i + extra >= s.size()) break;
        for (int k = 1; k <= extra; ++k) cp = (cp << 6) | (s[i + k] & 0x3F);
        i += extra + 1;
        if (cp >= 0x10000) {
            cp -= 0x10000;
            out += static_cast<char16_t>(0xD800 + (cp >> 10));
            out += static_cast<char16_t>(0xDC00 + (cp & 0x3FF));
        } else {
            out += static_cast<char16_t>(cp);
        }
    }
    return out;
}

Edit diff(const std::u16string& before, const std::u16string& after) {
    size_t p = 0;
    while (p < before.size() && p < after.size() && before[p] == after[p]) ++p;
    return {before.size() - p, after.substr(p), false};
}

namespace {

std::u16string number(int v, size_t width) {
    std::string s = std::to_string(v);
    if (s.size() < width) s.insert(0, width - s.size(), '0');
    return {s.begin(), s.end()};
}

// Mẫu ngày giờ kiểu dd/MM/yyyy HH:mm. false nếu có chữ không phải ký hiệu ngày giờ.
bool formatTime(const std::u16string& pattern, const std::tm& t, std::u16string& out) {
    static const char16_t* const days[] = {u"Chủ nhật", u"Thứ hai", u"Thứ ba", u"Thứ tư", u"Thứ năm", u"Thứ sáu", u"Thứ bảy"};
    out.clear();
    bool any = false;
    for (size_t i = 0; i < pattern.size();) {
        const char16_t c = pattern[i];
        size_t n = 1;
        if (std::u16string(u" /-:.,").find(c) != std::u16string::npos) {
            out += c;
            ++i;
            continue;
        }
        while (i + n < pattern.size() && pattern[i + n] == c) ++n;
        const int hour12 = t.tm_hour % 12 ? t.tm_hour % 12 : 12;
        if (c == u'd' && n == 4) out += days[t.tm_wday];
        else if (c == u'd' && n <= 2) out += number(t.tm_mday, n);
        else if (c == u'M' && n <= 2) out += number(t.tm_mon + 1, n);
        else if (c == u'y' && n == 4) out += number(t.tm_year + 1900, 4);
        else if (c == u'y' && n == 2) out += number(t.tm_year % 100, 2);
        else if (c == u'H' && n <= 2) out += number(t.tm_hour, n);
        else if (c == u'h' && n <= 2) out += number(hour12, n);
        else if (c == u'm' && n <= 2) out += number(t.tm_min, n);
        else if (c == u's' && n <= 2) out += number(t.tm_sec, n);
        else if (c == u't' && n == 2) out += t.tm_hour < 12 ? u"AM" : u"PM";
        else return false;
        any = true;
        i += n;
    }
    return any && pattern.front() != u' ' && pattern.back() != u' ';
}

}  // namespace

Expanded expandMacro(const std::u16string& content, const std::tm& now) {
    Expanded e;
    // Chỉ có đúng một dấu | mới là chỗ đặt con trỏ, để |x| hay a || b giữ nguyên. %|% là dấu | thường.
    std::u16string text;
    size_t bars = 0, caret = 0;
    for (size_t i = 0; i < content.size();) {
        if (content[i] == u'%') {
            const size_t end = content.find(u'%', i + 1);
            if (end != std::u16string::npos) {
                const std::u16string inside = content.substr(i + 1, end - i - 1);
                std::u16string value;
                if (inside == u"|") value = u"|";
                else if (inside.empty() || !formatTime(inside, now, value)) value.clear();
                if (!value.empty()) {
                    text += value;
                    i = end + 1;
                    continue;
                }
            }
        } else if (content[i] == u'|') {
            ++bars;
            caret = text.size();
        }
        text += content[i++];
    }
    if (bars == 1) {
        text.erase(caret, 1);
        e.caret = true;
        e.after = text.size() - caret;
    }
    e.text = text;
    return e;
}

size_t arrowsFor(const std::u16string& text, size_t units) {
    size_t n = 0;
    for (size_t i = text.size() - std::min(units, text.size()); i < text.size(); ++i) {
        const char16_t c = text[i];
        const bool mark = c >= 0x0300 && c <= 0x036F, low = c >= 0xDC00 && c <= 0xDFFF;
        if (!mark && !low) ++n;
    }
    return n;
}

void Composer::loadMacros(std::istream& in) {
    macros_.clear();
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("\xEF\xBB\xBF", 0) == 0) line.erase(0, 3);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.rfind("<<", 0) == 0) continue;
        size_t sep = line.find("||");
        if (sep == std::string::npos || sep == 0) continue;
        macros_[fromUtf8(line.substr(0, sep))] = fromUtf8(line.substr(sep + 2));
    }
}

void Composer::reset() {
    screen_.clear();
    raw_.clear();
    undone_.clear();
    rawValid_ = true;
    sentenceEnd_ = capNext_ = false;
    engine.reset();
}

std::u16string Composer::token() const {
    size_t space = screen_.rfind(u' ');
    return space == std::u16string::npos ? screen_ : screen_.substr(space + 1);
}

const std::u16string* Composer::findMacro() const {
    if (!macrosEnabled || (!vietnamese && !macrosWhenOff)) return nullptr;
    auto it = rawValid_ ? macros_.find(raw_) : macros_.end();
    if (it == macros_.end()) it = macros_.find(token());
    return it == macros_.end() ? nullptr : &it->second;
}

bool Composer::macroStarts() const {
    if (!macrosEnabled || raw_.empty()) return false;
    auto it = macros_.lower_bound(raw_);
    return it != macros_.end() && it->first.compare(0, raw_.size(), raw_) == 0;
}

Edit Composer::change(const std::u16string& before, const std::u16string& after) const {
    return diff(encode(before, charset), encode(after, charset));
}

// Cập nhật screen_ theo kết quả của engine, trả về lần sửa ngắn nhất
Edit Composer::apply(const Edit& e, char16_t typed) {
    std::u16string before = screen_;
    if (e.passThrough) {
        screen_ += typed;
    } else {
        screen_.erase(screen_.size() - std::min(e.backspaces, screen_.size()));
        screen_ += e.insert;
    }
    Edit out = change(before, screen_);
    out.passThrough = out.backspaces == 0 && out.insert.size() == 1 && out.insert[0] == typed;
    return out;
}

// Thay từ tắt đang gõ bằng nội dung của nó
Edit Composer::expand(const std::u16string& content, const char16_t* tail) {
    const std::time_t seconds = std::time(nullptr);
    std::tm now{};
#ifdef _WIN32
    localtime_s(&now, &seconds);
#else
    localtime_r(&seconds, &now);
#endif
    const Expanded x = expandMacro(content, now);
    Edit e;
    if (x.caret) {
        // Chèn cả nội dung, không giữ phần đầu trùng với từ tắt, để luôn đủ chữ khi lùi con trỏ
        e.backspaces = encode(token(), charset).size();
        e.insert = encode(x.text, charset);
        e.left = encode(x.text.substr(x.text.size() - x.after), charset).size();
        e.caret = true;
    } else {
        e = change(token(), x.text + tail);
    }
    e.macro = true;
    return e;
}

Edit Composer::key(char16_t ch) {
    if (ch == u' ') {
        if (const std::u16string* m = findMacro()) {
            const Edit e = expand(*m, u" ");
            reset();
            return e;
        }
        capNext_ = capNext_ || sentenceEnd_;
        sentenceEnd_ = false;
        return type(ch, ch);
    }
    char16_t shown = ch;
    if (capNext_ && autoCapitalize && vietnamese && ch >= u'a' && ch <= u'z')
        shown = static_cast<char16_t>(ch - u'a' + u'A');
    capNext_ = false;
    sentenceEnd_ = ch == u'.' || ch == u'!' || ch == u'?';
    return type(ch, shown);
}

std::u16string Composer::slipOf(const std::u16string& keys) {
    std::u16string word;
    loose.reset();
    for (const char16_t c : keys) {
        const Edit e = loose.key(c);
        if (e.passThrough) word += c;
        else word = word.substr(0, word.size() - std::min(e.backspaces, word.size())) + e.insert;
    }
    return word;
}

// ch: phím đã bấm; shown: ký tự đưa vào engine (khác ch khi tự viết hoa)
Edit Composer::type(char16_t ch, char16_t shown) {
    Edit e = apply(vietnamese ? engine.key(shown) : Edit{0, u"", true}, shown);
    if (shown != ch) e.passThrough = false;
    undone_.clear();
    if (findSlips && vietnamese && rawValid_ && !raw_.empty() && std::u16string(u" .,;:!?").find(ch) != std::u16string::npos &&
        screen_.size() > raw_.size() && screen_.compare(screen_.size() - 1 - raw_.size(), std::u16string::npos, raw_ + ch) == 0)
        undone_ = slipOf(raw_);
    if (ch == u' ') {
        raw_.clear();
        rawValid_ = true;
        // ukengine chỉ nhớ 128 ký tự nên không cần giữ nhiều hơn
        if (screen_.size() > 2000) screen_.erase(0, screen_.size() - 1000);
    } else {
        raw_ += ch;
    }
    return e;
}

Edit Composer::fix(size_t pos, size_t length, const std::u16string& right) {
    if (pos + length > screen_.size()) return {0, u"", true};
    const std::u16string before = screen_, word = token();
    screen_.replace(pos, length, right);
    engine.reset();   // engine chỉ nhớ các phím đã bấm, không theo được chữ vừa thay
    if (token() != word) {
        raw_.clear();
        rawValid_ = false;
    }
    return change(before, screen_);
}

Edit Composer::restoreWord() {
    if (!vietnamese) return {0, u"", true};
    Edit e = engine.restore();
    return e.passThrough ? e : apply(e, 0);
}

Edit Composer::delimiter(bool enter) {
    Edit e{0, u"", true};
    if (const std::u16string* m = findMacro()) {
        e = expand(*m, u"");
    } else if (vietnamese) {
        // Mượn dấu cách để engine kết thúc từ, rồi bỏ dấu cách đó đi
        std::u16string before = screen_;
        apply(engine.key(u' '), u' ');
        screen_.pop_back();
        e = change(before, screen_);
        e.passThrough = e.backspaces == 0 && e.insert.empty();
    }
    reset();
    capNext_ = enter && !e.caret;
    return e;
}

Edit Composer::backspace() {
    sentenceEnd_ = capNext_ = false;
    bool plain = rawValid_ && raw_ == token();
    Edit e = vietnamese ? engine.backspace() : Edit{0, u"", true};
    if (e.passThrough) e = {1, u"", false};
    std::u16string before = screen_;
    screen_.erase(screen_.size() - std::min(e.backspaces, screen_.size()));
    screen_ += e.insert;

    if (token().empty()) {
        raw_.clear();
        rawValid_ = true;
    } else if (plain && !raw_.empty()) {
        raw_.pop_back();
    } else {
        rawValid_ = false;
    }
    if (before.empty()) return {0, u"", true};
    Edit out = change(before, screen_);
    out.passThrough = out.backspaces == 1 && out.insert.empty();
    return out;
}

}  // namespace vk
