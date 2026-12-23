// Hỏi GitHub phiên bản mới nhất, và cài bản mới khi người dùng bấm Cập nhật.
#pragma once
#include <windows.h>

#include <cstdint>
#include <string>

struct UpdateState {
    enum Kind { Unknown, Checking, NoRelease, Latest, Available, Downloading, Installing, CheckFailed, DownloadFailed, Rejected };
    Kind kind = Unknown;
    std::uint32_t version = 0;   // bản mới, xem version.h. 0: chưa thấy bản nào mới hơn
};

// Các hàm này chỉ gọi từ luồng giao diện. Kết quả về bằng message, cửa sổ nhận chuyển lParam cho takeUpdateReply().
const UpdateState& updateState();
void checkForUpdate(HWND window, UINT message);
// Tải trình cài đặt, kiểm tra mã SHA-256 và người ký, rồi chạy. Installing: trình cài đặt đã chạy, LTAKey nên thoát.
void installUpdate(HWND window, UINT message);
void takeUpdateReply(LPARAM reply);
bool canInstallUpdate();   // false: bản portable, hoặc bản phát hành không có trình cài đặt. Khi đó mở trang tải về
void openReleasesPage();
void openProjectPage(const std::wstring& path);   // trang của LTAKey trên GitHub, path nối sau tên kho
