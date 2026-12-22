#include "viet_engine.h"

#include <cctype>
#include <map>

#include "ukengine.h"

extern UkCharType UkcMap[256];   // bảng loại ký tự trong inputproc.cpp

namespace vk {
namespace {

const std::map<std::u16string, int>& actions() {
    static const std::map<std::u16string, int> table = {
        {u"sắc", vneTone1}, {u"huyền", vneTone2}, {u"hỏi", vneTone3}, {u"ngã", vneTone4},
        {u"nặng", vneTone5}, {u"xoá dấu", vneTone0}, {u"mũ", vneRoofAll}, {u"mũ a", vneRoof_a},
        {u"mũ e", vneRoof_e}, {u"mũ o", vneRoof_o}, {u"móc", vneHook_uo}, {u"trăng", vneBowl},
        {u"móc trăng", vneHookAll}, {u"w telex", vne_telex_w}, {u"gạch đ", vneDd},
        {u"ă", vneCount + vnl_ab}, {u"â", vneCount + vnl_ar}, {u"ê", vneCount + vnl_er},
        {u"ô", vneCount + vnl_or}, {u"ơ", vneCount + vnl_oh}, {u"ư", vneCount + vnl_uh},
        {u"đ", vneCount + vnl_dd}};
    return table;
}

std::u16string trim(const std::u16string& s) {
    const char16_t* blank = u" \t\r";
    size_t a = s.find_first_not_of(blank);
    return a == std::u16string::npos ? u"" : s.substr(a, s.find_last_not_of(blank) - a + 1);
}

}  // namespace

int parseKeyMap(const std::u16string& text, KeyMap& out) {
    out.fill(vneNormal);
    int number = 0;
    for (size_t start = 0; start <= text.size();) {
        size_t end = text.find(u'\n', start);
        if (end == std::u16string::npos) end = text.size();
        std::u16string line = trim(text.substr(start, end - start));
        start = end + 1;
        ++number;
        if (line.empty() || line.rfind(u"//", 0) == 0) continue;
        // Phím là ký tự đầu tiên, nên chính dấu "=" cũng dùng làm phím được
        size_t eq = line.find(u'=', 1);
        if (eq == std::u16string::npos || trim(line.substr(0, eq)).size() != 1) return number;
        auto it = actions().find(trim(line.substr(eq + 1)));
        if (line[0] <= 0x20 || line[0] > 0x7E || it == actions().end()) return number;
        int key = line[0], action = it->second;
        out[key] = action;
        if (std::isalpha(key)) {
            int upper = std::toupper(key);
            out[std::tolower(key)] = action;
            // Trong VnLexiName chữ hoa đứng ngay trước chữ thường
            out[upper] = action >= vneCount ? action - 1 : action;
        }
    }
    return 0;
}

std::u16string defaultKeyMapText() {
    return u"// Mỗi dòng: phím = tác dụng\r\n"
           u"// Tác dụng: sắc, huyền, hỏi, ngã, nặng, xoá dấu,\r\n"
           u"//   mũ, mũ a, mũ e, mũ o, móc, trăng, móc trăng, w telex, gạch đ,\r\n"
           u"//   hoặc ra thẳng chữ: ă, â, ê, ô, ơ, ư, đ\r\n"
           u"s = sắc\r\nf = huyền\r\nr = hỏi\r\nx = ngã\r\nj = nặng\r\nz = xoá dấu\r\n"
           u"a = mũ a\r\ne = mũ e\r\no = mũ o\r\nw = w telex\r\nd = gạch đ\r\n";
}

struct VietEngine::Impl {
    UkSharedMem shared{};
    UkEngine engine;
    unsigned char buf[2048]{};
    int backs = 0, size = 0;
    UkOutputType type = UkCharOutput;
    KeyMap userKeys{};
    bool viqr = false;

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
    s.input.init();
    s.macStore.init();                     // gõ tắt do Composer lo, không dùng của ukengine
    impl_->engine.setCtrlInfo(&s);
    parseKeyMap(defaultKeyMapText(), impl_->userKeys);
    setOptions({});
    setMethod(InputMethod::Telex);
}

VietEngine::~VietEngine() = default;

void VietEngine::setMethod(InputMethod m) {
    UkInputProcessor& input = impl_->shared.input;
    impl_->viqr = m == InputMethod::Viqr;
    if (m == InputMethod::TelexVni) {
        int telex[256], vni[256];
        input.setIM(UkVni);
        input.getKeyMap(vni);
        input.setIM(UkSimpleTelex2);
        input.getKeyMap(telex);
        for (int c = '0'; c <= '9'; ++c) telex[c] = vni[c];
        input.setIM(telex);
        reset();
        return;
    }
    if (m == InputMethod::User) {
        input.setIM(impl_->userKeys.data());
        reset();
        return;
    }
    UkInputMethod im = UkSimpleTelex2;
    switch (m) {
        case InputMethod::Telex: im = UkSimpleTelex2; break;    // w -> ư, [ ] giữ nguyên
        case InputMethod::TelexBrackets: im = UkTelex; break;   // thêm [ -> ơ, ] -> ư
        case InputMethod::SimpleTelex: im = UkSimpleTelex; break;  // w đứng riêng là w
        case InputMethod::Vni: im = UkVni; break;
        case InputMethod::Viqr: im = UkViqr; break;
        default: break;
    }
    input.setIM(im);
    reset();
}

bool VietEngine::escapes(char16_t ch) const { return impl_->viqr && ch == u'\\'; }

void VietEngine::setUserKeyMap(const KeyMap& map) { impl_->userKeys = map; }

void VietEngine::setOptions(const EngineOptions& o) {
    UnikeyOptions& u = impl_->shared.options;
    u.freeMarking = o.freeMarking;
    u.modernStyle = o.modernTone;
    u.spellCheckEnabled = o.spellCheck;
    u.autoNonVnRestore = o.autoRestore;
    for (char c : {'f', 'j', 'w', 'F', 'J', 'W'})   // ukengine đã cho z làm phụ âm sẵn
        UkcMap[static_cast<unsigned char>(c)] = o.foreignConsonants ? ukcVn : ukcNonVn;
    reset();
}

Edit VietEngine::restore() {
    Impl& d = *impl_;
    d.size = sizeof(d.buf);
    return d.result(d.engine.restoreKeyStrokes(d.backs, d.buf, d.size, d.type));
}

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
