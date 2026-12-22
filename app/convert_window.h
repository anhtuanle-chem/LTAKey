// Công cụ chuyển mã văn bản và clipboard.
#pragma once
#include <windows.h>

#include <functional>
#include <string>

std::wstring convertText(const std::wstring& text, int from, int to);   // chỉ số vk::Charset
void showConvertWindow(HINSTANCE instance, int from, int to, std::function<void(int from, int to)> remember);
