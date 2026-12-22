#include "app_rules.h"

#include <cwctype>
#include <iterator>
#include <sstream>

const wchar_t* const kCharsetKeys[] = {
    L"unicode", L"tcvn3", L"vni", L"viqr", L"utf8", L"tohop", L"cp1258", L"ncr", L"ncrhex",
    L"viscii", L"vps", L"bkhcm2", L"bkhcm1", L"vietwarex", L"vietwaref", L"cstring", L"xutf8"};
const int kCharsetKeyCount = static_cast<int>(std::size(kCharsetKeys));
const wchar_t* const kMethodKeys[] = {
    L"telex", L"telex[]", L"telexdongian", L"vni", L"viqr", L"telexvni", L"tudinhnghia"};
const int kMethodKeyCount = static_cast<int>(std::size(kMethodKeys));

namespace {

const wchar_t* const kSendKeys[] = {L"batch", L"single", L"clipboard"};
const wchar_t* const kOffOn[] = {L"off", L"on"};
const wchar_t* const kEngineKeys[] = {L"hook"};
const wchar_t* const kFixKeys[] = {L"off", L"1", L"2"};

std::wstring lower(std::wstring s) {
    for (wchar_t& c : s) c = static_cast<wchar_t>(std::towlower(c));
    return s;
}

std::wstring trim(const std::wstring& s) {
    const size_t a = s.find_first_not_of(L" \t\r\n");
    return a == std::wstring::npos ? L"" : s.substr(a, s.find_last_not_of(L" \t\r\n") - a + 1);
}

bool wildcard(const wchar_t* p, const wchar_t* s) {
    const wchar_t *star = nullptr, *from = nullptr;
    while (*s) {
        if (*p == L'*') { star = ++p; from = s; }
        else if (*p == L'?' || *p == *s) { ++p; ++s; }
        else if (star) { p = star; s = ++from; }
        else return false;
    }
    while (*p == L'*') ++p;
    return !*p;
}

int indexOf(const std::wstring& value, const wchar_t* const* keys, int count) {
    for (int i = 0; i < count; ++i)
        if (value == keys[i]) return i;
    return -1;
}

// Một mục như "off" hoặc "charset=tcvn3"
bool parseItem(const std::wstring& item, AppRule& r) {
    if (item == L"off") { r.mode = AppMode::Off; return true; }
    if (item == L"on") { r.mode = AppMode::On; return true; }
    size_t eq = item.find(L'=');
    if (eq == std::wstring::npos) return false;
    const std::wstring key = item.substr(0, eq), value = item.substr(eq + 1);
    int* field = nullptr;
    int index = -1;
    if (key == L"charset") { field = &r.charset; index = indexOf(value, kCharsetKeys, kCharsetKeyCount); }
    if (key == L"method") { field = &r.method; index = indexOf(value, kMethodKeys, kMethodKeyCount); }
    if (key == L"macro") { field = &r.macros; index = indexOf(value, kOffOn, 2); }
    if (key == L"send") { field = &r.send; index = indexOf(value, kSendKeys, 3); }
    if (key == L"engine") { field = &r.engine; index = indexOf(value, kEngineKeys, 1); }
    if (key == L"fix") { field = &r.suggestFix; index = indexOf(value, kFixKeys, 3); }
    if (!field || index < 0) return false;
    *field = index;
    return true;
}

}  // namespace

std::wstring AppRules::normalize(const std::wstring& name) {
    const wchar_t* blank = L" \t\r\n\"";
    size_t a = name.find_first_not_of(blank);
    if (a == std::wstring::npos) return {};
    std::wstring s = name.substr(a, name.find_last_not_of(blank) - a + 1);
    s.erase(0, s.find_last_of(L"\\/") + 1);   // npos + 1 == 0
    for (wchar_t& c : s) c = static_cast<wchar_t>(std::towlower(c));
    if (!s.empty() && (s.size() < 4 || s.compare(s.size() - 4, 4, L".exe") != 0)) s += L".exe";
    return s;
}

AppRule AppRules::find(const std::wstring& exe) const {
    auto it = rules_.find(normalize(exe));
    return it == rules_.end() ? AppRule{} : it->second;
}

std::wstring AppRules::key(const std::wstring& exe, const std::wstring& title) {
    std::wstring name = normalize(exe), pattern = trim(title);
    return name.empty() || pattern.empty() ? name : name + L"|" + pattern;
}

