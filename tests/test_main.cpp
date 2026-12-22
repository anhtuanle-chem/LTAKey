#include <cstdio>
#include <random>
#include <sstream>

#include "app_rules.h"
#include "composer.h"

namespace {
int failures = 0, total = 0;

std::string utf8(const std::u16string& s) {
    std::string o;
    for (char16_t c : s) {
        if (c < 0x80) o += static_cast<char>(c);
        else if (c < 0x800) { o += static_cast<char>(0xC0 | (c >> 6)); o += static_cast<char>(0x80 | (c & 0x3F)); }
        else { o += static_cast<char>(0xE0 | (c >> 12)); o += static_cast<char>(0x80 | ((c >> 6) & 0x3F)); o += static_cast<char>(0x80 | (c & 0x3F)); }
    }
    return o;
}

// Mô phỏng ô soạn thảo. '<' nghĩa là Backspace, '\n' là Enter.
std::u16string type(vk::Composer& c, const char* keys) {
    std::u16string screen;
    c.reset();
    for (const char* k = keys; *k; ++k) {
        if (*k == '\n') {
            vk::Edit e = c.delimiter(true);
            if (!e.passThrough) {
                screen.erase(screen.size() - e.backspaces);
                screen += e.insert;
            }
            screen += u'\n';
            continue;
        }
        vk::Edit e = *k == '<' ? c.backspace() : c.key(static_cast<char16_t>(*k));
        if (e.passThrough) {
            if (*k != '<') screen += static_cast<char16_t>(*k);
            else if (!screen.empty()) screen.pop_back();
        } else {
            screen.erase(screen.size() - e.backspaces);
            screen += e.insert;
        }
    }
    return screen;
}

void check(vk::Composer& c, const char* keys, const char16_t* want) {
    ++total;
    std::u16string got = type(c, keys);
    if (got != want) {
        ++failures;
        std::printf("FAIL %-12s -> %s (mong doi %s)\n", keys, utf8(got).c_str(), utf8(want).c_str());
    }
}
void expect(bool ok, const char* what) {
    ++total;
    if (!ok) { ++failures; std::printf("FAIL %s\n", what); }
}

void testAppRules() {
    int bad = -1;
    AppRules r = AppRules::parse(L" Code.EXE = off\r\n\r\nC:\\Games\\a b.exe=off\r\ncmd=on macro=off\r\n"
                                 L"winword.exe = charset=tcvn3 method=vni send=clipboard\r\n", &bad);
    expect(bad == 0, "doc quy tac dung");
    expect(r.find(L"code.exe").mode == AppMode::Off, "khong phan biet hoa thuong");
    expect(r.find(L"D:\\x\\A B.exe").mode == AppMode::Off, "bo duong dan");
    expect(r.find(L"cmd.exe").mode == AppMode::On && r.find(L"cmd.exe").macros == 0, "tu them .exe");
    expect(r.find(L"notepad.exe").empty(), "khong co quy tac");
    AppRule w = r.find(L"winword.exe");
    expect(w.charset == 1 && w.method == 3 && w.send == 2 && w.mode == AppMode::Default, "bang ma, kieu go rieng");
    AppRules again = AppRules::parse(r.serialize(), &bad);
    expect(bad == 0 && again.serialize() == r.serialize(), "luu va doc lai");
    again.setMode(L"code.exe", AppMode::Default);
    expect(again.find(L"code.exe").empty(), "xoa quy tac");
    again.setMode(L"winword.exe", AppMode::Off);
    expect(again.find(L"winword.exe").charset == 1, "doi che do van giu bang ma");
    expect(AppRules::parse(L"code.exe=off\r\nx.exe=sai", &bad).find(L"code.exe").mode == AppMode::Off && bad == 2, "bao dong sai");
    expect(kCharsetKeyCount == vk::kCharsetTotal && kMethodKeyCount == vk::kInputMethodCount, "du ten bang ma, kieu go");
}

void testNewOptions() {
    vk::Composer c;
    const vk::EngineOptions defaults;
    c.engine.setMethod(vk::InputMethod::TelexVni);
    check(c, "tieengs tie6ng1", u"tiếng tiếng");
    vk::KeyMap map;
    expect(vk::parseKeyMap(vk::defaultKeyMapText(), map) == 0, "bang phim mac dinh dung");
    expect(vk::parseKeyMap(u"s = sắc\r\nq = linh tinh", map) == 2, "bao dong phim sai");
    expect(vk::parseKeyMap(u"1 = sắc\r\n= = ư\r\nq = ơ", map) == 0, "phim tuy y");
    c.engine.setUserKeyMap(map);
    c.engine.setMethod(vk::InputMethod::User);
    check(c, "la1 t= mq Q", u"lá tư mơ Ơ");
    c.engine.setMethod(vk::InputMethod::Telex);

    vk::EngineOptions o = defaults;
    check(c, "fas ", u"fas ");
    o.foreignConsonants = true;
    c.engine.setOptions(o);
    check(c, "fas ", u"fá ");
    check(c, "Jas ", u"Já ");
    o = defaults;
    o.autoRestore = false;
    c.engine.setOptions(o);
    check(c, "windows ", u"ưindows ");
    c.engine.setOptions(defaults);

    c.autoCapitalize = true;
    check(c, "a\nanh aays. em ddi! ow? 1.5 a", u"a\nAnh ấy. Em đi! Ơ? 1.5 a");
    check(c, "a. ddi", u"a. Đi");
    c.autoCapitalize = false;

    c.reset();
    for (char k : std::string("tieengs")) c.key(static_cast<char16_t>(k));
    vk::Edit e = c.restoreWord();
    expect(!e.passThrough && e.backspaces == 3 && e.insert == u"eengs", "khoi phuc phim goc");
    expect(c.restoreWord().passThrough, "khong con gi de khoi phuc");

    std::istringstream macros("vn||Viet Nam\n");
    c.loadMacros(macros);
    c.vietnamese = false;
    check(c, "vn ", u"Viet Nam ");
    c.macrosWhenOff = false;
    check(c, "vn ", u"vn ");

    const std::u16string sample = u"Tiếng Việt: Đường phố ĂÂÊÔƠƯ ẵẫễỗỡữỹ quyết";
    for (int i = 0; i < vk::kCharsetTotal; ++i) {
        vk::Charset cs = static_cast<vk::Charset>(i);
        std::u16string back = vk::decode(vk::encode(sample, cs), cs);
        ++total;
        if (back != sample) {
            // TCVN3 và vài bảng mã một byte không có đủ chữ hoa
            ++failures;
            std::printf("FAIL bang ma %d -> %s\n", i, utf8(back).c_str());
        }
    }
    expect(vk::encode(u"ế", vk::Charset::NcrDecimal) == u"&#7871;", "NCR");
    expect(vk::encode(u"ế", vk::Charset::Compound) == u"\u00EA\u0301" ||
           vk::encode(u"ế", vk::Charset::Compound) == u"e\u0302\u0301", "to hop");
    expect(vk::encode(u"ế", vk::Charset::Cp1258) == u"\u00EA\u0301", "CP1258");
    expect(vk::encode(u"ế", vk::Charset::Viqr) == u"e^'", "VIQR");
}
}  // namespace

