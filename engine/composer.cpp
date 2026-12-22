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

Edit Composer::key(char16_t ch) {
    if (ch == u' ') {
        if (const std::u16string* m = findMacro()) {
            Edit e = change(token(), *m + u' ');
            e.macro = true;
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

// ch: phím đã bấm; shown: ký tự đưa vào engine (khác ch khi tự viết hoa)
Edit Composer::type(char16_t ch, char16_t shown) {
    Edit e = apply(vietnamese ? engine.key(shown) : Edit{0, u"", true}, shown);
    if (shown != ch) e.passThrough = false;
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

Edit Composer::restoreWord() {
    if (!vietnamese) return {0, u"", true};
    Edit e = engine.restore();
    return e.passThrough ? e : apply(e, 0);
}

Edit Composer::delimiter(bool enter) {
    Edit e{0, u"", true};
    if (const std::u16string* m = findMacro()) {
        e = change(token(), *m);
        e.macro = true;
    } else if (vietnamese) {
        // Mượn dấu cách để engine kết thúc từ, rồi bỏ dấu cách đó đi
        std::u16string before = screen_;
        apply(engine.key(u' '), u' ');
        screen_.pop_back();
        e = change(before, screen_);
        e.passThrough = e.backspaces == 0 && e.insert.empty();
    }
    reset();
    capNext_ = enter;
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
