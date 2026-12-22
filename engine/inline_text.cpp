#include "inline_text.h"

namespace vk {

// false: phần cần xoá nằm ngoài chữ đang soạn, không làm được
bool InlineText::apply(const Edit& e) {
    if (e.backspaces > text_.size()) return false;
    text_.erase(text_.size() - e.backspaces);
    text_ += e.insert;
    return true;
}

InlineText::Step InlineText::finish(bool eat, bool same) {
    Step s{eat, true, same, text_};
    text_.clear();
    return s;
}

InlineText::Step InlineText::key(char16_t ch) {
    Edit e = composer_.key(ch);
    if (e.passThrough) {
        bool letter = (ch >= u'a' && ch <= u'z') || (ch >= u'A' && ch <= u'Z');
        bool digit = ch >= u'0' && ch <= u'9';
        // Để ứng dụng tự nhận dấu câu: trình soạn mã mới tự đóng ngoặc, gợi ý lệnh được
        if (letter || (digit && active()) || (ch != u' ' && composer_.macroStarts()) ||
            composer_.engine.escapes(ch)) {
            text_ += ch;
            return {true, false, false, text_};
        }
        return active() ? finish(false, true) : Step{};
    }
    if (!apply(e)) return stop();
    if (ch == u' ') {   // gõ tắt, hoặc từ vừa được khôi phục
        Step s = finish(true, false);
        s.left = e.left;
        return s;
    }
    return {true, false, false, text_};
}

InlineText::Step InlineText::backspace() {
    if (!active()) {
        composer_.reset();
        return {};
    }
    Edit e = composer_.backspace();
    if (e.passThrough) e = {1, u"", false};
    if (!apply(e)) return stop();
    if (active()) return {true, false, false, text_};
    composer_.reset();
    return {true, true, false, u""};
}

InlineText::Step InlineText::delimiter(bool enter) {
    Edit e = composer_.delimiter(enter);
    if (!active()) return {};
    bool same = e.passThrough || !apply(e);
    Step s = finish(!same && e.caret, same);
    if (!same) s.left = e.left;
    return s;
}

InlineText::Step InlineText::restore() {
    if (!active()) return {};
    Edit e = composer_.restoreWord();
    composer_.reset();
    if (e.passThrough || !apply(e)) return finish(false, true);
    return finish(true, false);
}

InlineText::Step InlineText::stop() {
    composer_.reset();
    return active() ? finish(false, true) : Step{};
}

void InlineText::abandon() {
    composer_.reset();
    text_.clear();
}

}  // namespace vk
