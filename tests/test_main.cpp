#include <cstdio>
#include <fstream>
#include <iterator>
#include <random>
#include <sstream>

#include "ai_spelling.h"
#include "app_rules.h"
#include "chord.h"
#include "composer.h"
#include "inline_text.h"
#include "json.h"
#include "live_check.h"
#include "spelling.h"
#include "version.h"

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

void testVersion() {
    expect(parseVersion("1.3.5") && parseVersion("v1.3.5") == parseVersion("1.3.5") && versionText(parseVersion("v1.3.5")) == L"1.3.5", "doc phien ban");
    expect(parseVersion("1.3.10") > parseVersion("1.3.9") && parseVersion("1.10.0") > parseVersion("1.9.99") && parseVersion("2.0.0") > parseVersion("1.99.99"), "so phien ban");
    for (const char* bad : {"", "v", "1", "1.3", "1.3.", "1..3", "1.3.5-beta", "1.3.5.6", "a.b.c", "999.0.0", "1.99999999999.0"})
        expect(!parseVersion(bad), bad);
    expect(releaseVersion("{\"body\":\"x \\\"tag_name\\\": \\\"v9.9.9\\\"\",\"tag_name\" : \"v1.4.0\"}") == parseVersion("1.4.0"), "tag_name");
    for (const char* bad : {"", "{}", "{\"tag_name\"", "{\"tag_name\":", "{\"tag_name\":null}", "{\"tag_name\":\"v1.4.0", "{\"tag_name\":\"nightly\"}"})
        expect(!releaseVersion(bad), bad);
}

void testJson() {
    json::Value v;
    expect(json::parse(" {\"a\":[1,-2.5e1,true,null],\"b\":{\"c\":\"x\\n\\\"\\u1EC7\\ud83d\\ude00\"}} ", v), "json hop le");
    expect(v["a"].items.size() == 4 && v["a"].items[1].number == -25 && v["a"].items[2].boolean, "json mang");
    expect(v["b"]["c"].text == "x\n\"\xE1\xBB\x87\xF0\x9F\x98\x80" && v["khong"]["co"].type == json::Value::Null, "json chuoi");
    for (const char* bad : {"", "{", "[1,]", "{\"a\"}", "{\"a\":1,}", "\"\\x\"", "\"\\ud83d\"", "\"\\ude00\"", "\"a", "tru", "1 2", "--1", "{\"a\":1}x", "\"a\nb\""})
        expect(!json::parse(bad, v), bad);
    expect(!json::parse(std::string(5000, '['), v), "json long qua sau");
    const std::string odd = "a\"\\\n\t\x01\xE1\xBB\x87";
    expect(json::parse(json::quote(odd), v) && v.text == odd, "json quote");
}

