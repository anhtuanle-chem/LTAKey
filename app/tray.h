// Biểu tượng khay và ô V/E hiện lên khi chuyển chế độ.
#pragma once
#include <windows.h>

#include <string>

HICON makeLetterIcon(wchar_t letter, COLORREF color, int size);   // người gọi tự DestroyIcon

class Tray {
public:
    void add(HWND owner, UINT message);
    void remove();
    void update(bool vietnamese, COLORREF color, const std::wstring& tip);
    void notify(const std::wstring& text);

private:
    HWND owner_ = nullptr;
    UINT message_ = 0;
    HICON icon_ = nullptr;
    bool added_ = false;
};

// position: 0 dưới phải, 1 dưới trái, 2 trên phải, 3 giữa màn hình, 4 cạnh con trỏ chuột
void showModePopup(HINSTANCE instance, bool vietnamese, COLORREF color, int position);
void showTextPopup(HINSTANCE instance, const std::wstring& text, COLORREF color, int position);   // vài từ, vd. lời nhắc