std::pair<std::wstring, std::wstring> AppRules::split(const std::wstring& key) {
    const size_t bar = key.find(L'|');
    return bar == std::wstring::npos ? std::make_pair(key, std::wstring()) : std::make_pair(key.substr(0, bar), key.substr(bar + 1));
}

bool AppRules::matches(const std::wstring& patterns, const std::wstring& title) {
    const std::wstring text = lower(title);
    std::wistringstream in(lower(patterns));
    std::wstring one;
    while (std::getline(in, one, L';')) {
        one = trim(one);
        if (!one.empty() && wildcard(one.c_str(), text.c_str())) return true;
    }
    return false;
}

bool AppRules::usesTitles(const std::wstring& exe) const {
    const std::wstring prefix = normalize(exe) + L"|";
    auto it = rules_.lower_bound(prefix);
    return it != rules_.end() && it->first.compare(0, prefix.size(), prefix) == 0;
}

AppRule AppRules::find(const std::wstring& exe, const std::wstring& title) const {
    AppRule r = find(exe);
    const std::wstring prefix = normalize(exe) + L"|";
    for (auto it = rules_.lower_bound(prefix); it != rules_.end() && it->first.compare(0, prefix.size(), prefix) == 0; ++it) {
        if (!matches(it->first.substr(prefix.size()), title)) continue;
        const AppRule& t = it->second;
        if (t.mode != AppMode::Default) r.mode = t.mode;
        for (int AppRule::*f : {&AppRule::charset, &AppRule::method, &AppRule::macros, &AppRule::engine, &AppRule::send, &AppRule::suggestFix})
            if (t.*f >= 0) r.*f = t.*f;
        break;   // mẫu khớp đầu tiên
    }
    return r;
}

void AppRules::setMode(const std::wstring& exe, AppMode m) {
    std::wstring key = normalize(exe);
    if (key.empty()) return;
    rules_[key].mode = m;
    if (rules_[key].empty()) rules_.erase(key);
}

void AppRules::set(const std::wstring& name, const AppRule& rule) {
    const auto [exe, title] = split(name);
    const std::wstring id = key(exe, title);
    if (id.empty()) return;
    if (rule.empty()) rules_.erase(id);
    else rules_[id] = rule;
}

std::wstring AppRules::serialize() const {
    std::wstring out;
    for (const auto& [id, r] : rules_) {
        const auto [name, title] = split(id);
        out += name + (title.empty() ? L"" : L" \"" + title + L"\"") + L" =";
        if (r.mode != AppMode::Default) out += r.mode == AppMode::Off ? L" off" : L" on";
        if (r.charset >= 0) out += std::wstring(L" charset=") + kCharsetKeys[r.charset];
        if (r.method >= 0) out += std::wstring(L" method=") + kMethodKeys[r.method];
        if (r.macros >= 0) out += std::wstring(L" macro=") + kOffOn[r.macros];
        if (r.send >= 0) out += std::wstring(L" send=") + kSendKeys[r.send];
        if (r.suggestFix >= 0) out += std::wstring(L" fix=") + kFixKeys[r.suggestFix];
        if (r.engine >= 0) out += std::wstring(L" engine=") + kEngineKeys[r.engine];
        out += L"\r\n";
    }
    return out;
}

AppRules AppRules::parse(const std::wstring& text, int* badLine) {
    AppRules rules;
    if (badLine) *badLine = 0;
    std::wistringstream in(text);
    std::wstring line;
    for (int number = 1; std::getline(in, line); ++number) {
        if (line.find_first_not_of(L" \t\r") == std::wstring::npos) continue;
        // Mẫu tiêu đề nằm trong ngoặc kép sau tên file, và có thể chứa dấu =
        size_t open = line.find(L" \""), close = std::wstring::npos;
        if (open != std::wstring::npos && open > line.find_first_not_of(L" \t\"") && open < line.find(L'='))
            close = line.find(L'"', open + 2);
        const bool titled = close != std::wstring::npos;
        size_t eq = line.find(L'=', titled ? close : 0);
        std::wstring name = eq == std::wstring::npos ? L""
                            : titled ? key(line.substr(0, open), line.substr(open + 2, close - open - 2)) : normalize(line.substr(0, eq));
        AppRule rule;
        bool ok = !name.empty();
        if (ok) {
            std::wistringstream items(line.substr(eq + 1));
            std::wstring item;
            while (items >> item) ok = parseItem(item, rule) && ok;
        }
        if (ok && !rule.empty()) rules.rules_[name] = rule;
        else if (badLine && !*badLine) *badLine = number;
    }
    return rules;
}
