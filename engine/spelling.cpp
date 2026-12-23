#include "spelling.h"

#include <algorithm>
#include <iterator>
#include <set>
#include <utility>

#include "composer.h"   // fromUtf8

namespace vk {
namespace {

// Mỗi nhóm: không dấu, huyền, sắc, hỏi, ngã, nặng
const std::u16string kVowels = u"aàáảãạăằắẳẵặâầấẩẫậeèéẻẽẹêềếểễệiìíỉĩịoòóỏõọôồốổỗộơờớởỡợuùúủũụưừứửữựyỳýỷỹỵ";
const std::u16string kUpper = u"AÀÁẢÃẠĂẰẮẲẴẶÂẦẤẨẪẬEÈÉẺẼẸÊỀẾỂỄỆIÌÍỈĨỊOÒÓỎÕỌÔỒỐỔỖỘƠỜỚỞỠỢUÙÚỦŨỤƯỪỨỬỮỰYỲÝỶỸỴ";

const char16_t* const kOnsets[] = {u"ngh", u"ng", u"nh", u"gh", u"gi", u"ch", u"kh", u"ph", u"th", u"tr", u"qu",
                                   u"b", u"c", u"d", u"đ", u"g", u"h", u"k", u"l", u"m", u"n", u"p", u"r", u"s",
                                   u"t", u"v", u"x", u""};

const std::set<std::u16string>& rimes() {
    static const std::set<std::u16string> r = {
        u"a", u"ac", u"ach", u"ai", u"am", u"an", u"ang", u"anh", u"ao", u"ap", u"at", u"au", u"ay",
        u"ăc", u"ăm", u"ăn", u"ăng", u"ăp", u"ăt", u"âc", u"âm", u"ân", u"âng", u"âp", u"ât", u"âu", u"ây",
        u"e", u"ec", u"em", u"en", u"eng", u"eo", u"ep", u"et", u"ê", u"êch", u"êm", u"ên", u"ênh", u"êp", u"êt", u"êu",
        u"i", u"ich", u"im", u"in", u"inh", u"ip", u"it", u"iu", u"ia", u"iêc", u"iêm", u"iên", u"iêng", u"iêp", u"iêt", u"iêu",
        u"o", u"oc", u"oi", u"om", u"on", u"ong", u"op", u"ot", u"oa", u"oac", u"oach", u"oai", u"oam", u"oan", u"oang",
        u"oanh", u"oao", u"oap", u"oat", u"oay", u"oăc", u"oăm", u"oăn", u"oăng", u"oăt", u"oe", u"oen", u"oeo", u"oet",
        u"oong", u"ooc", u"ô", u"ôc", u"ôi", u"ôm", u"ôn", u"ông", u"ôp", u"ôt", u"ơ", u"ơi", u"ơm", u"ơn", u"ơp", u"ơt",
        u"u", u"uc", u"ui", u"um", u"un", u"ung", u"up", u"ut", u"ua", u"uân", u"uâng", u"uât", u"uây", u"uê", u"uêch",
        u"uênh", u"uơ", u"uôc", u"uôi", u"uôm", u"uôn", u"uông", u"uôt", u"uy", u"uya", u"uych", u"uynh", u"uyt", u"uyn",
        u"uyu", u"uyp", u"uyên", u"uyêt", u"ư", u"ưa", u"ưc", u"ưi", u"ưm", u"ưng", u"ưt", u"ưu", u"ươc", u"ươi", u"ươm",
        u"ươn", u"ương", u"ươp", u"ươt", u"ươu", u"y", u"yêm", u"yên", u"yêng", u"yêt", u"yêu"};
    return r;
}

struct Parts { std::u16string plain; int tone = 0; bool ok = true; };   // tone theo thứ tự trong kVowels

char16_t lower(char16_t c) {
    if (c >= u'A' && c <= u'Z') return static_cast<char16_t>(c + 32);
    if (c == u'Đ') return u'đ';
    size_t i = c < 0x80 ? std::u16string::npos : kUpper.find(c);
    return i == std::u16string::npos ? c : kVowels[i];
}
char16_t upper(char16_t c) {
    if (c >= u'a' && c <= u'z') return static_cast<char16_t>(c - 32);
    if (c == u'đ') return u'Đ';
    size_t i = c < 0x80 ? std::u16string::npos : kVowels.find(c);
    return i == std::u16string::npos ? c : kUpper[i];
}
std::u16string lower(std::u16string s) {
    for (char16_t& c : s) c = lower(c);
    return s;
}
bool isLetter(char16_t c) {
    c = lower(c);
    return (c >= u'a' && c <= u'z') || c == u'đ' || (c >= 0x80 && kVowels.find(c) != std::u16string::npos);
}

Parts split(const std::u16string& word) {   // word: chữ thường
    Parts p;
    for (char16_t c : word) {
        size_t i = kVowels.find(c);
        if (i == std::u16string::npos) {
            p.plain += c;
            continue;
        }
        p.plain += kVowels[i - i % 6];
        if (int tone = static_cast<int>(i % 6)) {
            p.ok = p.ok && !p.tone;   // hai dấu thanh trong một từ
            p.tone = tone;
        }
    }
    return p;
}

bool front(const std::u16string& rime) { return !rime.empty() && std::u16string(u"eêiy").find(rime[0]) != std::u16string::npos; }

bool fits(const std::u16string& onset, const std::u16string& rime) {
    const auto& all = rimes();
    if (onset == u"qu") {
        static const std::set<std::u16string> extra = {u"ôc", u"yên", u"yêt", u"ynh", u"ych", u"yt", u"yn", u"yp", u"y"};
        if (extra.count(rime)) return true;
        return all.count(rime) && std::u16string(u"aăâeêơi").find(rime[0]) != std::u16string::npos;
    }
    if (onset == u"gi") return rime.empty() || all.count(rime) || all.count(u"i" + rime);
    if (!all.count(rime)) return false;
    if (onset == u"c" || onset == u"ng") return !front(rime);
    if (onset == u"g") return !front(rime);           // "gi..." đã xét ở trên
    if (onset == u"k" || onset == u"gh" || onset == u"ngh") return front(rime);
    if (rime[0] == u'y') return rime == u"y" ? onset.empty() || onset.size() == 1 : onset.empty();
    return true;
}

// Từ viết sai phụ âm đầu theo luật c/k, g/gh, ng/ngh: "nghành" -> "ngành"
std::u16string fixOnset(const std::u16string& word) {
    static const std::pair<const char16_t*, const char16_t*> swaps[] = {
        {u"ngh", u"ng"}, {u"ng", u"ngh"}, {u"gh", u"g"}, {u"g", u"gh"}, {u"k", u"c"}, {u"c", u"k"}};
    for (const auto& [from, to] : swaps) {
        std::u16string a = from;
        if (word.rfind(a, 0) != 0) continue;
        std::u16string fixed = to + word.substr(a.size());
        if (validSyllable(fixed)) return fixed;
    }
    return {};
}

// Lấy kiểu viết hoa của chữ gốc cho phần gợi ý
std::u16string likeCase(const std::u16string& original, std::u16string s) {
    size_t letters = 0, capitals = 0;
    for (char16_t c : original)
        if (isLetter(c)) { ++letters; capitals += lower(c) != c; }
    if (letters > 1 && capitals == letters) for (char16_t& c : s) c = upper(c);
    else if (!s.empty() && lower(original[0]) != original[0]) s[0] = upper(s[0]);
    return s;
}

std::u16string trim(const std::u16string& s) {
    size_t a = s.find_first_not_of(u" \t\r");
    return a == std::u16string::npos ? u"" : s.substr(a, s.find_last_not_of(u" \t\r") - a + 1);
}

const char16_t* const kCommon[][2] = {
    {u"xử dụng", u"sử dụng"}, {u"sử lý", u"xử lý"}, {u"sử lí", u"xử lí"}, {u"bổ xung", u"bổ sung"},
    {u"chia sẽ", u"chia sẻ"}, {u"sát nhập", u"sáp nhập"}, {u"sơ xuất", u"sơ suất"}, {u"suất sắc", u"xuất sắc"},
    {u"xuất xắc", u"xuất sắc"}, {u"suất xắc", u"xuất sắc"}, {u"suất xứ", u"xuất xứ"}, {u"sản suất", u"sản xuất"},
    {u"xản xuất", u"sản xuất"}, {u"xắp xếp", u"sắp xếp"}, {u"sắp sếp", u"sắp xếp"}, {u"xắp sếp", u"sắp xếp"},
    {u"vô hình chung", u"vô hình trung"}, {u"tựu chung", u"tựu trung"}, {u"cọ sát", u"cọ xát"},
    {u"dấu diếm", u"giấu giếm"}, {u"giấu diếm", u"giấu giếm"}, {u"trao chuốt", u"trau chuốt"},
    {u"chau chuốt", u"trau chuốt"}, {u"trãi nghiệm", u"trải nghiệm"}, {u"trãi qua", u"trải qua"},
    {u"chỉnh chu", u"chỉn chu"}, {u"đều đặng", u"đều đặn"}, {u"bắt trước", u"bắt chước"},
    {u"dành giật", u"giành giật"}, {u"dành chiến thắng", u"giành chiến thắng"}, {u"giành riêng", u"dành riêng"},
    {u"mạnh dạng", u"mạnh dạn"}, {u"thăm quan", u"tham quan"}, {u"xúc tích", u"súc tích"},
    {u"xuông sẻ", u"suôn sẻ"}, {u"suông sẻ", u"suôn sẻ"}, {u"suôn sẽ", u"suôn sẻ"}, {u"chuẩn đoán", u"chẩn đoán"},
    {u"cảm súc", u"cảm xúc"}, {u"súc phạm", u"xúc phạm"}, {u"súc tiến", u"xúc tiến"}, {u"lãng mạng", u"lãng mạn"},
    {u"kiễm tra", u"kiểm tra"}, {u"kiễm soát", u"kiểm soát"}, {u"hướng dẩn", u"hướng dẫn"}, {u"hổ trợ", u"hỗ trợ"},
    {u"sẳn sàng", u"sẵn sàng"}, {u"sẳn có", u"sẵn có"}, {u"củng như", u"cũng như"}, {u"củng vậy", u"cũng vậy"},
    {u"mổi ngày", u"mỗi ngày"}, {u"mổi người", u"mỗi người"}, {u"nổ lực", u"nỗ lực"}, {u"nghĩ ngơi", u"nghỉ ngơi"},
    {u"nghỉ rằng", u"nghĩ rằng"}, {u"suy nghỉ", u"suy nghĩ"}, {u"chử viết", u"chữ viết"}, {u"dử liệu", u"dữ liệu"},
    {u"sữa chữa", u"sửa chữa"}, {u"sửa chửa", u"sửa chữa"}, {u"sữa chửa", u"sửa chữa"}, {u"sữa lỗi", u"sửa lỗi"},
    {u"bảo đãm", u"bảo đảm"}, {u"đãm bảo", u"đảm bảo"}, {u"cãm ơn", u"cảm ơn"}, {u"giãi thích", u"giải thích"},
    {u"giãi quyết", u"giải quyết"}, {u"hiễu biết", u"hiểu biết"}, {u"phát triễn", u"phát triển"},
    {u"triễn khai", u"triển khai"}, {u"trể hẹn", u"trễ hẹn"}, {u"vẩn còn", u"vẫn còn"}, {u"xâu sắc", u"sâu sắc"},
    {u"sâu chuỗi", u"xâu chuỗi"}, {u"xum họp", u"sum họp"}, {u"xum vầy", u"sum vầy"}, {u"xung sướng", u"sung sướng"},
    {u"xuy nghĩ", u"suy nghĩ"}, {u"trò truyện", u"trò chuyện"}, {u"câu truyện", u"câu chuyện"},
    {u"trân thành", u"chân thành"}, {u"chân trọng", u"trân trọng"}, {u"chung thực", u"trung thực"},
    {u"tập chung", u"tập trung"}, {u"trương trình", u"chương trình"}, {u"chương chình", u"chương trình"},
    {u"giao động", u"dao động"}, {u"giữ dìn", u"giữ gìn"}, {u"dữ gìn", u"giữ gìn"}, {u"dúp đỡ", u"giúp đỡ"},
    {u"dản dị", u"giản dị"}, {u"rõ dàng", u"rõ ràng"}, {u"rỏ ràng", u"rõ ràng"}, {u"rỏ dàng", u"rõ ràng"},
    // Cụm đúng nhưng không có trong từ điển
    {u"lúc đầu", u"lúc đầu"}, {u"khuông nhạc", u"khuông nhạc"}, {u"bảng tính", u"bảng tính"},
    {u"cháy xém", u"cháy xém"}, {u"giăng lưới", u"giăng lưới"}, {u"dải nhiệt", u"dải nhiệt"}};

// ---- Từ điển ----

// Dạng chuẩn để so sánh: không phân biệt hoà/hòa, kỹ/kĩ
std::u16string keyOf(const Parts& p) {
    std::u16string k = p.plain;
    if (k.size() == 2 && k[1] == u'i' && std::u16string(u"hklmst").find(k[0]) != std::u16string::npos) k[1] = u'y';
    if (k == u"qui") k = u"quy";
    k += static_cast<char16_t>(u'0' + p.tone);
    return k;
}
std::u16string keyOf(const std::u16string& word) { return keyOf(split(lower(word))); }

uint64_t hashOf(const std::u16string& s) {   // FNV-1a
    uint64_t h = 14695981039346656037ull;
    for (char16_t c : s) h = (h ^ c) * 1099511628211ull;
    return h;
}

// Các cách viết hay bị lẫn với âm tiết này: mỗi cách chỉ khác một chỗ
std::vector<Parts> confusions(const Parts& p) {
    std::vector<Parts> out;
    auto plain = [&](const std::u16string& s) { out.push_back({s, p.tone, true}); };
    if (p.tone == 3 || p.tone == 4) out.push_back({p.plain, 7 - p.tone, true});   // hỏi, ngã
    const std::u16string& s = p.plain;
    static const std::vector<std::vector<std::u16string>> groups = {
        {u"s", u"x"}, {u"ch", u"tr"}, {u"gi", u"d", u"r"}, {u"l", u"n"}};
    for (const auto& g : groups)
        for (const std::u16string& from : g) {
            if (s.size() <= from.size() || s.rfind(from, 0) != 0) continue;
            // Phụ âm phải trọn vẹn: "nh", "ng" không phải là "n"
            if (kVowels.find(s[from.size()]) == std::u16string::npos) continue;
            for (const std::u16string& to : g)
                if (to != from) plain(to + s.substr(from.size()));
        }
    auto ends = [&](const char16_t* e) { std::u16string t = e; return s.size() > t.size() && s.compare(s.size() - t.size(), t.size(), t) == 0; };
    if (ends(u"ng")) plain(s.substr(0, s.size() - 1));
    else if (ends(u"n")) plain(s + u"g");
    else if (ends(u"c")) plain(s.substr(0, s.size() - 1) + u"t");
    else if (ends(u"t")) plain(s.substr(0, s.size() - 1) + u"c");
    return out;
}

// Từ chức năng đứng cạnh từ nào cũng được, nên cụm có chúng không nói lên điều gì
bool functionWord(const std::u16string& word) {
    static const std::set<std::u16string> list = {
        u"là", u"và", u"của", u"có", u"không", u"được", u"đã", u"sẽ", u"đang", u"các", u"những", u"một", u"này", u"đó",
        u"kia", u"ấy", u"với", u"cho", u"từ", u"đến", u"tới", u"ở", u"trong", u"ngoài", u"trên", u"dưới", u"trước", u"sau",
        u"khi", u"nếu", u"thì", u"mà", u"để", u"vì", u"do", u"bởi", u"nên", u"cũng", u"vẫn", u"còn", u"chỉ", u"rất", u"quá",
        u"lắm", u"hơn", u"nhất", u"như", u"về", u"ra", u"vào", u"lên", u"xuống", u"lại", u"đi", u"bị", u"phải", u"cần",
        u"tôi", u"ta", u"mình", u"bạn", u"anh", u"chị", u"em", u"ông", u"bà", u"nó", u"họ", u"chúng", u"hai", u"ba", u"bốn",
        u"năm", u"sáu", u"bảy", u"tám", u"chín", u"mười", u"mỗi", u"mọi", u"nhiều", u"ít", u"nào", u"gì", u"sao", u"đâu",
        u"người", u"việc", u"cái", u"con", u"chiếc", u"rồi", u"nữa", u"thế", u"vậy", u"đây", u"làm", u"hay", u"hoặc", u"nhưng",
        u"bằng", u"theo", u"cùng", u"qua", u"tại", u"giữa", u"trở", u"chưa", u"đều", u"số", u"lần", u"ngày", u"tháng"};
    return list.count(word) != 0;
}

// Viết tắt (VNĐ) hoặc tên riêng giữa câu (Pelé, Hồng Kông)
bool foreign(const std::u16string& text, size_t pos, const std::u16string& word) {
    const std::u16string plain = split(lower(word)).plain;
    if (std::none_of(plain.begin(), plain.end(), [](char16_t c) { return kVowels.find(c) != std::u16string::npos; })) return true;
    const bool capital = lower(word[0]) != word[0], allCaps = word.size() > 1 && lower(word[1]) != word[1];
    if (!capital || allCaps || !pos) return false;
    size_t before = text.find_last_not_of(u" \"'(\u201C\u2018", pos - 1);
    return before != std::u16string::npos && std::u16string(u".!?:\n\r-").find(text[before]) == std::u16string::npos;
}

// Cặp chữ đáng để so với từ điển
bool candidate(const std::u16string& a, const std::u16string& b) {
    const std::u16string la = lower(a), lb = lower(b);
    if (functionWord(la) || functionWord(lb)) return false;
    // Tên riêng: chữ sau viết hoa chữ đầu mà không phải cả cụm viết hoa
    bool capital = lb[0] != b[0], allCaps = b.size() > 1 && lower(b[1]) != b[1];
    if (capital && !allCaps) return false;
    auto ascii = [](const std::u16string& s) { return std::all_of(s.begin(), s.end(), [](char16_t c) { return c < 0x80; }); };
    return !(ascii(la) && ascii(lb)) && validSyllable(a) && validSyllable(b);
}

struct Word { size_t pos, length; };

std::vector<Word> words(const std::u16string& text) {
    std::vector<Word> out;
    for (size_t i = 0; i < text.size();) {
        if (!isLetter(text[i])) { ++i; continue; }
        size_t start = i;
        while (i < text.size() && isLetter(text[i])) ++i;
        // Bỏ qua mã, tên file, địa chỉ: chữ dính với số, _ @ / \ hoặc dấu chấm giữa từ
        auto glued = [&](size_t at) { return (text[at] >= u'0' && text[at] <= u'9') || text[at] == u'_' || text[at] == u'@' || text[at] == u'/' || text[at] == u'\\'; };
        bool code = (start > 0 && glued(start - 1)) || (i < text.size() && glued(i)) ||
                    (i + 1 < text.size() && text[i] == u'.' && isLetter(text[i + 1]) && lower(text[i + 1]) == text[i + 1]);
        if (!code) out.push_back({start, i - start});
    }
    return out;
}

}  // namespace

std::u16string withToneStyle(const std::u16string& text, bool modern) {
    std::u16string out = text;
    for (size_t i = 0; i < out.size();) {
        if (!isLetter(out[i])) { ++i; continue; }
        const size_t start = i;
        while (i < out.size() && isLetter(out[i])) ++i;
        if (i - start < 2) continue;
        const size_t first = kVowels.find(lower(out[i - 2])), second = kVowels.find(lower(out[i - 1]));
        if (first == std::u16string::npos || second == std::u16string::npos) continue;
        const char16_t a = kVowels[first - first % 6], b = kVowels[second - second % 6];
        if (!((a == u'o' && (b == u'a' || b == u'e')) || (a == u'u' && b == u'y'))) continue;
        // "quý": u thuộc phụ âm đầu; "ngoáo...": vần dài hơn, trước đó còn nguyên âm
        if (i - start > 2) {
            const char16_t before = lower(out[i - 3]);
            if ((a == u'u' && before == u'q') || kVowels.find(before) != std::u16string::npos) continue;
        }
        const size_t tone = first % 6 + second % 6;
        if (!tone || (first % 6 && second % 6)) continue;
        auto put = [&](size_t at, char16_t base, size_t t) {
            const char16_t c = kVowels[kVowels.find(base) + t];
            out[at] = lower(out[at]) != out[at] ? upper(c) : c;
        };
        put(i - 2, a, modern ? 0 : tone);
        put(i - 1, b, modern ? tone : 0);
    }
    return out;
}

bool validSyllable(const std::u16string& word) {
    Parts p = split(lower(word));
    if (!p.ok || p.plain.empty()) return false;
    if (p.plain == u"đăk" || p.plain == u"lăk") return true;   // Đắk Lắk
    if (p.plain.size() > 1) {   // tận cùng c, ch, p, t chỉ mang dấu sắc hoặc nặng
        const std::u16string& s = p.plain;
        char16_t last = s.back();
        bool stop = last == u'c' || last == u'p' || last == u't' || (last == u'h' && s[s.size() - 2] == u'c');
        if (stop && p.tone != 2 && p.tone != 5) return false;
    }
    for (const char16_t* o : kOnsets) {
        std::u16string onset = o;
        if (p.plain.rfind(onset, 0) == 0 && fits(onset, p.plain.substr(onset.size()))) return true;
    }
    return false;
}

Speller::Speller() {
    for (const auto& pair : kCommon) common_[pair[0]] = pair[1];
}

int Speller::setUserWords(const std::u16string& text) {
    std::map<std::u16string, std::u16string> words;
    int number = 0;
    for (size_t start = 0; start <= text.size();) {
        size_t end = text.find(u'\n', start);
        if (end == std::u16string::npos) end = text.size();
        std::u16string line = trim(text.substr(start, end - start));
        start = end + 1;
        ++number;
        if (line.empty() || line.rfind(u"//", 0) == 0) continue;
        size_t eq = line.find(u'=');
        std::u16string wrong = eq == std::u16string::npos ? u"" : lower(trim(line.substr(0, eq)));
        std::u16string right = eq == std::u16string::npos ? u"" : trim(line.substr(eq + 1));
        if (wrong.empty() || right.empty()) return number;
        words[wrong] = right;
    }
    user_ = words;
    return 0;
}

bool Speller::accepts(const std::u16string& phrase) const {
    const auto it = user_.find(lower(trim(phrase)));
    return it != user_.end() && lower(it->second) == it->first;
}

const std::u16string* Speller::find(const std::u16string& phrase) const {
    auto it = user_.find(phrase);
    if (it != user_.end()) return &it->second;
    it = common_.find(phrase);
    return it == common_.end() ? nullptr : &it->second;
}

size_t Speller::loadDictionary(std::string utf8) {
    words_.clear();
    source_ = std::move(utf8);
    for (size_t start = 0; start < source_.size();) {
        size_t end = source_.find('\n', start);
        if (end == std::string::npos) end = source_.size();
        std::u16string line = fromUtf8(source_.substr(start, end - start)), key;
        size_t syllables = 0;
        bool plain = true;
        for (size_t i = 0; i < line.size() && plain;) {
            if (line[i] == u' ' || line[i] == u'\r') { ++i; continue; }
            size_t from = i;
            while (i < line.size() && isLetter(line[i])) ++i;
            plain = i > from;   // dòng có số hay dấu câu thì bỏ
            if (plain) key += keyOf(line.substr(from, i - from));
            ++syllables;
        }
        if (plain && syllables >= 1 && syllables <= 4) words_.push_back({hashOf(key), static_cast<uint32_t>(start)});
        start = end + 1;
    }
    std::sort(words_.begin(), words_.end(), [](const Entry& a, const Entry& b) { return a.hash < b.hash; });
    return words_.size();
}

std::u16string Speller::lookUp(const std::u16string& key) const {
    const uint64_t h = hashOf(key);
    auto it = std::lower_bound(words_.begin(), words_.end(), h, [](const Entry& e, uint64_t v) { return e.hash < v; });
    if (it == words_.end() || it->hash != h) return {};
    size_t end = source_.find('\n', it->offset);
    return lower(trim(fromUtf8(source_.substr(it->offset, end == std::string::npos ? end : end - it->offset))));
}

bool Speller::known(const std::u16string* list, size_t count) const {
    std::u16string key;
    for (size_t i = 0; i < count; ++i) key += keyOf(list[i]);
    return !lookUp(key).empty();
}

std::u16string Speller::nearWord(const std::u16string& a, const std::u16string& b) const {
    const Parts pa = split(lower(a)), pb = split(lower(b));
    const std::u16string ka = keyOf(pa), kb = keyOf(pb);
    for (const Parts& v : confusions(pa))
        if (std::u16string w = lookUp(keyOf(v) + kb); !w.empty()) return withToneStyle(w, modernTone);
    for (const Parts& v : confusions(pb))
        if (std::u16string w = lookUp(ka + keyOf(v)); !w.empty()) return withToneStyle(w, modernTone);
    return {};
}

std::vector<SpellIssue> Speller::check(const std::u16string& text) const {
    std::vector<SpellIssue> out;
    const std::vector<Word> list = words(text);
    // Chữ nào đã thuộc một từ ghép có trong từ điển, hoặc đã báo lỗi, thì không ghép cặp nữa
    std::vector<bool> settled(list.size());
    for (size_t i = 0; i < list.size(); ++i) {
        size_t used = 0;
        for (size_t n = std::min<size_t>(3, list.size() - i); n; --n) {   // cụm dài trước
            const size_t pos = list[i].pos, length = list[i + n - 1].pos + list[i + n - 1].length - pos;
            const std::u16string original = text.substr(pos, length), phrase = lower(original);
            const std::u16string* right = find(phrase);
            if (!right) continue;
            if (lower(*right) != phrase) out.push_back({pos, length, likeCase(original, *right)});
            used = n;
            for (size_t k = 0; k < n; ++k) settled[i + k] = true;
            break;
        }
        if (used) {
            i += used - 1;
            continue;
        }
        const std::u16string original = text.substr(list[i].pos, list[i].length), word = lower(original);
        // Từ toàn chữ cái Latin có thể là tiếng Anh hay tên riêng nên không xét
        if (std::all_of(word.begin(), word.end(), [](char16_t c) { return c < 0x80; }) ||
            validSyllable(word) || foreign(text, list[i].pos, original) || known(&word, 1)) continue;
        std::u16string fixed = fixOnset(word);
        out.push_back({list[i].pos, list[i].length, fixed.empty() ? fixed : likeCase(original, fixed)});
        settled[i] = true;
    }
    if (words_.empty()) return out;

    std::vector<std::u16string> spelled;
    for (const Word& w : list) spelled.push_back(text.substr(w.pos, w.length));
    auto joined = [&](size_t i) {   // chữ i và i + 1 chỉ cách nhau một dấu cách
        return list[i].pos + list[i].length + 1 == list[i + 1].pos && text[list[i + 1].pos - 1] == u' ';
    };
    for (size_t i = 0; i < list.size(); ++i)
        for (size_t n = 2; n <= 4 && i + n <= list.size() && joined(i + n - 2); ++n)
            if (known(&spelled[i], n)) for (size_t k = 0; k < n; ++k) settled[i + k] = true;
    for (size_t i = 0; i + 1 < list.size(); ++i) {
        if (settled[i] || settled[i + 1] || !joined(i) || !candidate(spelled[i], spelled[i + 1])) continue;
        const std::u16string near = nearWord(spelled[i], spelled[i + 1]);
        if (near.empty()) continue;
        const size_t length = list[i + 1].pos + list[i + 1].length - list[i].pos;
        out.push_back({list[i].pos, length, likeCase(text.substr(list[i].pos, length), near)});
        settled[i] = settled[i + 1] = true;
    }
    std::sort(out.begin(), out.end(), [](const SpellIssue& a, const SpellIssue& b) { return a.pos < b.pos; });
    return out;
}

bool Speller::checkTail(const std::u16string& text, std::u16string& wrong, std::u16string& right) const {
    const size_t start = text.size() > 60 ? text.size() - 60 : 0;
    std::u16string tail = text.substr(start);
    while (!tail.empty() && tail.back() == u' ') tail.pop_back();
    const std::vector<Word> list = words(tail);
    if (list.empty() || list.back().pos + list.back().length != tail.size()) return false;
    for (size_t n = std::min<size_t>(3, list.size()); n; --n) {
        std::u16string original = tail.substr(list[list.size() - n].pos), phrase = lower(original);
        const std::u16string* found = find(phrase);
        if (!found) continue;
        if (lower(*found) == phrase) return false;
        wrong = original;
        right = likeCase(original, *found);
        return true;
    }
    // Đang gõ thì chưa biết chữ kế tiếp, nên chỉ xét khi chữ trước đó không ghép với chữ này
    if (hasDictionary() && list.size() >= 2) {
        const Word &w1 = list[list.size() - 2], &w2 = list.back();
        const std::u16string a = tail.substr(w1.pos, w1.length), b = tail.substr(w2.pos);
        const std::u16string pair[] = {a, b};
        if (w1.pos + w1.length + 1 == w2.pos && candidate(a, b) && !known(pair, 2)) {
            bool taken = false;
            for (size_t n = 2; n <= 4 && n < list.size(); ++n) {   // từ ghép kết thúc ở chữ a hoặc b
                std::vector<std::u16string> before;
                for (size_t k = list.size() - 1 - n; k < list.size(); ++k) before.push_back(tail.substr(list[k].pos, list[k].length));
                taken = taken || known(before.data(), n) || known(before.data() + 1, n);
            }
            const std::u16string near = taken ? u"" : nearWord(a, b);
            if (!near.empty()) {
                wrong = tail.substr(w1.pos);
                right = likeCase(wrong, near);
                return true;
            }
        }
    }
    std::u16string original = tail.substr(list.back().pos);
    if (foreign(tail, list.back().pos, original)) return false;
    std::u16string fixed = validSyllable(original) ? u"" : fixOnset(lower(original));
    if (fixed.empty() || std::all_of(original.begin(), original.end(), [](char16_t c) { return c < 0x80; })) return false;
    wrong = original;
    right = likeCase(original, fixed);
    return true;
}

}  // namespace vk
