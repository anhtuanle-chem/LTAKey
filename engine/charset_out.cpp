#include "charset_out.h"

#include <array>
#include <map>
#include <vector>

#include "vnconv.h"

namespace vk {
namespace {

using Table = std::map<char16_t, std::u16string>;

const int kIds[kCharsetTotal] = {
    CONV_CHARSET_UNICODE, CONV_CHARSET_TCVN3, CONV_CHARSET_VNIWIN, CONV_CHARSET_VIQR,
    CONV_CHARSET_UNIUTF8, CONV_CHARSET_UNIDECOMPOSED, CONV_CHARSET_WINCP1258,
    CONV_CHARSET_UNIREF, CONV_CHARSET_UNIREF_HEX, CONV_CHARSET_VISCII, CONV_CHARSET_VPS,
    CONV_CHARSET_BKHCM2, CONV_CHARSET_BKHCM1, CONV_CHARSET_VIETWAREX, CONV_CHARSET_VIETWAREF,
    CONV_CHARSET_UNI_CSTRING, CONV_CHARSET_XUTF8};

// Windows-1252, 0x80..0x9F (0: không có ký tự, giữ nguyên số)
const char16_t k1252[32] = {
    0x20AC, 0, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0, 0x017D, 0,
    0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0, 0x017E, 0x0178};

char16_t byteToChar(UKBYTE b, Charset cs) {
    if (cs == Charset::Cp1258) {
        switch (b) {   // các chỗ Windows-1258 khác Windows-1252
            case 0xC3: return 0x0102; case 0xE3: return 0x0103;   // Ă ă
            case 0xD0: return 0x0110; case 0xF0: return 0x0111;   // Đ đ
            case 0xD5: return 0x01A0; case 0xF5: return 0x01A1;   // Ơ ơ
            case 0xDD: return 0x01AF; case 0xFD: return 0x01B0;   // Ư ư
            case 0xCC: return 0x0300; case 0xEC: return 0x0301;   // huyền sắc
            case 0xD2: return 0x0309; case 0xDE: return 0x0303;   // hỏi ngã
            case 0xF2: return 0x0323;                             // nặng
        }
    }
    char16_t c = b >= 0x80 && b < 0xA0 ? k1252[b - 0x80] : 0;
    return c ? c : b;
}

int charToByte(char16_t c) {   // -1: không có trong Windows-1252
    if (c < 0x100) return c;
    for (int i = 0; i < 32; ++i)
        if (k1252[i] == c) return 0x80 + i;
    return -1;
}

Table makeTable(Charset cs) {
    const std::u16string letters =
        u"àáảãạăằắẳẵặâầấẩẫậèéẻẽẹêềếểễệìíỉĩịòóỏõọôồốổỗộơờớởỡợùúủũụưừứửữựỳýỷỹỵđ"
        u"ÀÁẢÃẠĂẰẮẲẴẶÂẦẤẨẪẬÈÉẺẼẸÊỀẾỂỄỆÌÍỈĨỊÒÓỎÕỌÔỒỐỔỖỘƠỜỚỞỠỢÙÚỦŨỤƯỪỨỬỮỰỲÝỶỸỴĐ";
    Table table;
    for (char16_t ch : letters) {
        UKBYTE in[2] = {static_cast<UKBYTE>(ch & 0xFF), static_cast<UKBYTE>(ch >> 8)};
        UKBYTE out[32];
        int inLen = sizeof(in), outLen = sizeof(out);
        if (VnConvert(CONV_CHARSET_UNICODE, kIds[static_cast<int>(cs)], in, out, &inLen, &outLen) != 0)
            continue;
        std::u16string& s = table[ch];
        if (cs == Charset::Compound)
            for (int i = 0; i + 1 < outLen; i += 2) s += static_cast<char16_t>(out[i] | (out[i + 1] << 8));
        else
            for (int i = 0; i < outLen; ++i) s += byteToChar(out[i], cs);
    }
    return table;
}

std::u16string toUnicode(std::vector<UKBYTE>& in, int id) {
    if (in.empty()) return {};
    std::vector<UKBYTE> out(in.size() * 4 + 16);
    int inLen = static_cast<int>(in.size()), outLen = static_cast<int>(out.size());
    VnConvert(id, CONV_CHARSET_UNICODE, in.data(), out.data(), &inLen, &outLen);
    std::u16string s;
    for (int i = 0; i + 1 < outLen; i += 2) s += static_cast<char16_t>(out[i] | (out[i + 1] << 8));
    in.clear();
    return s;
}

}  // namespace

std::u16string encode(const std::u16string& text, Charset cs) {
    if (cs == Charset::Unicode) return text;
    // Tạo khi dùng lần đầu: bảng của ukengine chưa chắc sẵn sàng lúc khởi tạo toàn cục
    static std::array<Table, kCharsetTotal> tables;
    Table& table = tables[static_cast<size_t>(cs)];
    if (table.empty()) table = makeTable(cs);
    std::u16string out;
    for (char16_t ch : text) {
        auto it = table.find(ch);
        if (it == table.end()) out += ch;
        else out += it->second;
    }
    return out;
}

std::u16string decode(const std::u16string& text, Charset cs) {
    if (cs == Charset::Unicode) return text;
    std::vector<UKBYTE> run;
    if (cs == Charset::Compound || cs == Charset::Cp1258) {   // cùng là chữ + dấu rời
        for (char16_t c : text) {
            run.push_back(static_cast<UKBYTE>(c & 0xFF));
            run.push_back(static_cast<UKBYTE>(c >> 8));
        }
        return toUnicode(run, CONV_CHARSET_UNIDECOMPOSED);
    }
    const int id = kIds[static_cast<int>(cs)];
    std::u16string out;
    for (char16_t c : text) {
        int b = charToByte(c);
        if (b >= 0) {
            run.push_back(static_cast<UKBYTE>(b));
        } else {               // ký tự ngoài bảng mã: giữ nguyên
            out += toUnicode(run, id);
            out += c;
        }
    }
    return out + toUnicode(run, id);
}

}  // namespace vk
