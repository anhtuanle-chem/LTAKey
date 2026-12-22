// Màu và nét vẽ kiểu Windows 11, theo nền sáng/tối và màu nhấn của máy.
#pragma once
#include <windows.h>

struct Theme {
    bool dark = false, contrast = false;   // contrast: chế độ tương phản cao, để Windows tự vẽ
    COLORREF back, card, border, line, text, dim, disabled, accent, onAccent;
    COLORREF control, controlHot, controlDown, controlBorder, strong;
};

const Theme& theme();
// mode: 0 theo Windows, 1 sáng, 2 tối. accent: CLR_INVALID là màu nhấn của Windows
void setThemeChoice(int mode, COLORREF accent);
COLORREF systemAccent();             // màu nhấn của Windows trên nền đang dùng
void reloadTheme();                  // đọc lại khi Windows đổi nền hoặc màu nhấn
void themeWindow(HWND hwnd);         // thanh tiêu đề
void themeControl(HWND control);     // thanh cuộn, danh sách, ô nhập
HBRUSH themeBrush(COLORREF color);   // dùng lại, không xoá
// Chữ trên nền trong suốt, outline CLR_INVALID là không viền. Người gọi tự DestroyIcon.
HICON makeLetterIcon(wchar_t letter, COLORREF color, COLORREF outline, int size);

// Vẽ vào bộ nhớ rồi chép ra một lượt để không nháy
class Canvas {
public:
    Canvas(HDC target, const RECT& area, COLORREF back);
    ~Canvas();
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;
    HDC dc() const { return dc_; }
    void round(const RECT& r, float radius, COLORREF fill, COLORREF border, float width = 1);
    void text(const wchar_t* s, RECT r, HFONT font, COLORREF color, UINT format);
private:
    HDC target_, dc_;
    HBITMAP bitmap_;
    HGDIOBJ old_;
    RECT area_;
};
