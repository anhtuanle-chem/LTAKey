#pragma once
#include <windows.h>

#include <functional>
#include <string>

#include "settings.h"

struct SettingsActions {
    // Lưu và áp dụng. Trả về chuỗi rỗng nếu thành công, ngược lại là câu báo lỗi.
    std::function<std::wstring(const Settings&, bool autostart)> save;
    std::function<void()> editMacros, editApps, editKeyMap, openConverter, quit;
};

void showSettingsWindow(HINSTANCE instance, const Settings& s, bool autostart, SettingsActions actions);
bool settingsWindowOpen();
