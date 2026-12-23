// Khung chung cho các cửa sổ: DPI, font, phím Tab, ngôn ngữ, clipboard.
#pragma once
#include <windows.h>
#include <commctrl.h>

#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "chord.h"

void setEnglishUi(bool on);
void setUiZoom(int percent);   // cho các cửa sổ mở sau đó
const wchar_t* T(const wchar_t* vi, const wchar_t* en);   // chọn chuỗi theo ngôn ngữ giao diện

bool getClipboardText(HWND owner, std::wstring& text);
bool setClipboardText(HWND owner, const std::wstring& text, bool hideFromHistory = false);

// Cửa sổ kiểu hộp thoại, không chặn các cửa sổ khác. Tự huỷ (delete) khi đóng.
class Canvas;

class Dialog {
public:
    virtual ~Dialog();
    HWND hwnd() const { return hwnd_; }
    void open(HINSTANCE instance, const wchar_t* title, int width, int height);   // kích thước 96 DPI
    void front();
    static void rethemeAll();              // sau khi đổi nền hoặc màu nhấn
    static bool handleMessage(MSG* msg);   // gọi trong vòng lặp message chính

protected:
    static constexpr UINT kPosted = WM_APP + 20;
    virtual void build() = 0;                      // tạo các ô khi mở
    virtual void command(int id, int code) = 0;
    virtual void notify(NMHDR*) {}
    virtual void drawRow(const DRAWITEMSTRUCT&) const {}   // một dòng của LISTBOX tự vẽ
    virtual void listKey(int) {}                           // phím bấm trong LISTBOX
    virtual void posted(WPARAM, LPARAM) {}                 // kết quả từ luồng khác, gửi bằng kPosted
    virtual void recordingKey(bool) {}                     // bắt đầu, kết thúc chờ bấm phím tắt mới
    virtual void help() {}                                 // bấm F1

    HWND add(const wchar_t* cls, const wchar_t* text, DWORD style, int id, int x, int y, int w, int h,
             DWORD exStyle = 0);
    HWND label(const wchar_t* text, int x, int y, int w, int h = 20);
    HWND button(const wchar_t* text, int id, int x, int y, int w, bool isDefault = false, int h = 28);
    void setPrimary(int id, bool on);   // nút màu nhấn
    HWND check(const wchar_t* text, int id, int x, int y, int w);
    HWND combo(int id, int x, int y, int w, int h = 28);
    void fitCombo(HWND combo, int height);
    void hint(HWND edit, const wchar_t* text);   // chữ mờ khi ô nhập còn trống
    // Lời giải thích hiện khi để chuột trên ô này một lúc
    void tip(HWND control, const wchar_t* text);
    void tip(int id, const wchar_t* text) { tip(item(id), text); }
    HWND toggle(const wchar_t* text, int id, int x, int y, int w, int h);   // cả hàng bấm được, công tắc ở mép phải
    // Các nút chọn một: chữ liền nhau, hoặc ô màu. first: mở đầu một nhóm
    HWND segment(const wchar_t* text, int id, int x, int y, int w, int h, bool first);
    // Ô phím tắt: bấm vào rồi bấm tổ hợp phím mới. single: chỉ nhận một phím riêng như Esc, F8
    HWND keyBox(int id, int x, int y, int w, int h, bool single);
    void setKey(int id, int code);
    int keyOf(int id) const { return keys_.at(id).code; }
    HWND swatch(const wchar_t* text, int id, int x, int y, int w, int h, COLORREF color, bool radio, bool first = false);
    void setSwatch(int id, COLORREF color);
    void drawChosen(Canvas& canvas, const RECT& r) const;   // nền của dòng đang chọn
    HWND navItem(const wchar_t* text, wchar_t icon, int id, int x, int y, int w);
    // Thẻ bo góc gồm nhiều hàng. page: chỉ hiện khi page_ bằng số này, -1 là luôn hiện
    void card(int x, int y, int w, int rows, int rowHeight, int page = -1);
    void emphasize(HWND label) { emphasized_.insert(label); }   // chữ màu nhấn
    void setCardShown(int index, bool on);   // thẻ thứ index theo thứ tự tạo
    int cardCount() const { return static_cast<int>(cards_.size()); }
    HWND item(int id) const { return GetDlgItem(hwnd_, id); }
    bool checked(int id) const { return IsDlgButtonChecked(hwnd_, id) == BST_CHECKED; }
    void setCheck(int id, bool on) { CheckDlgButton(hwnd_, id, on ? BST_CHECKED : BST_UNCHECKED); }
    int selected(int id) const { return static_cast<int>(SendMessageW(item(id), CB_GETCURSEL, 0, 0)); }
    void select(int id, int index) { SendMessageW(item(id), CB_SETCURSEL, index, 0); }
    void addItem(int id, const wchar_t* text) {
        SendMessageW(item(id), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text));
    }
    std::wstring text(int id) const;
    int px(int v) const { return MulDiv(v, static_cast<int>(GetDpiForWindow(hwnd_)) * zoom_, 9600); }
    void warn(const std::wstring& message);
    void close() { DestroyWindow(hwnd_); }

    HWND hwnd_ = nullptr;
    HFONT font_ = nullptr, bold_ = nullptr;
    int page_ = 0;

private:
    struct Card { RECT r; int rows, rowHeight, page; HWND owner; bool hidden = false; };   // owner: ô nhập nằm trong khung
    COLORREF backOf(HWND control) const;
    void paint(HDC dc);
    void drawButton(const NMCUSTOMDRAW& d);
    void record(int id, bool on);
    bool recordKey(int id, UINT msg, UINT vk);
    static LRESULT CALLBACK keyProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    void drawCombo(HWND combo, HDC dc) const;
    void drawItem(const DRAWITEMSTRUCT& d) const;
    void retheme();
    static LRESULT CALLBACK comboProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    static LRESULT CALLBACK listProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    std::vector<Card> cards_;
    HWND tips_ = nullptr;
    std::set<HWND> emphasized_;
    struct KeyBox { int code; bool single, recording; ChordTracker chord; };
    std::map<int, KeyBox> keys_;
    int zoom_ = 100;
    static LRESULT CALLBACK proc(HWND, UINT, WPARAM, LPARAM);
    HWND focus_ = nullptr;
};

// Cửa sổ sửa văn bản nhiều dòng. save trả về câu báo lỗi (rỗng: đã lưu) và có thể đặt
// badLine để đưa con trỏ tới dòng sai.
using SaveText = std::function<std::wstring(const std::wstring& text, int& badLine)>;
void showTextEditor(HINSTANCE instance, const std::wstring& title, const std::wstring& hint,
                    const std::wstring& text, SaveText save);
bool textEditorOpen();
