// Kiểm tra chính tả bằng Claude, dùng API key của người dùng. Chỉ gửi văn bản khi được gọi.
#pragma once
#include <windows.h>

#include <atomic>
#include <memory>
#include <string>

#include "ai_spelling.h"

struct AiConfig {
    std::wstring key;     // lưu trong ai.ini, đã mã hoá theo tài khoản Windows
    std::wstring model;
};

struct AiModel { const wchar_t *id, *vi, *en; };
extern const AiModel kAiModels[];
extern const int kAiModelCount;
constexpr size_t kAiTextLimit = 20000;   // số chữ cái tối đa một lần gửi

AiConfig loadAiConfig();
bool saveAiConfig(const AiConfig& c);
bool aiKeyLooksValid(const std::wstring& key);

struct AiJob {
    std::atomic<bool> done{false};
    vk::AiReply reply;   // chỉ đọc khi done
};
// Làm trong luồng riêng, xong thì gửi message tới window. Bỏ con trỏ là bỏ kết quả. nullptr: không bắt đầu được.
std::shared_ptr<AiJob> startAiSpelling(HWND window, UINT message, const AiConfig& c, const std::u16string& text, bool modernTone);
std::shared_ptr<AiJob> startAiKeyTest(HWND window, UINT message, const AiConfig& c);   // không tốn token
std::wstring aiErrorText(const vk::AiReply& reply);

void showAiSettings();   // cửa sổ nhập API key và chọn model, xem ai_window.cpp
