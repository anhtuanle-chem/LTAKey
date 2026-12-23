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
    std::function<void()> aiChanged;       // vừa lưu hãng, key hoặc model khác
    std::function<std::wstring()> aiRecent; // một dòng về các lần soát gần đây, rỗng nếu chưa có
};

constexpr int kAiPage = 2;
void showSettingsWindow(HINSTANCE instance, const Settings& s, bool autostart, SettingsActions actions, int page = -1);   // -1: trang đầu, hoặc trang đang xem
bool askAiConsent(HWND owner, int provider);   // hỏi trước khi bắt đầu gửi chữ đang gõ tới AI
bool askAiTextConsent(HWND owner, int provider);   // hỏi trước lần đầu gửi một đoạn văn tới AI
bool settingsWindowOpen();
void refreshSettingsUpdate();   // vẽ lại theo updateState()
const wchar_t* imeUpdatedText();
