#pragma once
#include <windows.h>

#include <functional>
#include <string>

#include "settings.h"

struct SettingsActions {
    // Lưu và áp dụng. Trả về chuỗi rỗng nếu thành công, ngược lại là câu báo lỗi.
    std::function<std::wstring(const Settings&, bool autostart)> save;
    std::function<void()> editMacros, editApps, editKeyMap, openConverter, convertClipboard, checkSpelling, quit;
    std::function<bool()> imeInstalled, imeOutdated;
    std::function<std::wstring(HWND owner, bool install)> setupIme;   // trả về câu báo lỗi
    std::function<void()> checkUpdate, installUpdate;
    std::function<void(bool)> pauseKeys;   // tạm nhả các phím tắt để bấm được phím mới
};

void showSettingsWindow(HINSTANCE instance, const Settings& s, bool autostart, SettingsActions actions);
bool settingsWindowOpen();
void refreshSettingsUpdate();   // vẽ lại theo updateState()
const wchar_t* imeUpdatedText();
