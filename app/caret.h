// Tìm chỗ con trỏ gõ trên màn hình, để đặt ô nhắc ngay cạnh chữ.
#pragma once
#include <windows.h>

#include <atomic>
#include <memory>

struct CaretJob {
    std::atomic<bool> done{false};
    bool found = false;   // chỉ đọc khi done
    RECT rect{};          // toạ độ màn hình
};

// Hỏi ứng dụng khác có thể lâu, nên làm trong luồng riêng, xong thì gửi message tới window. nullptr: không bắt đầu được.
std::shared_ptr<CaretJob> findCaret(HWND window, UINT message);
