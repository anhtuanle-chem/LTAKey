#include "viet_engine.h"

#include "ukengine.h"

namespace vk {

struct VietEngine::Impl {
    UkSharedMem shared{};
    UkEngine engine;
    unsigned char buf[2048]{};
    int backs = 0, size = 0;
    UkOutputType type = UkCharOutput;

    Edit result(int changed) const {
        if (!changed) return {0, u"", true};
        Edit e;
        e.backspaces = static_cast<size_t>(backs);
        if (type == UkKeyOutput) {         // khôi phục phím gốc: mỗi byte một phím
            for (int i = 0; i < size; ++i) e.insert += static_cast<char16_t>(buf[i]);
        } else {                           // UTF-16 little-endian
            for (int i = 0; i + 1 < size; i += 2)
                e.insert += static_cast<char16_t>(buf[i] | (buf[i + 1] << 8));
        }
        return e;
    }
};

VietEngine::VietEngine() : impl_(std::make_unique<Impl>()) {
    SetupUnikeyEngine();
    UkSharedMem& s = impl_->shared;
    s.vietKey = true;
    s.charsetId = CONV_CHARSET_UNICODE;
    s.options.freeMarking = 1;
    s.options.spellCheckEnabled = 1;
    s.options.autoNonVnRestore = 1;        // "windows" được trả lại khi hết từ
    s.input.init();
    s.macStore.init();                     // gõ tắt do Composer lo, không dùng của ukengine
    impl_->engine.setCtrlInfo(&s);
    setMethod(InputMethod::Telex);
}

VietEngine::~VietEngine() = default;

void VietEngine::setMethod(InputMethod m) {
    UkInputMethod im = UkSimpleTelex2;
    switch (m) {
        case InputMethod::Telex: im = UkSimpleTelex2; break;    // w -> ư, [ ] giữ nguyên
        case InputMethod::TelexBrackets: im = UkTelex; break;   // thêm [ -> ơ, ] -> ư
        case InputMethod::SimpleTelex: im = UkSimpleTelex; break;  // w đứng riêng là w
        case InputMethod::Vni: im = UkVni; break;
        case InputMethod::Viqr: im = UkViqr; break;
    }
    impl_->shared.input.setIM(im);
    reset();
}

void VietEngine::setModernTone(bool on) { impl_->shared.options.modernStyle = on; }

void VietEngine::reset() { impl_->engine.reset(); }

Edit VietEngine::key(char16_t ch) {
    if (ch < 0x20 || ch > 0x7E) {          // ký tự ngoài ASCII: không xử lý
        reset();
        return {0, u"", true};
    }
    Impl& d = *impl_;
    d.size = sizeof(d.buf);
    return d.result(d.engine.process(ch, d.backs, d.buf, d.size, d.type));
}

Edit VietEngine::backspace() {
    Impl& d = *impl_;
    d.size = sizeof(d.buf);
    return d.result(d.engine.processBackspace(d.backs, d.buf, d.size, d.type));
}

}  // namespace vk
