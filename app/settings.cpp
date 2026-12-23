#include "settings.h"

#include <windows.h>

#include <fstream>
#include <iterator>

#include "hotkey.h"
#include "store_package.h"

// Thứ tự các bảng dưới đây được lưu trong settings.ini, chỉ thêm vào cuối
const wchar_t* const kMethods[] = {
    L"Telex", L"Telex + [ ] = ơ ư", L"Telex đơn giản", L"VNI", L"VIQR", L"Telex + VNI", L"Tự định nghĩa"};
const int kMethodCount = static_cast<int>(std::size(kMethods));

const wchar_t* const kCharsets[] = {
    L"Unicode", L"TCVN3 (ABC)", L"VNI Windows", L"VIQR", L"UTF-8 Literal",
    L"Unicode tổ hợp", L"Vietnamese CP 1258", L"NCR Decimal", L"NCR Hex", L"VISCII", L"VPS",
    L"BK HCM 2", L"BK HCM 1", L"Vietware X", L"Vietware F", L"Unicode C String", L"X UTF-8"};
const int kCharsetCount = static_cast<int>(std::size(kCharsets));

namespace {

constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kSection[] = L"LTAKey";

struct Field { const wchar_t* key; int Settings::*member; int max; };

const Field kFields[] = {
    {L"Charset", &Settings::charset, kCharsetCount - 1},
    {L"InputMethod", &Settings::method, kMethodCount - 1},
    {L"Mechanism", &Settings::mechanism, 1},
    {L"ModernTone", &Settings::modernTone, 1},
    {L"FreeMarking", &Settings::freeMarking, 1},
    {L"ForeignConsonants", &Settings::foreignConsonants, 1},
    {L"AutoCapitalize", &Settings::autoCapitalize, 1},
    {L"ClipboardSend", &Settings::clipboardSend, 1},
    {L"StandardSend", &Settings::standardSend, 1},
    {L"SpellCheck", &Settings::spellCheck, 1},
    {L"AutoRestore", &Settings::autoRestore, 1},
    {L"SpellHint", &Settings::spellHint, 1},
    {L"AiLive", &Settings::aiLive, 1},
    {L"AiStatus", &Settings::aiStatus, 1},
    {L"AiConsent", &Settings::aiConsent, 1},
    {L"AiTextConsent", &Settings::aiTextConsent, 1},
    {L"UsLayoutOnly", &Settings::usLayoutOnly, 1},
    {L"SuggestFix1", &Settings::suggestFix1, 1},
    {L"SuggestFix2", &Settings::suggestFix2, 1},
    {L"MacrosEnabled", &Settings::macrosEnabled, 1},
    {L"MacrosWhenOff", &Settings::macrosWhenOff, 1},
    {L"MacroClipboard", &Settings::macroClipboard, 1},
    {L"HotkeyCode", &Settings::hotkey, 0xFFF},
    {L"MechanismCode", &Settings::mechanismKey, 0xFFF},
    {L"RestoreCode", &Settings::restoreKey, 0xFFF},
    {L"SpellCode", &Settings::spellKey, 0xFFF},
    {L"AiCode", &Settings::aiKey, 0xFFF},
    {L"FnModifiers", &Settings::fnModifiers, 15},
    {L"FnKeys", &Settings::fnKeys, 0xFFF},
    {L"F4Charset", &Settings::f4Charset, kCharsetCount - 1},
    {L"StartVietnamese", &Settings::startVietnamese, 1},
    {L"RunAsAdmin", &Settings::runAsAdmin, 1},
    {L"AutoUpdate", &Settings::autoUpdate, 1},
    {L"ShowSettingsOnStart", &Settings::showSettingsOnStart, 1},
    {L"Sound", &Settings::sound, 1},
    {L"Notify", &Settings::notify, 1},
    {L"Popup", &Settings::popup, 1},
    {L"PopupPosition", &Settings::popupPosition, kPopupPositionCount - 1},
    {L"EnglishUi", &Settings::englishUi, 1},
    {L"RememberPerApp", &Settings::rememberPerApp, 1},
    {L"SpecialCases", &Settings::specialCases, 1},
    {L"GameMode", &Settings::gameMode, 1},
    {L"Zoom", &Settings::zoom, static_cast<int>(std::size(kZooms)) - 1},
    {L"LetterV", &Settings::letterV, 0xFFFFFF},
    {L"LetterE", &Settings::letterE, 0xFFFFFF},
    {L"OutlineV", &Settings::outlineV, 0xFFFFFF},
    {L"OutlineE", &Settings::outlineE, 0xFFFFFF},
    {L"TrayOutline", &Settings::trayOutline, 1},
    {L"ThemeMode", &Settings::themeMode, 2},
    {L"AccentCustom", &Settings::accentCustom, 1},
    {L"AccentColor", &Settings::accentColor, 0xFFFFFF},
    {L"ToolFrom", &Settings::toolFrom, kCharsetCount - 1},
    {L"ToolTo", &Settings::toolTo, kCharsetCount - 1},
};

// Tới bản 1.2 phím tắt được lưu bằng số thứ tự trong một danh sách có sẵn
constexpr UINT kC = MOD_CONTROL, kS = MOD_SHIFT, kA = MOD_ALT;
constexpr int kOldHotkeys[] = {packHotkey(kA, 'Z'), packHotkey(kC | kS, VK_SPACE), packHotkey(kC | kA, 'V'), 0,
                               packHotkey(kC | kS, 0), packHotkey(kC, VK_OEM_3)};
constexpr int kOldMechanismKeys[] = {0, packHotkey(kC | kA, 'M'), packHotkey(kC | kS | kA, 'M')};
constexpr int kOldRestoreKeys[] = {0, VK_ESCAPE, VK_PAUSE};

std::wstring exePath() {
    wchar_t path[32768];
    DWORD n = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
    return std::wstring(path, n);
}

std::wstring oldAutostartCommand() { return L"\"" + exePath() + L"\""; }
std::wstring autostartCommand() { return oldAutostartCommand() + L" " + kStartupArg; }

std::wstring readAutostart() {
    wchar_t value[32768];
    DWORD size = sizeof(value);
    return RegGetValueW(HKEY_CURRENT_USER, kRunKey, L"LTAKey", RRF_RT_REG_SZ, nullptr, value, &size) == ERROR_SUCCESS
               ? value : L"";
}

}  // namespace

