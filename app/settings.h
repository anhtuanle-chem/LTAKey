// Đọc/ghi cài đặt. settings.ini, macro.txt, apps.txt và keymap.txt nằm cạnh LTAKey.exe.
#pragma once
#include <string>

#include "app_rules.h"

// Mọi mục đều là int để đọc/ghi và nối với giao diện bằng một bảng chung
struct Settings {
    // Điều khiển
    int charset = 0;               // vk::Charset
    int method = 0;                // vk::InputMethod
    int mechanism = 0;             // 0 hook bàn phím, 1 IME
    // Cơ bản
    int modernTone = 0, freeMarking = 1, foreignConsonants = 0, autoCapitalize = 0;
    int clipboardSend = 0;         // gửi chữ qua clipboard
    int standardSend = 1;          // gửi cả cụm phím một lượt
    int spellCheck = 1, autoRestore = 1;
    int spellHint = 1;             // nhắc lỗi chính tả thường gặp khi gõ
    int aiLive = 0;                // gửi câu vừa gõ cho AI soát lỗi mỗi khi ngừng gõ
    int aiStatus = 1;              // hiện ô nhỏ cho biết AI đang soát, không thấy lỗi hay gặp trục trặc
    int aiConsent = 0;             // người dùng đã đồng ý gửi chữ đang gõ tới AI
    int aiTextConsent = 0;         // đã đồng ý gửi đoạn văn cần soát, chỉ hỏi ở bản Store
    int usLayoutOnly = 0;          // tắt khi bàn phím Windows không phải US
    int suggestFix1 = 1, suggestFix2 = 0;
    int macrosEnabled = 1, macrosWhenOff = 1, macroClipboard = 0;
    // Phím tắt
    int hotkey = 0x15A;            // chuyển V/E, mã trong hotkey.h: Alt+Z
    int mechanismKey = 0;          // chuyển Hook/IME
    int restoreKey = 0;            // trả từ về phím gốc, một phím bấm riêng
    int spellKey = 0x347;          // soát chữ đang bôi đen: Ctrl+Alt+G
    int aiKey = 0x341;             // bật/tắt AI soát khi đang gõ: Ctrl+Alt+A
    int fnModifiers = 7;           // bit 0 Ctrl, 1 Shift, 2 Alt, 3 Win
    int fnKeys = 0xFFF;            // bit i: phím F(i+1)
    int f4Charset = 3;
    // Hệ thống
    int startVietnamese = 1, runAsAdmin = 0;
    int autoUpdate = 1;            // mỗi lần mở tự hỏi GitHub có bản mới không
    int showSettingsOnStart = 1;   // chỉ khi người dùng tự mở, không phải khi Windows tự mở
    int sound = 0, notify = 1, popup = 1, popupPosition = 0;
    int englishUi = 0;
    int rememberPerApp = 0, specialCases = 1, gameMode = 0;
    int letterV = 0x3C28C8, letterE = 0xB46420;     // chữ của biểu tượng khay, COLORREF: 0xBBGGRR
    int outlineV = 0xFFFFFF, outlineE = 0xFFFFFF;   // viền chữ, cũng là nền của ô V/E
    int trayOutline = 1;                            // 0: biểu tượng khay chỉ có chữ trơn
    int zoom = 0;                               // chỉ số trong kZooms
    int themeMode = 0;             // 0 theo Windows, 1 sáng, 2 tối
    int accentCustom = 0, accentColor = 0xB85F00;   // 0: màu nhấn của Windows
    // Công cụ chuyển mã
    int toolFrom = 1, toolTo = 0;
};

extern const wchar_t* const kMethods[];
extern const int kMethodCount;
extern const wchar_t* const kCharsets[];
extern const int kCharsetCount;
constexpr int kPopupPositionCount = 5;
constexpr int kZooms[] = {100, 110, 125, 150, 175};   // cỡ cửa sổ, phần trăm


Settings loadSettings();
bool saveSettings(const Settings& s);

std::wstring dataPath(const wchar_t* name);      // file cạnh LTAKey.exe, hoặc trong thư mục dữ liệu của gói MSIX
std::wstring programPath(const wchar_t* name);   // file đi kèm chương trình, luôn cạnh LTAKey.exe
std::wstring readText(const std::wstring& path); // UTF-8, trả về xuống dòng kiểu \r\n
bool writeText(const std::wstring& path, const std::wstring& text);

constexpr wchar_t kStartupArg[] = L"--startup";   // Windows tự mở lúc đăng nhập: chỉ hiện ở khay
bool autostartEnabled();
void upgradeAutostart();                         // bản cũ ghi lệnh không có kStartupArg
bool setAutostart(bool on);
