// Khung chung cho các cửa sổ: DPI, font, phím Tab, ngôn ngữ, clipboard.
#pragma once
#include <windows.h>

#include <functional>
#include <string>

void setEnglishUi(bool on);
const wchar_t* T(const wchar_t* vi, const wchar_t* en);   // chọn chuỗi theo ngôn ngữ giao diện

bool getClipboardText(HWND owner, std::wstring& text);
bool setClipboardText(HWND owner, const std::wstring& text, bool hideFromHistory = false);

// Cửa sổ kiểu hộp thoại, không chặn các cửa sổ khác. Tự huỷ (delete) khi đóng.
class Dialog {
public:
    virtual ~Dialog();
    HWND hwnd() const { return hwnd_; }
    void open(HINSTANCE instance, const wchar_t* title, int width, int height);   // kích thước 96 DPI
    void front();
    static bool handleMessage(MSG* msg);   // gọi trong vòng lặp message chính

protected:
    virtual void build() = 0;                      // tạo các ô khi mở
    virtual void command(int id, int code) = 0;
    virtual void notify(NMHDR*) {}

    HWND add(const wchar_t* cls, const wchar_t* text, DWORD style, int id, int x, int y, int w, int h,
             DWORD exStyle = 0);
    HWND label(const wchar_t* text, int x, int y, int w, int h = 20);
    HWND button(const wchar_t* text, int id, int x, int y, int w, bool isDefault = false);
    HWND check(const wchar_t* text, int id, int x, int y, int w);
    HWND combo(int id, int x, int y, int w);
    HWND item(int id) const { return GetDlgItem(hwnd_, id); }
    bool checked(int id) const { return IsDlgButtonChecked(hwnd_, id) == BST_CHECKED; }
    void setCheck(int id, bool on) { CheckDlgButton(hwnd_, id, on ? BST_CHECKED : BST_UNCHECKED); }
    int selected(int id) const { return static_cast<int>(SendMessageW(item(id), CB_GETCURSEL, 0, 0)); }
    void select(int id, int index) { SendMessageW(item(id), CB_SETCURSEL, index, 0); }
    void addItem(int id, const wchar_t* text) {
        SendMessageW(item(id), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text));
    }
    std::wstring text(int id) const;
    int px(int v) const { return MulDiv(v, static_cast<int>(GetDpiForWindow(hwnd_)), 96); }
    void warn(const std::wstring& message);
    void close() { DestroyWindow(hwnd_); }

    HWND hwnd_ = nullptr;
    HFONT font_ = nullptr, bold_ = nullptr;

private:
    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
    HWND focus_ = nullptr;
};

// Cửa sổ sửa văn bản nhiều dòng. save trả về câu báo lỗi (rỗng: đã lưu) và có thể đặt
// badLine để đưa con trỏ tới dòng sai.
using SaveText = std::function<std::wstring(const std::wstring& text, int& badLine)>;
void showTextEditor(HINSTANCE instance, const std::wstring& title, const std::wstring& hint,
                    const std::wstring& text, SaveText save);
bool textEditorOpen();
