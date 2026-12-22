#include "spelling.h"

#include <algorithm>
#include <iterator>
#include <set>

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
    {u"dản dị", u"giản dị"}, {u"rõ dàng", u"rõ ràng"}, {u"rỏ ràng", u"rõ ràng"}, {u"rỏ dàng", u"rõ ràng"}};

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

const std::u16string* Speller::find(const std::u16string& phrase) const {
    auto it = user_.find(phrase);
    if (it != user_.end()) return &it->second;
    it = common_.find(phrase);
    return it == common_.end() ? nullptr : &it->second;
}

std::vector<SpellIssue> Speller::check(const std::u16string& text) const {
    std::vector<SpellIssue> out;
    const std::vector<Word> list = words(text);
    for (size_t i = 0; i < list.size(); ++i) {
        size_t used = 0;
        for (size_t n = std::min<size_t>(3, list.size() - i); n; --n) {   // cụm dài trước
            const size_t pos = list[i].pos, length = list[i + n - 1].pos + list[i + n - 1].length - pos;
            const std::u16string original = text.substr(pos, length), phrase = lower(original);
            const std::u16string* right = find(phrase);
            if (!right) continue;
            if (lower(*right) != phrase) out.push_back({pos, length, likeCase(original, *right)});
            used = n;
            break;
        }
        if (used) {
            i += used - 1;
            continue;
        }
        const std::u16string original = text.substr(list[i].pos, list[i].length), word = lower(original);
        // Từ toàn chữ cái Latin có thể là tiếng Anh hay tên riêng nên không xét
        if (std::all_of(word.begin(), word.end(), [](char16_t c) { return c < 0x80; }) || validSyllable(word)) continue;
        std::u16string fixed = fixOnset(word);
        out.push_back({list[i].pos, list[i].length, fixed.empty() ? fixed : likeCase(original, fixed)});
    }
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
    std::u16string original = tail.substr(list.back().pos);
    std::u16string fixed = validSyllable(original) ? u"" : fixOnset(lower(original));
    if (fixed.empty() || std::all_of(original.begin(), original.end(), [](char16_t c) { return c < 0x80; })) return false;
    wrong = original;
    right = likeCase(original, fixed);
    return true;
}

}  // namespace vk
