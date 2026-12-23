// Hỏi GitHub phiên bản mới nhất. Chỉ chạy khi người dùng bấm nút hoặc đã bật tự kiểm tra, không tự tải hay tự cài gì.
#pragma once
#include <windows.h>

enum class UpdateStatus { Found, NoRelease, Failed };

// Hỏi trong một luồng riêng rồi gửi message tới window: wParam là UpdateStatus, lParam là phiên bản (xem version.h).
// Trả về false nếu không bắt đầu được.
bool startUpdateCheck(HWND window, UINT message);
void openReleasesPage();
