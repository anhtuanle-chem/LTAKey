#include "json.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace json {
namespace {

class Reader {
public:
    explicit Reader(const std::string& s) : p_(s.c_str()), end_(p_ + s.size()) {}
    bool document(Value& v) { return value(v, 0) && (space(), p_ == end_); }

private:
    void space() { while (p_ < end_ && (*p_ == ' ' || *p_ == '\t' || *p_ == '\n' || *p_ == '\r')) ++p_; }
    bool take(char c) { return p_ < end_ && *p_ == c ? (++p_, true) : false; }
    bool word(const char* w) {
        const size_t n = std::strlen(w);
        if (static_cast<size_t>(end_ - p_) < n || std::memcmp(p_, w, n)) return false;
        p_ += n;
        return true;
    }

    bool value(Value& v, int depth) {
        if (depth > 64) return false;
        space();
        if (p_ == end_) return false;
        switch (*p_) {
            case '{': return object(v, depth);
            case '[': return array(v, depth);
            case '"': v.type = Value::String; return string(v.text);
            case 't': v.type = Value::Bool; v.boolean = true; return word("true");
            case 'f': v.type = Value::Bool; return word("false");
            case 'n': return word("null");
            default: return number(v);
        }
    }
    bool object(Value& v, int depth) {
        v.type = Value::Object;
        ++p_;
        space();
        if (take('}')) return true;
        do {
            space();
            v.names.emplace_back();
            v.items.emplace_back();
            if (p_ == end_ || *p_ != '"' || !string(v.names.back())) return false;
            space();
            if (!take(':') || !value(v.items.back(), depth + 1)) return false;
            space();
        } while (take(','));
        return take('}');
    }
    bool array(Value& v, int depth) {
        v.type = Value::Array;
        ++p_;
        space();
        if (take(']')) return true;
        do {
            v.items.emplace_back();
            if (!value(v.items.back(), depth + 1)) return false;
            space();
        } while (take(','));
        return take(']');
    }
    bool number(Value& v) {
        const char* from = p_;
        while (p_ < end_ && (std::strchr("+-.eE", *p_) ? *p_ != 0 : *p_ >= '0' && *p_ <= '9')) ++p_;
        if (from == p_) return false;
        const std::string s(from, p_);
        char* stop = nullptr;
        v.type = Value::Number;
        v.number = std::strtod(s.c_str(), &stop);
        return !*stop;
    }
    bool hex(std::uint32_t& c) {
        c = 0;
        for (int i = 0; i < 4; ++i, ++p_) {
            if (p_ == end_) return false;
            const char h = *p_;
            const int d = h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : h >= 'A' && h <= 'F' ? h - 'A' + 10 : -1;
            if (d < 0) return false;
            c = c << 4 | static_cast<std::uint32_t>(d);
        }
        return true;
    }
    static void append(std::string& out, std::uint32_t c) {
        auto tail = [&](int shift) { out += static_cast<char>(0x80 | (c >> shift & 0x3F)); };
        if (c < 0x80) out += static_cast<char>(c);
        else if (c < 0x800) { out += static_cast<char>(0xC0 | c >> 6); tail(0); }
        else if (c < 0x10000) { out += static_cast<char>(0xE0 | c >> 12); tail(6); tail(0); }
        else { out += static_cast<char>(0xF0 | c >> 18); tail(12); tail(6); tail(0); }
    }
    bool string(std::string& out) {
        ++p_;
        while (p_ < end_) {
            const char c = *p_++;
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20) return false;
            if (c != '\\') { out += c; continue; }
            if (p_ == end_) return false;
            const char e = *p_++;
            if (e == 'u') {
                std::uint32_t code, low;
                if (!hex(code)) return false;
                if (code >= 0xD800 && code < 0xDC00) {   // cặp thay thế
                    if (!word("\\u") || !hex(low) || low < 0xDC00 || low > 0xDFFF) return false;
                    code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                } else if (code >= 0xDC00 && code < 0xE000) {
                    return false;
                }
                append(out, code);
                continue;
            }
            const char *from = "\"\\/bfnrt", *to = "\"\\/\b\f\n\r\t", *at = e ? std::strchr(from, e) : nullptr;
            if (!at) return false;
            out += to[at - from];
        }
        return false;
    }

    const char *p_, *end_;
};

}  // namespace

const Value& Value::operator[](const char* name) const {
    static const Value none;
    for (size_t i = 0; i < names.size(); ++i)
        if (names[i] == name) return items[i];
    return none;
}

bool parse(const std::string& source, Value& out) {
    out = {};
    return Reader(source).document(out);
}

std::string quote(const std::string& utf8) {
    static const char digits[] = "0123456789abcdef";
    std::string out = "\"";
    for (const char c : utf8) {
        const auto u = static_cast<unsigned char>(c);
        if (c == '"' || c == '\\') { out += '\\'; out += c; }
        else if (c == '\n') out += "\\n";
        else if (u < 0x20) { out += "\\u00"; out += digits[u >> 4]; out += digits[u & 15]; }
        else out += c;
    }
    return out + '"';
}

}  // namespace json
