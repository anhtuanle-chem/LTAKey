#pragma once
#include <windows.h>

#include <functional>
#include <string>

#include "settings.h"

struct SettingsForm {
    Settings settings;
    bool autostart = false;
    std::wstring macros;
    AppRules apps;
};

// Lưu và áp dụng. Trả về chuỗi rỗng nếu thành công, ngược lại là câu báo lỗi.
using SaveSettings = std::function<std::wstring(const SettingsForm&)>;

void showSettingsWindow(HINSTANCE instance, const SettingsForm& form, SaveSettings save);
HWND settingsWindow();   // nullptr nếu đang đóng
