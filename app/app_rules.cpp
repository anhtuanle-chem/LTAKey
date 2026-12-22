#include "app_rules.h"

#include <cwctype>
#include <sstream>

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

AppMode AppRules::mode(const std::wstring& exe) const {
    auto it = rules_.find(normalize(exe));
    return it == rules_.end() ? AppMode::Default : it->second;
}

void AppRules::set(const std::wstring& exe, AppMode m) {
    std::wstring key = normalize(exe);
    if (key.empty()) return;
    if (m == AppMode::Default) rules_.erase(key);
    else rules_[key] = m;
}

std::wstring AppRules::list(AppMode m) const {
    std::wstring out;
    for (const auto& [name, mode] : rules_)
        if (mode == m) out += name + L"\r\n";
    return out;
}

std::wstring AppRules::addList(const std::wstring& text, AppMode m) {
    std::wistringstream in(text);
    std::wstring line;
    while (std::getline(in, line)) {
        AppMode old = mode(line);
        if (old != AppMode::Default && old != m) return normalize(line);
        set(line, m);
    }
    return {};
}

std::wstring AppRules::serialize() const {
    std::wstring out;
    for (const auto& [name, mode] : rules_)
        out += name + (mode == AppMode::Off ? L"=off\r\n" : L"=on\r\n");
    return out;
}

AppRules AppRules::parse(const std::wstring& text) {
    AppRules r;
    std::wistringstream in(text);
    std::wstring line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        size_t eq = line.rfind(L'=');
        if (eq == std::wstring::npos) continue;
        std::wstring value = line.substr(eq + 1);
        if (value == L"off") r.set(line.substr(0, eq), AppMode::Off);
        else if (value == L"on") r.set(line.substr(0, eq), AppMode::On);
    }
    return r;
}
