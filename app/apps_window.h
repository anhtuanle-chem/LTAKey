// Bảng cài đặt riêng theo ứng dụng.
#pragma once
#include <windows.h>

#include <functional>
#include <string>
#include <vector>

#include "app_rules.h"

struct AppsActions {
    std::function<std::vector<std::wstring>()> running;             // các ứng dụng đang mở
    std::function<std::wstring(const AppRules&)> save;              // trả về câu báo lỗi
    std::function<void()> editAsText;
};

void showAppsWindow(HINSTANCE instance, const AppRules& rules, AppsActions actions);
bool appsWindowOpen();
