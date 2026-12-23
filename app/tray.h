// Biểu tượng khay và ô V/E hiện lên khi chuyển chế độ.
#pragma once
#include <windows.h>

#include <string>

class Tray {
public:
    void add(HWND owner, UINT message);
    void remove();
    void update(bool vietnamese, COLORREF letter, COLORREF outline, const std::wstring& tip);
    void notify(const std::wstring& text);

private:
    HWND owner_ = nullptr;
    UINT message_ = 0;
    HICON icon_ = nullptr;
    bool added_ = false;
};

// position: 0 dưới phải, 1 dưới trái, 2 trên phải, 3 giữa màn hình, 4 cạnh con trỏ chuột
void showModePopup(HINSTANCE instance, bool vietnamese, COLORREF letter, COLORREF back, int position);
// Vài từ, vd. lời nhắc. Có command thì bấm vào ô sẽ gửi WM_COMMAND đó cho owner, và ô hiện lâu hơn.
// Có caret (toạ độ màn hình) thì ô nằm ngay dưới con trỏ gõ thay vì ở position.
void showTextPopup(HINSTANCE instance, const std::wstring& text, COLORREF color, int position,
                   HWND owner = nullptr, UINT command = 0, COLORREF ink = RGB(255, 255, 255), const RECT* caret = nullptr);
void hidePopup();
bool popupAt(POINT screen);   // chỗ này đang có ô bấm được