int main() {
    testAppRules();
    testNewOptions();
    vk::Composer c;
    std::istringstream macros("\\=||\xE2\x87\x8C\n\\dow||\\downarrow\n");
    c.loadMacros(macros);

    const struct { const char* keys; const char16_t* want; } cases[] = {
        {"tieengs", u"tiếng"}, {"Vieetj", u"Việt"}, {"dduwowngf", u"đường"},
        {"truowngf", u"trường"}, {"nguowif", u"người"}, {"hoaf", u"hòa"},
        {"toans", u"toán"}, {"quas", u"quá"}, {"gias", u"giá"}, {"gif", u"gì"},
        {"muaw", u"mưa"}, {"quawn", u"quăn"}, {"nhuw", u"như"}, {"nhw", u"như"},
        {"thuowr", u"thuở"}, {"khuyur", u"khuỷu"}, {"ddi", u"đi"}, {"ddc", u"đc"},
        {"DDAAU", u"ĐÂU"}, {"asa", u"ấ"}, {"ass", u"as"}, {"aaa", u"aa"},
        {"ww", u"w"}, {"uww", u"uw"}, {"nhww", u"nhw"}, {"ddd", u"dd"}, {"windows ", u"windows "}, {"windows\n", u"windows\n"}, {"tieengs\n", u"tiếng\n"}, {"new", u"new"},
        {"cacf", u"cacf"}, {"asz", u"a"}, {"hoas<", u"hó"}, {"tieengs<<", u"tiế"},
        {"xin chaof", u"xin chào"}, {"\\= ", u"⇌ "}, {"\\dow ", u"\\downarrow "},
        {"\\dow\n", u"\\downarrow\n"}, {"\\doww<< ", u"\\d "}, {"xin \\= ", u"xin ⇌ "},
        {"tieengs <s", u"tiêngs"}, {"tieen <gs", u"tiếng"}, {"a[1]", u"a[1]"}, {"test1", u"tét1"},
        {"giuwowngf", u"giường"}, {"khuyeens", u"khuyến"}, {"nghieeng", u"nghiêng"},
        {"quyeets", u"quyết"}, {"Tooi ddang gox tieengs Vieetj.", u"Tôi đang gõ tiếng Việt."},
    };
    for (const auto& t : cases) check(c, t.keys, t.want);

    c.engine.setMethod(vk::InputMethod::Vni);
    check(c, "tie6ng1 Vie6t5", u"tiếng Việt");
    check(c, "d9u7o7ng2", u"đường");
    check(c, "a8n", u"ăn");
    c.engine.setMethod(vk::InputMethod::Viqr);
    check(c, "tie^'ng Vie^.t", u"tiếng Việt");
    c.engine.setMethod(vk::InputMethod::TelexBrackets);
    check(c, "t]", u"tư");
    c.engine.setMethod(vk::InputMethod::SimpleTelex);
    check(c, "w", u"w");
    check(c, "tuw", u"tư");

    c.engine.setMethod(vk::InputMethod::Telex);
    c.charset = vk::Charset::Tcvn3;
    check(c, "Tieengs Vieetj", u"Ti\u00D5ng Vi\u00D6t");
    check(c, "dduwowngf", u"\u00AE\u00AD\u00EAng");
    check(c, "windows ", u"windows ");
    check(c, "\\= ", u"⇌ ");
    c.charset = vk::Charset::VniWindows;
    check(c, "Tieengs Vieetj", u"Tie\u00E1ng Vie\u00E4t");
    check(c, "dduwowngf", u"\u00F1\u00F6\u00F4\u00F8ng");
    check(c, "tieengs<<", u"tie\u00E1");      // bỏ g, n
    check(c, "tieengs<<<", u"ti");            // ế gồm 2 ký tự nhưng xoá một lần
    check(c, "tieengs <<<<", u"ti");
    // Mọi chữ có dấu đều phải đổi được, không ra '?' hay chuỗi rỗng
    for (vk::Charset cs : {vk::Charset::Tcvn3, vk::Charset::VniWindows})
        for (char16_t ch : std::u16string(u"ăâđêôơưạảấầẩẫậắằẳẵặẹẻẽếềểễệỉịĩọỏốồổỗộớờởỡợụủũứừửữựỳỵỷỹ"
                                         u"ĂÂĐÊÔƠƯẠẢẤẦẨẪẬẮẰẲẴẶẸẺẼẾỀỂỄỆỈỊĨỌỎỐỒỔỖỘỚỜỞỠỢỤỦŨỨỪỬỮỰỲỴỶỸ")) {
            std::u16string s = vk::encode(std::u16string(1, ch), cs);
            bool ok = !s.empty() && s.find(u'?') == std::u16string::npos;
            for (char16_t x : s) ok = ok && x < 0x100 && !(x >= 0x80 && x < 0xA0);
            if (!ok) {
                std::printf("%s ->", utf8(std::u16string(1, ch)).c_str());
                for (char16_t x : s) std::printf(" %02X", x);
                std::printf("\n");
            }
            expect(ok, "doi bang ma");
        }

    // Gõ ngẫu nhiên: không được xoá quá số chữ đang có, không được treo hay hỏng bộ nhớ
    std::mt19937 rng(12345);
    const std::string alphabet = "aeiouydwsfrxjzngthcmpbklqv  <<<\\=[]1690'^AEOD\n";
    for (int m = 0; m <= static_cast<int>(vk::InputMethod::User); ++m) {
        c.engine.setMethod(static_cast<vk::InputMethod>(m));
        c.charset = static_cast<vk::Charset>(m * 2);
        for (int round = 0; round < 2000; ++round) {
            std::string keys;
            for (size_t n = rng() % 400; n; --n) keys += alphabet[rng() % alphabet.size()];
            type(c, keys.c_str());   // screen.erase ném lỗi nếu xoá quá tay
        }
    }

    c.charset = vk::Charset::Unicode;
    c.engine.setMethod(vk::InputMethod::Telex);
    vk::EngineOptions modern;
    modern.modernTone = true;
    c.engine.setOptions(modern);
    check(c, "hoaf", u"hoà");
    check(c, "thuyr", u"thuỷ");
    check(c, "toans", u"toán");
    c.macrosEnabled = false;
    check(c, "\\= ", u"\\= ");

    c.vietnamese = false;
    check(c, "tieengs", u"tieengs");

    std::printf("%d/%d dat\n", total - failures, total);
    return failures ? 1 : 0;
}