void testAiSpelling() {
    using namespace vk;
    const std::u16string text = u"Tôi giành thời gian.\r\nTôi dành giải \"nhất\"";
    json::Value v;
    expect(json::parse(aiRequest(AiApi::Claude, text, "claude-opus-5-6", false, false), v), "yeu cau la json");
    expect(v["model"].text == "claude-opus-5-6" && v["max_tokens"].number == 16000 && v["fallbacks"].text == "default" &&
               v["output_config"]["format"]["schema"]["properties"]["mistakes"]["type"].text == "array", "noi dung yeu cau");
    expect(v["messages"].items[0]["content"].text == "<text>\n" + utf8(u"Tôi giành thời gian.\nTôi dành giải \"nhất\"") + "\n</text>", "van ban gui di");
    expect(json::parse(aiRequest(AiApi::Claude, text, "claude-haiku-5-5", true, true), v) && v["fallbacks"].type == json::Value::Null, "haiku khong co fallback");

    auto answer = [](const std::string& stop, const std::string& inner) {
        return "{\"content\":[{\"type\":\"thinking\",\"thinking\":\"\"},{\"type\":\"text\",\"text\":" + json::quote(inner) +
               "}],\"stop_reason\":\"" + stop + "\",\"usage\":{\"input_tokens\":100,\"output_tokens\":23}}";
    };
    const std::string good = "{\"mistakes\":[{\"before\":\"" + utf8(u"Tôi ") + "\",\"wrong\":\"" + utf8(u"giành") + "\",\"right\":\"" + utf8(u"dành") +
        "\",\"reason\":\"r\"},{\"before\":\"" + utf8(u"Tôi ") + "\",\"wrong\":\"" + utf8(u"dành") + "\",\"right\":\"" + utf8(u"giành") +
        "\",\"reason\":\"r\"},{\"before\":\"\",\"wrong\":\"x\",\"right\":\"x\",\"reason\":\"\"}]}";
    AiReply r = readAiReply(AiApi::Claude, 200, answer("end_turn", good));
    expect(r.status == AiStatus::Ok && r.fixes.size() == 2 && r.tokens == 123, "doc cau tra loi");
    const auto found = locateFixes(text, r.fixes);
    expect(found.size() == 2 && text.substr(found[0].pos, 5) == u"giành" && text.substr(found[1].pos, 4) == u"dành", "vi tri loi");
    expect(readAiReply(AiApi::Claude, 200, answer("end_turn", "{\"mistakes\":[]}")).status == AiStatus::Ok, "khong co loi");
    expect(readAiReply(AiApi::Claude, 200, answer("end_turn", "abc")).status == AiStatus::Unreadable, "tra loi hong");
    expect(readAiReply(AiApi::Claude, 200, answer("schema_enforcement_failed", good)).status == AiStatus::Unreadable, "sai dang");
    expect(readAiReply(AiApi::Claude, 200, answer("refusal", good)).status == AiStatus::Refused, "tu choi");
    expect(readAiReply(AiApi::Claude, 200, answer("max_tokens", good)).status == AiStatus::TooLong, "qua dai");
    expect(readAiReply(AiApi::Claude, 200, "<html>").status == AiStatus::Unreadable, "khong phai json");
    const std::string error = "{\"type\":\"error\",\"error\":{\"type\":\"x\",\"message\":\"loi\"}}";
    const std::pair<int, AiStatus> codes[] = {{0, AiStatus::NoConnection}, {400, AiStatus::Other}, {401, AiStatus::BadKey}, {402, AiStatus::NoMoney},
        {403, AiStatus::NotAllowed}, {404, AiStatus::NoModel}, {413, AiStatus::TooLong}, {429, AiStatus::TooMany}, {500, AiStatus::Busy}, {529, AiStatus::Busy}};
    for (const auto& [code, status] : codes)
        expect(readAiReply(AiApi::Claude, code, error).status == status && (!code || readAiReply(AiApi::Claude, code, error).detail == u"loi"), "ma loi http");

    // Kiểu của OpenAI, dùng cho Gemini, ChatGPT và các hãng khác
    expect(json::parse(aiRequest(AiApi::ChatSchema, text, "gemini-x", false, false), v) && v["messages"].items.size() == 2 &&
               v["messages"].items[1]["content"].text == "<text>\n" + utf8(u"Tôi giành thời gian.\nTôi dành giải \"nhất\"") + "\n</text>" &&
               v["response_format"]["json_schema"]["schema"]["properties"]["mistakes"]["type"].text == "array" && v["max_tokens"].type == json::Value::Null, "yeu cau kieu openai");
    expect(json::parse(aiRequest(AiApi::ChatJson, text, "m", false, false), v) && v["response_format"]["type"].text == "json_object", "yeu cau json");
    expect(json::parse(aiRequest(AiApi::ChatPlain, text, "m", false, false), v) && v["response_format"].type == json::Value::Null, "yeu cau khong mau");
    const std::string fast = aiRequest(AiApi::ChatSchema, text, "m", false, false, true);
    expect(json::parse(fast, v) && fast.find("reason") == std::string::npos && fast.size() * 3 < aiRequest(AiApi::ChatSchema, text, "m", false, false).size() * 4, "cau hoi gon khi dang go");
    expect(aiRequest(AiApi::ChatSchema, text, "m", false, false, true, false, true).find("grammar") != std::string::npos && fast.find("grammar") == std::string::npos, "soat ngu phap");
    LiveCheck half;
    expect(half.passage(u"hôm nay trời đẹp quá ch", false) == u"hôm nay trời đẹp quá", "bo chu dang do");
    const AiReply rest = readAiReply(AiApi::ChatSchema, 429, R"({"error":{"message":"q","details":[{"quotaId":"XPerDayY"},{"retryDelay":"17.5s"}]}})");
    expect(rest.status == AiStatus::TooMany && rest.daily && rest.waitSeconds == 17, "thoi gian phai nghi");
    auto chat = [](const std::string& stop, const std::string& inner) {
        return "{\"choices\":[{\"message\":{\"role\":\"assistant\",\"content\":" + json::quote(inner) + ",\"refusal\":null},\"finish_reason\":\"" + stop +
               "\"}],\"usage\":{\"prompt_tokens\":9,\"completion_tokens\":1,\"total_tokens\":10}}";
    };
    const AiApi any = AiApi::ChatJson;
    for (const std::string& inner : {good, "```json\n" + good + "\n```", "Here:\n" + good}) {
        r = readAiReply(any, 200, chat("stop", inner));
        expect(r.status == AiStatus::Ok && r.fixes.size() == 2 && r.tokens == 10, "doc cau tra loi kieu openai");
    }
    expect(readAiReply(any, 200, chat("length", good)).status == AiStatus::TooLong && readAiReply(any, 200, chat("content_filter", good)).status == AiStatus::Refused &&
               readAiReply(any, 200, chat("stop", "")).status == AiStatus::Unreadable && readAiReply(any, 200, "{\"choices\":[]}").status == AiStatus::Unreadable, "tra loi khong dung duoc");
    // Đúng nguyên văn các máy chủ trả về ngày 23/12/2026 khi key sai
    const std::pair<int, const char*> wrongKeys[] = {
        {400, R"([{"error":{"code":400,"message":"Please pass a valid API key","status":"INVALID_ARGUMENT"}}])"},
        {401, R"({"error":{"message":"Incorrect API key provided: khong-ph*******that.","type":"invalid_request_error","param":null,"code":"invalid_api_key"}})"},
        {401, R"({"detail":"Invalid API Key"})"},
        {400, R"({"code":"invalid-argument","error":"Incorrect API key provided. You can obtain an API key from https://console.x.ai."})"},
        {401, R"({"error":{"message":"Missing Authentication header","code":401}})"}};
    for (const auto& [code, reply] : wrongKeys) {
        r = readAiReply(any, code, reply);
        expect(r.status == AiStatus::BadKey && !r.detail.empty() && !aiFormatRejected(code, reply), "key sai");
    }
    expect(readAiReply(any, 429, R"({"error":{"message":"You exceeded your current quota","type":"insufficient_quota","code":"insufficient_quota"}})").status == AiStatus::NoMoney, "het tien");
    expect(aiFormatRejected(400, R"({"error":{"message":"This model does not support response format `json_schema`"}})") && !aiFormatRejected(500, "json_schema"), "khong nhan mau");
    const auto models = readAiModels(R"({"data":[{"id":"models/gemini-b"},{"id":"gemini-a"},{"id":"text-embedding-3"},{"id":"gpt-image-2"},{"id":"gemini-a"},{"id":"a\"b"},{"id":"openai/gpt-oss-20b"}]})");
    expect(models == std::vector<std::string>{"gemini-a", "gemini-b", "openai/gpt-oss-20b"} && readAiModels("x").empty(), "danh sach model");

    auto at = [](const std::u16string& s, std::vector<AiFix> f) {
        std::string o;
        for (const FoundFix& x : locateFixes(s, f)) o += std::to_string(x.pos) + "/" + std::to_string(x.fix) + " ";
        return o;
    };
    expect(at(u"cơm cơ cơm", {{u"", u"cơ", u"cớ", u""}}) == "4/0 ", "khong an vao giua chu");
    expect(at(u"xa xa xa", {{u"sai", u"xa", u"sa", u""}}).empty(), "khong chac thi bo");
    expect(at(u"a xa b xa", {{u"b ", u"xa", u"sa", u""}, {u"a ", u"xa", u"sa", u""}}) == "2/1 7/0 ", "tra loi khong theo thu tu");
    expect(at(u"đi xa xa", {{u"đi ", u"xa xa", u"x", u""}, {u"đi ", u"xa", u"y", u""}}) == "3/0 ", "khong chong len nhau");
    expect(at(u"ko biết, ko hiểu", {{u"", u"ko", u"không", u""}, {u"biết, ", u"ko", u"không", u""}}) == "0/0 9/1 ", "hai cho giong nhau");

    Speller s;
    expect(!s.setUserWords(u"Đăk = Đăk\nko = không") && s.accepts(u"đăk") && s.accepts(u" ĐĂK ") && !s.accepts(u"ko") && !s.accepts(u"abc"), "tu nguoi dung chap nhan");
}

