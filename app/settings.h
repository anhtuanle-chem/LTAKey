// Đọc/ghi cài đặt. settings.ini, macro.txt và apps.txt nằm cạnh VietKey.exe.
#pragma once
#include <string>

#include "app_rules.h"

struct Settings {
    bool startVietnamese = true;   // bật tiếng Việt khi mở VietKey
    bool modernTone = false;       // hoà, thuỷ thay cho hòa, thủy
    bool macrosEnabled = true;
    int hotkey = 0;                // chỉ số trong kHotkeys
    int method = 0;                // chỉ số trong kMethods, trùng vk::InputMethod
};

struct Hotkey { const wchar_t* name; unsigned modifiers; unsigned key; };
extern const Hotkey kHotkeys[];
extern const int kHotkeyCount;     // mục cuối là "Không dùng" (key == 0)

extern const wchar_t* const kMethods[];
extern const int kMethodCount;

Settings loadSettings();
bool saveSettings(const Settings& s);

std::wstring macroPath();
std::wstring readMacroText();                    // xuống dòng kiểu \r\n
bool writeMacroText(const std::wstring& text);   // lưu UTF-8

AppRules loadAppRules();
bool saveAppRules(const AppRules& rules);

bool autostartEnabled();
bool setAutostart(bool on);