std::wstring dataPath(const wchar_t* name) {
    return packaged() ? packageData() + name : programPath(name);
}

std::wstring programPath(const wchar_t* name) {
    std::wstring p = exePath();
    p.erase(p.find_last_of(L'\\') + 1);
    return p + name;
}

Settings loadSettings() {
    const std::wstring file = dataPath(L"settings.ini");
    Settings s;
    for (const Field& f : kFields) {
        int v = static_cast<int>(GetPrivateProfileIntW(kSection, f.key, s.*f.member, file.c_str()));
        if (v >= 0 && v <= f.max) s.*f.member = v;
    }
    auto readKey = [&](const wchar_t* key, const wchar_t* oldKey, const int* old, UINT count, bool single, int& code) {
        if (static_cast<int>(GetPrivateProfileIntW(kSection, key, -1, file.c_str())) < 0) {
            const UINT i = GetPrivateProfileIntW(kSection, oldKey, -1, file.c_str());
            if (i < count) code = old[i];
        } else if (code && !hotkeyAllowed(code, single)) {
            code = 0;
        }
    };
    readKey(L"HotkeyCode", L"Hotkey", kOldHotkeys, static_cast<UINT>(std::size(kOldHotkeys)), false, s.hotkey);
    readKey(L"MechanismCode", L"MechanismKey", kOldMechanismKeys, static_cast<UINT>(std::size(kOldMechanismKeys)), false, s.mechanismKey);
    readKey(L"RestoreCode", L"RestoreKey", kOldRestoreKeys, static_cast<UINT>(std::size(kOldRestoreKeys)), true, s.restoreKey);
    // Bản cũ có ô nền. Chữ đen hoặc trắng trên nền màu thì nay lấy màu nền làm màu chữ.
    auto readIcon = [&](const wchar_t* key, const wchar_t* oldBack, const wchar_t* oldInk, int& letter, int& outline) {
        auto get = [&](const wchar_t* k) { return static_cast<int>(GetPrivateProfileIntW(kSection, k, -1, file.c_str())); };
        const int back = get(oldBack), ink = get(oldInk);
        if (get(key) >= 0 || back < 0 || back > 0xFFFFFF) return;
        const bool plain = ink <= 0 || ink >= 0xFFFFFF;
        letter = plain ? back : ink;
        outline = plain ? (ink == 0 ? 0 : 0xFFFFFF) : back;
    };
    if (s.aiLive) s.aiConsent = 1;   // bản cũ chỉ bật được sau khi đã hỏi
    readIcon(L"LetterV", L"ColorV", L"InkV", s.letterV, s.outlineV);
    readIcon(L"LetterE", L"ColorE", L"InkE", s.letterE, s.outlineE);
    return s;
}

bool saveSettings(const Settings& s) {
    const std::wstring file = dataPath(L"settings.ini");
    bool ok = true;
    for (const Field& f : kFields)
        ok = WritePrivateProfileStringW(kSection, f.key, std::to_wstring(s.*f.member).c_str(), file.c_str()) && ok;
    return ok;
}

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

bool autostartEnabled() {
    if (packaged()) return packageAutostart();
    const std::wstring value = readAutostart();
    return value == autostartCommand() || value == oldAutostartCommand();
}

void upgradeAutostart() {
    if (packaged()) return;
    if (readAutostart() == oldAutostartCommand()) setAutostart(true);
}

bool setAutostart(bool on) {
    if (packaged()) return setPackageAutostart(on);
    if (on) {
        std::wstring cmd = autostartCommand();
        return RegSetKeyValueW(HKEY_CURRENT_USER, kRunKey, L"LTAKey", REG_SZ, cmd.c_str(),
                               static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
    }
    LSTATUS r = RegDeleteKeyValueW(HKEY_CURRENT_USER, kRunKey, L"LTAKey");
    return r == ERROR_SUCCESS || r == ERROR_FILE_NOT_FOUND;
}
