#include "settings.h"

#include <windows.h>

#include <fstream>
#include <iterator>

const Hotkey kHotkeys[] = {
    {L"Alt+Z", MOD_ALT, 'Z'},
    {L"Ctrl+Shift+Space", MOD_CONTROL | MOD_SHIFT, VK_SPACE},
    {L"Ctrl+Alt+V", MOD_CONTROL | MOD_ALT, 'V'},
    {L"Không dùng", 0, 0},
};
const int kHotkeyCount = static_cast<int>(std::size(kHotkeys));

const wchar_t* const kMethods[] = {
    L"Telex", L"Telex, thêm [ thành ơ, ] thành ư", L"Telex đơn giản (w không thành ư)", L"VNI", L"VIQR"};
const int kMethodCount = static_cast<int>(std::size(kMethods));

namespace {

constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kSection[] = L"VietKey";

std::wstring exePath() {
    wchar_t path[32768];
    DWORD n = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
    return std::wstring(path, n);
}

std::wstring besideExe(const wchar_t* name) {
    std::wstring p = exePath();
    p.erase(p.find_last_of(L'\\') + 1);
    return p + name;
}

std::wstring readText(const std::wstring& path);
bool writeText(const std::wstring& target, const std::wstring& text);

std::wstring autostartCommand() { return L"\"" + exePath() + L"\""; }

}  // namespace

Settings loadSettings() {
    const std::wstring file = besideExe(L"settings.ini");
    Settings s;
    auto get = [&](const wchar_t* key, int fallback) {
        return static_cast<int>(GetPrivateProfileIntW(kSection, key, fallback, file.c_str()));
    };
    s.startVietnamese = get(L"StartVietnamese", s.startVietnamese) != 0;
    s.modernTone = get(L"ModernTone", s.modernTone) != 0;
    s.macrosEnabled = get(L"MacrosEnabled", s.macrosEnabled) != 0;
    s.hotkey = get(L"Hotkey", s.hotkey);
    if (s.hotkey < 0 || s.hotkey >= kHotkeyCount) s.hotkey = 0;
    s.method = get(L"InputMethod", s.method);
    if (s.method < 0 || s.method >= kMethodCount) s.method = 0;
    return s;
}

bool saveSettings(const Settings& s) {
    const std::wstring file = besideExe(L"settings.ini");
    auto put = [&](const wchar_t* key, int value) {
        return WritePrivateProfileStringW(kSection, key, std::to_wstring(value).c_str(),
                                          file.c_str()) != 0;
    };
    return put(L"StartVietnamese", s.startVietnamese) && put(L"ModernTone", s.modernTone) &&
           put(L"MacrosEnabled", s.macrosEnabled) && put(L"Hotkey", s.hotkey) &&
           put(L"InputMethod", s.method);
}

std::wstring macroPath() { return besideExe(L"macro.txt"); }

std::wstring readMacroText() { return readText(macroPath()); }
bool writeMacroText(const std::wstring& text) { return writeText(macroPath(), text); }

AppRules loadAppRules() { return AppRules::parse(readText(besideExe(L"apps.txt"))); }
bool saveAppRules(const AppRules& rules) { return writeText(besideExe(L"apps.txt"), rules.serialize()); }

namespace {

std::wstring readText(const std::wstring& path) {
    std::ifstream in(path, std::ios::binary);
    std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (bytes.rfind("\xEF\xBB\xBF", 0) == 0) bytes.erase(0, 3);
    if (bytes.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, bytes.data(), static_cast<int>(bytes.size()), nullptr, 0);
    std::wstring wide(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, bytes.data(), static_cast<int>(bytes.size()), wide.data(), n);
    std::wstring out;
    for (wchar_t c : wide) {
        if (c == L'\r') continue;
        if (c == L'\n') out += L'\r';
        out += c;
    }
    return out;
}

bool writeText(const std::wstring& target, const std::wstring& text) {
    std::string bytes;
    if (!text.empty()) {
        int len = static_cast<int>(text.size());
        int n = WideCharToMultiByte(CP_UTF8, 0, text.data(), len, nullptr, 0, nullptr, nullptr);
        bytes.resize(n);
        WideCharToMultiByte(CP_UTF8, 0, text.data(), len, bytes.data(), n, nullptr, nullptr);
    }
    // Ghi ra file tạm rồi thay thế, để lỗi giữa chừng không làm mất file cũ
    const std::wstring temp = target + L".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        out.close();
        if (!out) return false;
    }
    return MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}

}  // namespace

bool autostartEnabled() {
    wchar_t value[32768];
    DWORD size = sizeof(value);
    return RegGetValueW(HKEY_CURRENT_USER, kRunKey, L"VietKey", RRF_RT_REG_SZ, nullptr, value,
                        &size) == ERROR_SUCCESS &&
           autostartCommand() == value;
}

bool setAutostart(bool on) {
    if (on) {
        std::wstring cmd = autostartCommand();
        return RegSetKeyValueW(HKEY_CURRENT_USER, kRunKey, L"VietKey", REG_SZ, cmd.c_str(),
                               static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
    }
    LSTATUS r = RegDeleteKeyValueW(HKEY_CURRENT_USER, kRunKey, L"VietKey");
    return r == ERROR_SUCCESS || r == ERROR_FILE_NOT_FOUND;
}
