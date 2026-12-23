// Biểu tượng khay và ô V/E hiện lên khi chuyển chế độ.
#pragma once
#include <windows.h>

#include <atomic>
#include <mutex>
#include <string>

class Tray {
public:
    void add(HWND owner, UINT message);
    void remove();
    void update(bool vietnamese, COLORREF letter, COLORREF outline, const std::wstring& tip);
    void notify(const std::wstring& text);
    void forget() { shown_.clear(); }   // Explorer vừa khởi động lại: lần update tới phải đặt lại

private:
    // Explorer có khi trả lời chậm, mà luồng gọi update() còn giữ bàn phím. Nên việc hỏi Explorer làm ở luồng khác.
    static void CALLBACK run(PTP_CALLBACK_INSTANCE, void* self);
    void queue();

    HWND owner_ = nullptr;
    UINT message_ = 0;
    std::wstring shown_;          // trạng thái đã nhờ hiện, để khỏi làm lại khi không có gì đổi
    std::mutex next_, shell_;     // next_: các biến ngay dưới; shell_: từng lượt gọi Explorer một
    HICON nextIcon_ = nullptr;
    std::wstring nextTip_, nextText_;
    HICON icon_ = nullptr;        // giữ shell_
    std::atomic<bool> added_{false};
    bool closed_ = false;         // giữ shell_
};

// position: 0 dưới phải, 1 dưới trái, 2 trên phải, 3 giữa màn hình, 4 cạnh con trỏ chuột
void showModePopup(HINSTANCE instance, bool vietnamese, COLORREF letter, COLORREF back, int position);
// Vài từ, vd. lời nhắc. Có command thì bấm vào ô sẽ gửi WM_COMMAND đó cho owner, và ô hiện lâu hơn.
// Có caret (toạ độ màn hình) thì ô nằm ngay dưới con trỏ gõ thay vì ở position.
void showTextPopup(HINSTANCE instance, const std::wstring& text, COLORREF color, int position,
                   HWND owner = nullptr, UINT command = 0, COLORREF ink = RGB(255, 255, 255), const RECT* caret = nullptr);
void hidePopup();
bool popupAt(POINT screen);   // chỗ này đang có ô bấm được
