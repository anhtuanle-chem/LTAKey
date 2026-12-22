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
            vk::Edit e = c.delimiter();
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
    AppRules r;
    expect(r.addList(L" Code.EXE \r\n\r\nC:\\Games\\a b.exe\r\ncmd", AppMode::Off).empty(), "them danh sach");
    expect(r.mode(L"code.exe") == AppMode::Off, "khong phan biet hoa thuong");
    expect(r.mode(L"D:\\x\\A B.exe") == AppMode::Off, "bo duong dan");
    expect(r.mode(L"cmd.exe") == AppMode::Off, "tu them .exe");
    expect(r.mode(L"notepad.exe") == AppMode::Default, "khong co quy tac");
    expect(r.addList(L"word\r\ncode", AppMode::On) == L"code.exe", "bao trung hai danh sach");
    AppRules again = AppRules::parse(r.serialize());
    expect(again.serialize() == r.serialize(), "luu va doc lai");
    expect(again.mode(L"word.exe") == AppMode::On, "doc lai che do bat");
    again.set(L"word.exe", AppMode::Default);
    expect(again.list(AppMode::On).empty(), "xoa quy tac");
    expect(AppRules::parse(L"rac\r\n=off\r\nx.exe=sai").serialize().empty(), "bo qua dong hong");
}
}  // namespace

int main() {
    testAppRules();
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

    // Gõ ngẫu nhiên: không được xoá quá số chữ đang có, không được treo hay hỏng bộ nhớ
    std::mt19937 rng(12345);
    const std::string alphabet = "aeiouydwsfrxjzngthcmpbklqv  <<<\\=[]1690'^AEOD\n";
    for (int m = 0; m <= static_cast<int>(vk::InputMethod::Viqr); ++m) {
        c.engine.setMethod(static_cast<vk::InputMethod>(m));
        for (int round = 0; round < 2000; ++round) {
            std::string keys;
            for (size_t n = rng() % 400; n; --n) keys += alphabet[rng() % alphabet.size()];
            type(c, keys.c_str());   // screen.erase ném lỗi nếu xoá quá tay
        }
    }

    c.engine.setMethod(vk::InputMethod::Telex);
    c.engine.setModernTone(true);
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