// Các ví dụ trong app/guide_window.cpp phải gõ ra đúng như đã viết
void testGuide() {
    using M = vk::InputMethod;
    std::istringstream macros("vn||Vi\xE1\xBB\x87t Nam\n");
    vk::Composer c;
    c.loadMacros(macros);
    const struct { M method; const char* keys; const char16_t* want; } examples[] = {
        {M::Telex, "tieengs Vieetj", u"tiếng Việt"}, {M::Telex, "dduwowngf", u"đường"}, {M::Telex, "dduowngf", u"đường"}, {M::Telex, "w", u"ư"},
        {M::Telex, "aw ow uw aa ee oo", u"ă ơ ư â ê ô"}, {M::Telex, "tess", u"tes"}, {M::Telex, "tesz", u"te"}, {M::Telex, "tiengse", u"tiếng"},
        {M::Telex, "[ ]", u"[ ]"}, {M::Telex, "vn ", u"Việt Nam "}, {M::TelexBrackets, "[ ]", u"ơ ư"}, {M::SimpleTelex, "w", u"w"},
        {M::Vni, "d9u7o7ng2", u"đường"}, {M::Vni, "a6 o7 a8 d9 a1 a2 a3 a4 a5 a10", u"â ơ ă đ á à ả ã ạ a"},
        {M::Viqr, "a^ o+ a( dd a' a` a? a~ a.", u"â ơ ă đ á à ả ã ạ"},
        {M::TelexVni, "tieengs", u"tiếng"}, {M::TelexVni, "tie6ng1", u"tiếng"},
    };
    for (const auto& e : examples) {
        c.engine.setMethod(e.method);
        check(c, e.keys, e.want);
    }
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

void testMacroExtras() {
    std::tm t{};
    t.tm_year = 126; t.tm_mon = 11; t.tm_mday = 5; t.tm_wday = 6; t.tm_hour = 15; t.tm_min = 4; t.tm_sec = 9;
    auto text = [&](const char16_t* s) { return vk::expandMacro(s, t).text; };
    expect(text(u"%dd/MM/yyyy%") == u"05/12/2026", "ngay");
    expect(text(u"%dddd, d-M-yy% %HH:mm:ss% %h:mm tt%") == u"Thứ bảy, 5-12-26 15:04:09 3:04 PM", "cac kieu ngay gio");
    expect(text(u"giam 50% cho %ten% 100%") == u"giam 50% cho %ten% 100%", "% thuong");
    expect(text(u"5% d %") == u"5% d %" && text(u"%%") == u"%%", "% co dau cach");
    vk::Expanded e = vk::expandMacro(u"\\frac{|}{}", t);
    expect(e.text == u"\\frac{}{}" && e.caret && e.after == 3, "con tro");
    e = vk::expandMacro(u"|x| || y", t);
    expect(e.text == u"|x| || y" && !e.caret, "nhieu dau | giu nguyen");
    e = vk::expandMacro(u"a%|%b", t);
    expect(e.text == u"a|b" && !e.caret, "dau | thuong");
    e = vk::expandMacro(u"xong|", t);
    expect(e.text == u"xong" && e.caret && e.after == 0, "con tro o cuoi");
    expect(vk::arrowsFor(u"e\u0302\u0301x", 4) == 2 && vk::arrowsFor(u"ab\xD83D\xDE00", 3) == 2, "so mui ten");

    std::istringstream macros("fr||fr(|) ế\n");
    vk::Composer c;
    c.loadMacros(macros);
    c.charset = vk::Charset::Compound;
    c.key(u'f'); c.key(u'r');
    vk::Edit k = c.key(u' ');
    expect(k.caret && k.backspaces == 2 && k.insert.substr(0, 5) == u"fr() " && k.left == k.insert.size() - 3, "phan sua co con tro");
    c.key(u'f'); c.key(u'r');
    k = c.delimiter(true);
    expect(k.caret && k.left && !c.newLine(), "Enter bi bo khi co con tro");
    vk::InlineText in(c);
    in.key(u'f'); in.key(u'r');
    vk::InlineText::Step s = in.delimiter(true);
    expect(s.eat && s.end && s.left == k.left && s.text == k.insert, "co con tro o co che IME");

    ChordTracker chord;
    chord.press(0, 1); chord.press(1, 2);
    expect(chord.release(1) == 3 && chord.release(2) == 0, "Ctrl+Shift mot lan");
    chord.press(0, 1); chord.press(1, 2); chord.press(3, 0);
    expect(chord.release(1) == 0, "bam phim khac thi thoi");
    chord.press(0, 1); chord.press(1, 2); chord.press(3, 4);
    expect(chord.release(4) == 7, "ba phim khac hai phim");
    chord.press(0, 2);
    expect(chord.release(2) == 0, "mot phim khong tinh");

    int bad = -1;
    AppRules r = AppRules::parse(L"chrome.exe = on charset=viqr\r\nChrome.exe \"*Google Docs*; a=b?\" = off fix=2\r\n\"C:\\x y.exe\" = off\r\n", &bad);
    expect(bad == 0 && r.all().size() == 3, "doc quy tac co tieu de");
    AppRule w = r.find(L"chrome.exe", L"Bai viet - GOOGLE DOCS - Chrome");
    expect(w.mode == AppMode::Off && w.suggestFix == 2 && w.charset == 3, "tieu de de len quy tac chung");
    expect(r.find(L"chrome.exe", L"a=bc").mode == AppMode::Off && r.find(L"chrome.exe", L"a=bcd").mode == AppMode::On, "mau ? va nhieu mau");
    expect(r.find(L"chrome.exe").mode == AppMode::On && r.find(L"x y.exe").mode == AppMode::Off, "khong co tieu de");
    expect(r.usesTitles(L"chrome.exe") && !r.usesTitles(L"x y.exe"), "co mau tieu de");
    expect(AppRules::parse(r.serialize(), &bad).serialize() == r.serialize() && bad == 0, "luu tieu de");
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
// Cơ chế IME phải cho ra đúng chữ như cơ chế hook khi gõ liền tới
void testInline() {
    std::istringstream macros("vn||Viet Nam\n\\=||xx\n");
    vk::Composer hook, inner;
    hook.loadMacros(macros);
    macros.clear();
    macros.seekg(0);
    inner.loadMacros(macros);
    const std::string keys = "aaeeoouuiiwwddsfrxjzntghcvn129.,?!([\\= \n  ";
    unsigned seed = 7;
    for (int round = 0; round < 3000; ++round) {
        for (vk::Composer* c : {&hook, &inner}) {
            c->engine.setMethod(static_cast<vk::InputMethod>(round % vk::kInputMethodCount));
            c->charset = static_cast<vk::Charset>(round % vk::kCharsetTotal);
            c->autoCapitalize = round % 2 != 0;
            c->reset();
        }
        vk::InlineText text(inner);
        std::u16string a, b, composing;
        std::string typed;
        for (int i = 0; i < 30; ++i) {
            seed = seed * 1103515245 + 12345;
            char16_t ch = keys[(seed >> 16) % keys.size()];
            typed += static_cast<char>(ch);
            vk::Edit e = ch == u'\n' ? hook.delimiter(true) : hook.key(ch);
            if (!e.passThrough) {
                a.erase(a.size() - std::min(a.size(), e.backspaces));
                a += e.insert;
            }
            if (e.passThrough || ch == u'\n') a += ch;
            vk::InlineText::Step s = ch == u'\n' ? text.delimiter(true) : text.key(ch);
            if (s.eat || s.end) composing = s.text;
            if (s.end) { b += composing; composing.clear(); }
            if (!s.eat) b += ch;
            // Lời nhắc chính tả ở cơ chế IME dựa vào điều này
            if (ch == u' ') expect(hook.recent() == inner.recent(), "chu vua go giong nhau");
        }
        ++total;
        if (a != b + composing) {
            ++failures;
            if (failures < 8) std::printf("FAIL ime [%s]\n  hook %s\n  ime  %s\n", typed.c_str(), utf8(a).c_str(), utf8(b + composing).c_str());
        }
    }
}

void testSpelling() {
    const std::u16string old = u"hòa HÒE thủy Thúy lóa quý hoàn ngoài khuỷu xòe của mùa hóa";
    const std::u16string modern = u"hoà HOÈ thuỷ Thuý loá quý hoàn ngoài khuỷu xoè của mùa hoá";
    expect(vk::withToneStyle(old, true) == modern, "sang dau kieu moi");
    expect(vk::withToneStyle(modern, false) == old, "sang dau kieu cu");
    for (bool style : {false, true}) {   // engine và phép đổi phải cùng một cách đặt dấu
        vk::Composer c;
        vk::EngineOptions o;
        o.modernTone = style;
        c.engine.setOptions(o);
        check(c, "hoaf hoef thuyr quys loas khoer", style ? u"hoà hoè thuỷ quý loá khoẻ" : u"hòa hòe thủy quý lóa khỏe");
    }
    vk::Speller s;
    // Mọi từ trong đoạn đúng này phải được chấp nhận
    const char16_t* good[] = {
        u"Tất cả mọi người sinh ra đều có quyền bình đẳng. Tạo hoá cho họ những quyền không ai có thể xâm phạm được; trong "
        u"những quyền ấy, có quyền được sống, quyền tự do và quyền mưu cầu hạnh phúc.",
        u"Trăm năm trong cõi người ta, chữ tài chữ mệnh khéo là ghét nhau. Trải qua một cuộc bể dâu, những điều trông thấy mà "
        u"đau đớn lòng.",
        u"quốc quýt quỳnh quẻ quở quăng giếng giặt gìn giữa giường nghiêng ngoằn ngoèo khuỷu tay khuya khoắt nguệch ngoạc "
        u"tuềnh toàng xoèn xoẹt yểu điệu yếm ỷ lại ý kiến kỹ lý mỹ tỷ thuở huơ quyển thuyết xuýt xoa boong oóc hươu rượu "
        u"Đắk Lắk Nguyễn Huệ Huế Hoà Hòa thuỷ thủy ngoáy loay hoay chuếnh ưỡn ẹo ghế ghi nghề kẻ cô"};
    for (const char16_t* text : good)
        for (const vk::SpellIssue& i : s.check(text)) {
            expect(false, "bao nham tu dung");
            std::printf("  [%s]\n", utf8(std::u16string(text).substr(i.pos, i.length)).c_str());
        }
    auto first = [&](const char16_t* text) {
        auto v = s.check(text);
        return v.size() == 1 ? v[0].suggestion : std::u16string(u"?") + static_cast<char16_t>(u'0' + v.size());
    };
    expect(first(u"nghành y") == u"ngành", "nghanh");
    expect(first(u"Gê gớm") == u"Ghê", "ge");
    expect(first(u"Sử lý ảnh") == u"Xử lý", "su ly");
    expect(first(u"BỔ XUNG") == u"BỔ SUNG", "viet hoa ca cum");
    expect(first(u"viêt") == u"", "thieu dau");
    expect(first(u"tiêngs") == u"", "sai cau tao");
    expect(s.check(u"Windows file_viêt.txt hello x2ế https://a.vn").empty(), "bo qua ma va tieng Anh");
    std::u16string wrong, right;
    expect(s.checkTail(u"mình đã sử lý ", wrong, right) && wrong == u"sử lý" && right == u"xử lý", "nhac khi go");
    expect(!s.checkTail(u"sử lý xong ", wrong, right), "chi xet cuoi doan");
    expect(s.setUserWords(u"ko = không\r\nnghành = nghành") == 0, "tu cua toi");
    expect(first(u"Ko biết") == u"Không" && s.check(u"nghành").empty(), "dung tu cua toi");
    expect(s.setUserWords(u"a = b\nsai") == 2, "bao dong sai tu dien");

    std::ifstream file(DICTIONARY, std::ios::binary);
    vk::Speller d;
    expect(d.loadDictionary({std::istreambuf_iterator<char>(file), {}}) > 50000, "doc tu dien");
    auto suggest = [&](const char16_t* text) {
        auto v = d.check(text);
        return v.size() == 1 ? v[0].suggestion : std::u16string(u"?") + static_cast<char16_t>(u'0' + v.size());
    };
    expect(suggest(u"Xinh đẹp và dễ xợ") == u"sợ", "de so");
    expect(suggest(u"kỷ thuật mới") == u"kỹ thuật", "hoi nga");
    expect(suggest(u"ở chung tâm lớn") == u"trung tâm", "ch tr");
    expect(suggest(u"buổi sán") == u"buổi sáng", "n ng");
    expect(suggest(u"mùa suân") == u"xuân", "s x");
    struct { const char16_t *text, *want; } slips[] = {   // gõ thiếu dấu, sai dấu, nhầm phím
        {u"học tiêng Anh", u"tiếng"}, {u"tiếng Viêt Nam", u"Việt Nam"}, {u"có thễ là", u"thể"}, {u"rấtt đẹp", u"rất"}, {u"tổ chưc lại", u"chức"},
        {u"đả làm xong", u"đã"}, {u"bạn củng thế", u"cũng"}, {u"rất nhiêù", u"nhiều"}, {u"bao giờ hki đến", u"khi"}, {u"ngày hômnay", u"hôm nay"},
        {u"lĩnh vục mới", u"lĩnh vực"}, {u"cổng ty lớn", u"công ty"}, {u"được giãi thưởng", u"giải thưởng"}};
    for (const auto& c : slips)
        if (suggest(c.text) != c.want) {
            expect(false, "goi y tu gan nhat");
            std::printf("  [%s] -> [%s]\n", utf8(c.text).c_str(), utf8(suggest(c.text)).c_str());
        }
    for (const char16_t* text : {u"củng cố đội ngũ, đả kích, chia sẻ", u"dài 5 kilômét", u"cả nước cùng làm", u"mở file trên web rồi copy", u"Zürich và Curaçao",
                                 u"Nguyễn Văn Đễ"})
        for (const vk::SpellIssue& i : d.check(text)) {
            expect(false, "tu dien bao nham");
            std::printf("  [%s] -> [%s]\n", utf8(std::u16string(text).substr(i.pos, i.length)).c_str(), utf8(i.suggestion).c_str());
        }
    expect(d.checkTail(u"đẹp rấtt ", wrong, right) && right == u"rất", "nhac chu go sai");
    expect(!d.checkTail(u"mở file ", wrong, right), "khong nhac tieng Anh");
    size_t pos = 0;
    expect(d.checkTail(u"lời chia sẽ.", wrong, right, &pos) && right == u"chia sẻ" && pos == 4, "nhac truoc dau cau");
    expect(!d.checkTail(u"tôi củng ", wrong, right) && d.checkTail(u"tôi củng được ", wrong, right, &pos) && right == u"cũng được" && pos == 4, "nhac khi du hai ben");
    expect(d.checkTail(u"bạn đả làm ", wrong, right, &pos) && wrong == u"đả" && right == u"đã" && pos == 4 && !d.checkTail(u"đả kích ai ", wrong, right), "nhac chu dung truoc");
    {   // chữ sai cấu tạo bị trả về phím gốc
        vk::Composer c;
        vk::EngineOptions loose;
        loose.spellCheck = loose.autoRestore = false;
        c.loose.setOptions(loose);
        c.findSlips = true;
        auto slip = [&](const char* keys) {
            c.reset();
            for (; *keys; ++keys) c.key(static_cast<char16_t>(*keys));
            return c.undone().empty() ? std::u16string() : d.meant(c.recent(), c.undone());
        };
        const std::pair<const char*, const char16_t*> typos[] = {{"uwngs dugj ", u"dụng"}, {"khoog ", u"không"}, {"nhuwg ", u"nhưng"}, {"ddepj raatts ", u"rất"}, {"chugs ", u"chúng"}};
        for (const auto& [keys, want] : typos)
            if (const std::u16string got = slip(keys); got != want) {
                expect(false, "hieu chu da tra ve phim goc");
                std::printf("  [%s] man hinh [%s] con dau [%s] doan [%s]\n", keys, utf8(c.recent()).c_str(), utf8(c.undone()).c_str(), utf8(got).c_str());
            }
        expect(slip("dungf ") == u"" && slip("dungf windows ") == u"" && slip("cos speed ") == u"" && slip("cais book ") == u"", "khong doan tieng Anh");
    }
    expect(suggest(u"KỶ THUẬT") == u"KỸ THUẬT", "viet hoa");
    for (const char16_t* text : good)
        for (const vk::SpellIssue& i : d.check(text))
            std::printf("  tu dien bao [%s] -> [%s]\n", utf8(std::u16string(text).substr(i.pos, i.length)).c_str(), utf8(i.suggestion).c_str());
    expect(d.checkTail(u"học kỷ thuật ", wrong, right) && right == u"kỹ thuật", "nhac theo tu dien");
    expect(!d.checkTail(u"học kỹ thuật ", wrong, right), "khong nhac tu dung");
    for (const std::u16string text : {u"kỷ thuật mới", u"mùa suân", u"KỶ THUẬT", u"buổi sán", u"ko biết"}) {   // nút "Bỏ qua từ này"
        d.setUserWords({});
        const auto found = d.check(text);
        if (found.empty()) continue;
        const std::u16string word = text.substr(found[0].pos, found[0].length);
        expect(!d.setUserWords(word + u" = " + word) && d.accepts(word) && d.check(text).empty(), "bo qua tu nay");
    }
}

}  // namespace

void testLiveCheck() {
    using namespace vk;
    LiveCheck l;
    expect(l.passage(u"xin chào").empty() && l.passage(u"how are you doing").empty() && l.passage(u"").empty(), "qua ngan hoac khong phai tieng Viet");
    const std::u16string a = u"Câu một đây. Câu hai đây. Mình đã dành được giải ";
    const std::u16string sent = l.passage(a);
    expect(sent == u"Câu hai đây. Mình đã dành được giải", "gui cau dang go va cau truoc");
    expect(l.passage(a).empty() && l.passage(a + u" ").empty(), "khong gui lai khi chua co gi moi");
    const std::vector<AiFix> fixes = {{u"Mình đã ", u"dành", u"giành", u""}};
    const LiveCheck::Sent first = l.sent();
    l.answered(a + u"nhất", first, fixes);
    Hint h = l.next(a + u"nhất");
    expect(h && h.right == u"giành" && a.compare(h.pos, 4, u"dành") == 0 && !l.next(a), "goi y dung cho du da go them");
    l.answered(u"Câu khác hẳn rồi nhé", first, fixes);
    expect(!l.next(u"Câu khác hẳn rồi nhé"), "chu da doi thi bo");
    l.answered(a, first, fixes);
    l.ignore(h);
    l.answered(a, first, fixes);
    expect(!l.next(a), "da bo qua thi khong nhac lai");
    l.reset();
    l.answered(a, first, fixes);
    expect(!l.next(a), "sang cho khac thi bo cau tra loi cu");
    expect(!hintFits(a, {a.find(u"dành") + 1, u"ành", u"x"}) && !hintFits(u"dành " + std::u16string(300, u'a'), {0, u"dành", u"x"}), "tron tu va khong qua xa");
    LiveCheck two;
    const std::u16string b = u"tôi xử dụng nghành này ";
    two.passage(b);
    two.answered(b, two.sent(), {{u"tôi ", u"xử dụng", u"sử dụng", u""}, {u"xử dụng ", u"nghành", u"ngành", u""}, {u"nghành ", u"này", u"dòng\nmới", u""}});
    expect(two.next(b).right == u"ngành" && two.next(b).right == u"sử dụng" && !two.next(b), "gan con tro truoc, bo goi y co xuong dong");
    expect(l.passage(std::u16string(400, u'a') + u" một hai ba ế").size() < 300, "cat doan dai o dau tu");
    // Hai câu hỏi chạy cùng lúc, câu sau về trước, và giữa chừng đã sửa một chỗ phía trước
    LiveCheck both;
    const std::u16string c1 = u"tôi xử dụng máy này để dành chiến ", c2 = c1 + u"thắng nghành ", now = u"tôi cứ sử dụng máy này để dành chiến thắng nghành ";
    both.passage(c1);
    const LiveCheck::Sent s1 = both.sent();
    both.passage(c2);
    const LiveCheck::Sent s2 = both.sent();
    both.answered(now, s2, {{u"thắng ", u"nghành", u"ngành", u""}});
    both.answered(now, s1, {{u"tôi ", u"xử dụng", u"sử dụng", u""}, {u"để ", u"dành", u"giành", u""}});
    Hint last = both.next(now), then = both.next(now);
    expect(last.right == u"ngành" && then.right == u"giành" && !now.compare(then.pos, 4, u"dành") && !both.next(now), "hai cau tra loi chong nhau");
    both.passage(u"mình đã dành được giải");
    both.answered(u"mình đã dành thời gian", both.sent(), {{u"đã ", u"dành", u"giành", u""}});
    expect(!both.next(u"mình đã dành thời gian"), "chu ngay sau da doi thi bo");

    // Composer::fix: lần sửa gửi đi phải biến đúng chữ cũ thành chữ mới, và gõ tiếp vẫn bình thường
    for (const Charset charset : {Charset::Unicode, Charset::VniWindows, Charset::Tcvn3}) {
        Composer c;
        c.charset = charset;
        std::u16string screen;
        auto put = [&](const Edit& e, char16_t ch) {
            if (e.passThrough) { screen += ch; return; }
            screen.erase(screen.size() - std::min(e.backspaces, screen.size()));
            screen += e.insert;
        };
        for (const char ch : std::string("minhf ddax danhf dduwowcj giair ")) put(c.key(ch), ch);
        const std::u16string before = c.recent();
        put(c.fix(before.find(u"dành"), 4, u"giành"), 0);
        for (const char ch : std::string("nhaats")) put(c.key(ch), ch);
        expect(c.recent() == u"mình đã giành được giải nhất" && screen == encode(c.recent(), charset), "sua giua doan roi go tiep");
        expect(c.fix(1000, 2, u"x").passThrough, "ngoai doan thi khong sua");
        put(c.fix(c.recent().find(u"nhất"), 4, u"nhì"), 0);   // đang gõ dở đúng từ này
        const Edit e = c.backspace();
        put(e.passThrough ? Edit{1, u"", false} : e, 0);
        expect(screen == encode(c.recent(), charset), "xoa lui sau khi sua");
    }
}

int main() {
    testSpelling();
    testInline();
    testAppRules();
    testVersion();
    testJson();
    testAiSpelling();
    testLiveCheck();
    testGuide();
    testMacroExtras();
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
