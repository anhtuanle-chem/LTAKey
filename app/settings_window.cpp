#include "settings_window.h"

#include <commdlg.h>
#include <shellapi.h>

#include <utility>
#include <vector>

#include "hotkey.h"
#include "theme.h"
#include "tray.h"
#include "ui.h"
#include "update_check.h"
#include "version.h"

// CMake đưa số phiên bản vào
#ifndef LTAKEY_VERSION
#define LTAKEY_VERSION ""
#endif
#define LTAKEY_WIDE2(s) L##s
#define LTAKEY_WIDE(s) LTAKEY_WIDE2(s)

namespace {

enum Id {
    kCharset = 100, kMethod, kEditKeyMap, kEditMacros, kEditApps, kConverter, kDefaults, kQuit,
    kAutostart, kHotkey, kRestoreKey, kF4Charset, kPopupPosition, kLetterV, kOutlineV, kLetterE, kOutlineE,
    kToneStyle, kSpelling, kMechanism, kMechanismKey, kInstallIme, kUninstallIme, kUpdateIme,
    kZoom, kLicense, kFolder, kCheckUpdate,
    kModifier = 200,   // 4 ô Ctrl Shift Alt Win
    kFn = 210,         // 12 ô F1..F12
    kNavItem = 230,    // các mục bên trái
    kThemeMode = 240,  // 3 nút: theo Windows, sáng, tối
    kAccent = 250,     // các ô màu nhấn
    kCheck = 300       // các công tắc trong kChecks
};

enum Page { kTyping, kKeys, kApps, kLook, kSystem, kTools, kAbout, kPages };

// Màu nhấn có sẵn. Ô đầu là màu của Windows, ô cuối do người dùng tự chọn.
struct Accent { const wchar_t *vi, *en; COLORREF color; };
const Accent kAccents[] = {
    {L"theo Windows", L"from Windows", 0},
    {L"xanh dương", L"blue", RGB(0x00, 0x5F, 0xB8)},
    {L"xanh ngọc", L"teal", RGB(0x03, 0x83, 0x87)},
    {L"xanh lá", L"green", RGB(0x10, 0x7C, 0x10)},
    {L"cam", L"orange", RGB(0xCA, 0x50, 0x10)},
    {L"đỏ", L"red", RGB(0xC4, 0x2B, 0x1C)},
    {L"hồng", L"pink", RGB(0xBF, 0x00, 0x77)},
    {L"tím", L"purple", RGB(0x74, 0x4D, 0xA9)},
    {L"tự chọn...", L"custom...", 0},
};
constexpr int kAccentCount = static_cast<int>(std::size(kAccents)), kOwnAccent = kAccentCount - 1;

struct CheckItem { const wchar_t *vi, *en; int Settings::*member; };

const CheckItem kChecks[] = {
    {L"Đặt dấu tự do", L"Free tone marking", &Settings::freeMarking},
    {L"Cho phép f j w z làm phụ âm", L"Allow f j w z as consonants", &Settings::foreignConsonants},
    {L"Tự viết hoa sau Enter . ! ?", L"Auto-capitalize after Enter . ! ?", &Settings::autoCapitalize},
    {L"Kiểm tra chính tả", L"Spell check", &Settings::spellCheck},
    {L"Tự khôi phục phím với từ sai", L"Restore keys for invalid words", &Settings::autoRestore},
    {L"Nhắc lỗi chính tả khi gõ", L"Warn about misspellings while typing", &Settings::spellHint},
    {L"Nhớ chế độ V/E theo ứng dụng", L"Remember V/E per app", &Settings::rememberPerApp},
    {L"Dùng cài đặt riêng theo ứng dụng", L"Use per-app settings", &Settings::specialCases},
    {L"Chế độ game (nghỉ khi toàn màn hình)", L"Game mode (pause in full screen)", &Settings::gameMode},
    {L"Tắt khi bàn phím không phải US", L"Off when layout is not US", &Settings::usLayoutOnly},
    {L"Gửi cả cụm phím một lượt", L"Send keys in one batch", &Settings::standardSend},
    {L"Gửi chữ qua clipboard", L"Send text via clipboard", &Settings::clipboardSend},
    {L"Sửa lỗi gợi ý, cách 1 (ký tự đệm)", L"Autocomplete fix 1 (filler)", &Settings::suggestFix1},
    {L"Sửa lỗi gợi ý, cách 2 (bôi đen)", L"Autocomplete fix 2 (select)", &Settings::suggestFix2},
    {L"Bật tiếng Việt khi mở LTAKey", L"Start in Vietnamese mode", &Settings::startVietnamese},
    {L"Hiện cửa sổ này khi mở LTAKey", L"Show this window when opened", &Settings::showSettingsOnStart},
    {L"Chạy với quyền admin", L"Run as administrator", &Settings::runAsAdmin},
    {L"Giao diện tiếng Anh", L"English interface", &Settings::englishUi},
    {L"Hiện thông báo", L"Show notifications", &Settings::notify},
    {L"Hiện V/E khi chuyển", L"Show V/E popup", &Settings::popup},
    {L"Âm thanh khi chuyển chế độ", L"Sound when switching mode", &Settings::sound},
    {L"Cho phép gõ tắt", L"Enable macros", &Settings::macrosEnabled},
    {L"Vẫn gõ tắt khi tắt tiếng Việt", L"Macros also when Vietnamese is off", &Settings::macrosWhenOff},
    {L"Dùng clipboard khi gõ tắt", L"Use clipboard for macros", &Settings::macroClipboard},
    {L"Viền quanh chữ", L"Outline around the letter", &Settings::trayOutline},
};

const wchar_t* fnName(int i) {
    switch (i) {
        case 0: return T(L"F1  Bật tiếng Việt", L"F1  Vietnamese on");
        case 1: return T(L"F2  Tắt tiếng Việt", L"F2  Vietnamese off");
        case 2: return T(L"F3  Bảng mã Unicode", L"F3  Unicode charset");
        case 3: return T(L"F4  Đổi bảng mã sang", L"F4  Switch charset to");
        case 4: return T(L"F5  Cài đặt", L"F5  Settings");
        case 5: return T(L"F6  Công cụ chuyển mã", L"F6  Converter");
        case 6: return T(L"F7  Chuyển mã clipboard", L"F7  Convert clipboard");
        case 7: return T(L"F8  Bảng gõ tắt", L"F8  Macro table");
        case 8: return T(L"F9  Bật/tắt gõ tắt", L"F9  Toggle macros");
        case 9: return T(L"F10  Bật/tắt gửi một lượt", L"F10  Toggle batch sending");
        case 10: return T(L"F11  Bật/tắt cài đặt riêng", L"F11  Toggle per-app settings");
        default: return T(L"F12  Khởi động lại bộ gõ", L"F12  Reset LTAKey");
    }
}

}  // namespace

const wchar_t* imeUpdatedText() {
    return T(L"Đã cập nhật IME. Ứng dụng đang mở sẽ dùng bản mới sau khi bạn mở lại.",
             L"The IME is updated. Apps that are already open use it after a restart.");
}

namespace {

class SettingsWindow : public Dialog {
public:
    SettingsWindow(const Settings& s, bool autostart, SettingsActions a)
        : settings_(s), before_(s), autostart_(autostart), actions_(std::move(a)) { current = this; }
    ~SettingsWindow() override {
        current = nullptr;
        for (HICON icon : trayIcons_) if (icon) DestroyIcon(icon);
        if (!saved_) preview(before_);   // chưa lưu thì trả lại màu cũ
    }
    static SettingsWindow* current;

private:
    static constexpr int kLeft = 156, kWidth = 440, kRow = 32, kPad = 12;   // cột nội dung, một hàng trong thẻ
    static constexpr int kInner = kWidth - 2 * kPad, kEnd = kLeft + kWidth - kPad;

    HWND on(Page p, HWND control) {
        pages_[p].push_back(control);
        return control;
    }
    // Các hàm dưới xếp từ trên xuống, y_ là vị trí hàng kế tiếp
    void begin(Page p) { build_ = p; y_ = 8; }
    void heading(const wchar_t* text) {
        HWND h = on(build_, add(L"STATIC", text, SS_NOPREFIX | SS_CENTERIMAGE, -1, kLeft + 2, y_, kWidth, 26));
        SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(bold_), FALSE);
        y_ += 26;
    }
    void group(int rows) { card(kLeft, y_, kWidth, rows, kRow, build_); }
    void name(const wchar_t* text, int width) {
        on(build_, add(L"STATIC", text, SS_NOPREFIX | SS_CENTERIMAGE | SS_ENDELLIPSIS, -1, kLeft + kPad, y_ + 2, width, kRow - 4));
    }
    void pick(const wchar_t* text, int id, int width) {
        name(text, kInner - width - 8);
        on(build_, combo(id, kEnd - width, y_ + 3, width, 26));
        y_ += kRow;
    }
    void keyRow(const wchar_t* text, int id, bool single) {
        name(text, kInner - 198);
        on(build_, keyBox(id, kEnd - 190, y_ + 3, 190, 26, single));
        y_ += kRow;
    }
    void recordingKey(bool on) override { actions_.pauseKeys(on); }
    void act(const wchar_t* text, const wchar_t* verb, int id, int width = 96) {
        name(text, kInner - width - 8);
        on(build_, button(verb, id, kEnd - width, y_ + 3, width, false, 26));
        y_ += kRow;
    }
    void flag(int Settings::*member, int width = kInner) {   // width nhỏ hơn: chừa chỗ cho ô khác ở bên phải tên
        for (int i = 0; i < static_cast<int>(std::size(kChecks)); ++i)
            if (kChecks[i].member == member)
                on(build_, toggle(T(kChecks[i].vi, kChecks[i].en), kCheck + i, kEnd - width, y_ + 2, width, kRow - 4));
        y_ += kRow;
    }
    void gap() { y_ += 8; }

    void build() override {
        struct { const wchar_t *vi, *en; wchar_t icon; } const nav[kPages] = {
            {L"Gõ phím", L"Typing", 0xE765}, {L"Phím tắt", L"Shortcuts", 0xE945}, {L"Ứng dụng", L"Apps", 0xE71D},
            {L"Giao diện", L"Appearance", 0xE790},
            {L"Hệ thống", L"System", 0xE713}, {L"Công cụ", L"Tools", 0xE90F}, {L"Thông tin", L"About", 0xE946}};
        for (int i = 0; i < kPages; ++i) {
            HWND h = navItem(T(nav[i].vi, nav[i].en), nav[i].icon, kNavItem + i, 8, 8 + i * 38, 136);
            if (!i) SetWindowLongPtrW(h, GWL_STYLE, GetWindowLongPtrW(h, GWL_STYLE) | WS_GROUP | WS_TABSTOP);
        }

        buildTyping();
        buildKeys();
        buildApps();
        buildLook();
        buildSystem();
        buildTools();
        buildAbout();

        // Chỉ hiện khi IME đang cài là bản cũ
        button(T(L"Cập nhật IME", L"Update IME"), kUpdateIme, 8, 350, 136, true);
        button(T(L"Thoát LTAKey", L"Quit LTAKey"), kQuit, 8, 388, 136);
        button(T(L"Mặc định", L"Defaults"), kDefaults, kLeft, 388, 92);
        button(T(L"Lưu", L"Save"), IDOK, kLeft + kWidth - 192, 388, 92, true);
        button(T(L"Huỷ", L"Cancel"), IDCANCEL, kLeft + kWidth - 92, 388, 92);
        showIme();
        load();
        showPage(0);
    }

    void buildTyping() {
        begin(kTyping);
        group(4);
        pick(T(L"Bảng mã", L"Charset"), kCharset, 250);
        on(kTyping, button(T(L"Sửa phím", L"Edit keys"), kEditKeyMap, kEnd - 250 - 88, y_ + 3, 80, false, 26));
        pick(T(L"Kiểu gõ", L"Input method"), kMethod, 250);
        pick(T(L"Cơ chế", L"Mechanism"), kMechanism, 250);
        pick(T(L"Đặt dấu", L"Tones"), kToneStyle, 250);
        addItem(kMechanism, T(L"Hook bàn phím (không cần cài)", L"Keyboard hook (no installation)"));
        addItem(kMechanism, T(L"IME của Windows (cần cài một lần)", L"Windows IME (installed once)"));
        addItem(kToneStyle, T(L"Kiểu cũ (hòa, thủy)", L"Old style (hòa, thủy)"));
        addItem(kToneStyle, T(L"Kiểu mới (hoà, thuỷ)", L"New style (hoà, thuỷ)"));
        for (int i = 0; i < kCharsetCount; ++i) addItem(kCharset, kCharsets[i]);
        for (int i = 0; i < kMethodCount; ++i) addItem(kMethod, kMethods[i]);
        gap();
        group(6);
        for (auto m : {&Settings::spellCheck, &Settings::autoRestore, &Settings::spellHint, &Settings::freeMarking,
                       &Settings::autoCapitalize, &Settings::foreignConsonants})
            flag(m);
    }

    void buildKeys() {
        begin(kKeys);
        group(3);
        keyRow(T(L"Chuyển V/E", L"Switch V/E"), kHotkey, false);
        keyRow(T(L"Chuyển Hook/IME", L"Switch hook/IME"), kMechanismKey, false);
        keyRow(T(L"Trả từ về phím gốc", L"Restore typed keys"), kRestoreKey, true);
        gap();

        heading(T(L"Phím chức năng", L"Function keys"));
        group(2);
        name(T(L"Bấm cùng", L"Together with"), 120);
        const wchar_t* mods[] = {L"Ctrl", L"Shift", L"Alt", L"Win"};
        for (int i = 0; i < 4; ++i) on(kKeys, check(mods[i], kModifier + i, kEnd - 260 + i * 66, y_ + 5, 62));
        y_ += kRow;
        on(kKeys, check(fnName(3), kFn + 3, kLeft + kPad, y_ + 5, 220));
        on(kKeys, combo(kF4Charset, kEnd - 190, y_ + 3, 190, 26));
        for (int i = 0; i < kCharsetCount; ++i) addItem(kF4Charset, kCharsets[i]);
        y_ += kRow;
        gap();
        const int top = y_;
        card(kLeft, top, kWidth, 1, 6 * 26 + 12, kKeys);
        for (int i = 0, n = 0; i < 12; ++i) {
            if (i == 3) continue;   // F4 có thêm ô chọn, đã ở hàng trên
            on(kKeys, check(fnName(i), kFn + i, kLeft + kPad + (n / 6) * 212, top + 8 + (n % 6) * 26, 208));
            ++n;
        }
    }

    void buildApps() {
        begin(kApps);
        group(4);
        on(kApps, button(T(L"Danh sách", L"Edit list"), kEditApps, kEnd - 48 - 96, y_ + 3, 88, false, 26));
        flag(&Settings::specialCases);
        for (auto m : {&Settings::rememberPerApp, &Settings::gameMode, &Settings::usLayoutOnly}) flag(m);
        gap();
        heading(T(L"Tương thích của cơ chế Hook", L"Keyboard hook compatibility"));
        group(4);
        for (auto m : {&Settings::standardSend, &Settings::suggestFix1, &Settings::suggestFix2, &Settings::clipboardSend}) flag(m);
    }

    void buildLook() {
        begin(kLook);
        group(4);
        name(T(L"Chế độ màu", L"Color mode"), 140);
        const wchar_t* modes[] = {T(L"Theo Windows", L"Windows"), T(L"Sáng", L"Light"), T(L"Tối", L"Dark")};
        for (int i = 0, x = kEnd - 244; i < 3; ++i) {
            const int w = i ? 68 : 104;
            on(kLook, segment(modes[i], kThemeMode + i, x, y_ + 3, w, 26, !i));
            x += w + 2;
        }
        y_ += kRow;
        accentLabel_ = on(kLook, add(L"STATIC", L"", SS_NOPREFIX | SS_CENTERIMAGE, -1, kLeft + kPad, y_ + 2, 168, kRow - 4));
        for (int i = 0; i < kAccentCount; ++i)
            on(kLook, swatch(T(kAccents[i].vi, kAccents[i].en), kAccent + i, kEnd - kAccentCount * 27 + 1 + i * 27, y_ + 3, 26, 26,
                             kAccents[i].color, true, !i));
        y_ += kRow;
        pick(T(L"Cỡ cửa sổ (từ lần mở sau)", L"Window size (next time)"), kZoom, 110);
        for (const int z : kZooms) addItem(kZoom, (std::to_wstring(z) + L"%").c_str());
        flag(&Settings::englishUi);
        gap();
        heading(T(L"Biểu tượng khay và ô V/E", L"Tray icon and V/E popup"));
        group(3);
        flag(&Settings::trayOutline);
        trayRow(0, T(L"Khi gõ tiếng Việt", L"Vietnamese on"), kLetterV, kOutlineV);
        trayRow(1, T(L"Khi tắt tiếng Việt", L"Vietnamese off"), kLetterE, kOutlineE);
    }
    void trayRow(int i, const wchar_t* text, int letter, int outline) {
        iconBox_[i] = on(kLook, add(L"STATIC", L"", SS_ICON | SS_REALSIZECONTROL, -1, kLeft + kPad, y_ + 5, 22, 22));
        const DWORD style = SS_NOPREFIX | SS_CENTERIMAGE;
        on(kLook, add(L"STATIC", text, style, -1, kLeft + kPad + 32, y_ + 2, 170, kRow - 4));
        on(kLook, add(L"STATIC", T(L"Chữ", L"Letter"), style | SS_RIGHT, -1, kEnd - 196, y_ + 2, 44, kRow - 4));
        on(kLook, swatch(T(L"Màu chữ", L"Letter color"), letter, kEnd - 144, y_ + 6, 40, 20, 0, false));
        outlineParts_[i * 2] = on(kLook, add(L"STATIC", T(L"Viền", L"Outline"), style | SS_RIGHT, -1, kEnd - 96, y_ + 2, 48, kRow - 4));
        outlineParts_[i * 2 + 1] = on(kLook, swatch(T(L"Màu viền", L"Outline color"), outline, kEnd - 40, y_ + 6, 40, 20, 0, false));
        y_ += kRow;
    }

    static void preview(const Settings& s) {
        setThemeChoice(s.themeMode, s.accentCustom ? static_cast<COLORREF>(s.accentColor) : CLR_INVALID);
        rethemeAll();
    }
    // Hiện các lựa chọn màu và xem trước ngay trong cửa sổ
    void showLook() {
        preview(settings_);
        int chosen = 0;
        if (settings_.accentCustom) {
            chosen = kOwnAccent;
            for (int i = 1; i < kOwnAccent; ++i)
                if (static_cast<int>(kAccents[i].color) == settings_.accentColor) chosen = i;
        }
        if (chosen == kOwnAccent) ownAccent_ = settings_.accentColor;
        setSwatch(kAccent, systemAccent());
        setSwatch(kAccent + kOwnAccent, static_cast<COLORREF>(ownAccent_));
        for (int i = 0; i < kAccentCount; ++i) setCheck(kAccent + i, i == chosen);
        for (int i = 0; i < 3; ++i) setCheck(kThemeMode + i, i == settings_.themeMode);
        SetWindowTextW(accentLabel_, (std::wstring(T(L"Màu nhấn: ", L"Accent: ")) + T(kAccents[chosen].vi, kAccents[chosen].en)).c_str());

        const int colors[2][2] = {{settings_.letterV, settings_.outlineV}, {settings_.letterE, settings_.outlineE}};
        const int ids[2][2] = {{kLetterV, kOutlineV}, {kLetterE, kOutlineE}};
        for (int i = 0; i < 2; ++i) {
            for (int k = 0; k < 2; ++k) setSwatch(ids[i][k], static_cast<COLORREF>(colors[i][k]));
            HICON icon = makeLetterIcon(i ? L'E' : L'V', static_cast<COLORREF>(colors[i][0]),
                                        settings_.trayOutline ? static_cast<COLORREF>(colors[i][1]) : CLR_INVALID, px(22));
            SendMessageW(iconBox_[i], STM_SETICON, reinterpret_cast<WPARAM>(icon), 0);
            if (trayIcons_[i]) DestroyIcon(trayIcons_[i]);
            trayIcons_[i] = icon;
        }
        showOutlineParts();
    }
    void pickAccent(int i) {
        if (i == kOwnAccent) pickColor(ownAccent_);
        settings_.accentCustom = i != 0;
        if (i) settings_.accentColor = i == kOwnAccent ? ownAccent_ : static_cast<int>(kAccents[i].color);
        showLook();
    }

    void buildSystem() {
        begin(kSystem);
        group(4);
        on(kSystem, toggle(T(L"Khởi động cùng Windows", L"Start with Windows"), kAutostart, kLeft + kPad, y_ + 2, kInner, kRow - 4));
        y_ += kRow;
        for (auto m : {&Settings::startVietnamese, &Settings::showSettingsOnStart, &Settings::runAsAdmin})
            flag(m);
        gap();
        group(3);
        flag(&Settings::notify);
        on(kSystem, combo(kPopupPosition, kEnd - 48 - 118, y_ + 3, 110, 26));
        flag(&Settings::popup);
        for (const wchar_t* p : {T(L"Dưới phải", L"Bottom right"), T(L"Dưới trái", L"Bottom left"),
                                 T(L"Trên phải", L"Top right"), T(L"Giữa", L"Center"), T(L"Cạnh chuột", L"Near mouse")})
            addItem(kPopupPosition, p);
        flag(&Settings::sound);
        gap();
        group(1);
        imeLabel_ = on(kSystem, add(L"STATIC", L"", SS_NOPREFIX | SS_CENTERIMAGE, -1, kLeft + kPad, y_ + 2, 220, kRow - 4));
        on(kSystem, button(L"", kInstallIme, kEnd - 176, y_ + 3, 96, false, 26));
        on(kSystem, button(T(L"Gỡ", L"Remove"), kUninstallIme, kEnd - 72, y_ + 3, 72, false, 26));
    }

    void buildTools() {
        begin(kTools);
        heading(T(L"Gõ tắt", L"Macros"));
        group(4);
        for (auto m : {&Settings::macrosEnabled, &Settings::macrosWhenOff, &Settings::macroClipboard}) flag(m);
        const wchar_t* open = T(L"Mở", L"Open");
        act(T(L"Bảng gõ tắt", L"Macro table"), open, kEditMacros);
        gap();
        heading(T(L"Văn bản", L"Text"));
        group(2);
        act(T(L"Chuyển mã tiếng Việt", L"Vietnamese converter"), open, kConverter);
        act(T(L"Kiểm tra chính tả văn bản", L"Check spelling of a text"), open, kSpelling);
    }

    void buildAbout() {
        begin(kAbout);
        group(3);
        name(L"LTAKey " LTAKEY_WIDE(LTAKEY_VERSION) L"  \u00B7  LTA", kInner - 148);
        SendMessageW(pages_[kAbout].back(), WM_SETFONT, reinterpret_cast<WPARAM>(bold_), FALSE);
        on(kAbout, button(L"", kCheckUpdate, kEnd - 140, y_ + 3, 140, false, 26));
        showChecking(false);
        y_ += kRow;
        act(T(L"Phần mềm tự do GPL-2.0-or-later, không bảo hành", L"Free software, GPL-2.0-or-later, no warranty"), T(L"Giấy phép", L"License"), kLicense);
        act(T(L"Cài đặt, bảng gõ tắt và danh sách ứng dụng", L"Settings, macros and app list"), T(L"Mở thư mục", L"Open folder"), kFolder, 104);
        gap();
        heading(T(L"Ghi công", L"Credits"));
        group(3);
        const wchar_t* credits[] = {T(L"Engine gõ: ukengine của UniKey, tác giả Phạm Kim Long", L"Typing engine: ukengine from UniKey, by Pham Kim Long"),
                                    T(L"Từ điển chính tả: danh sách từ của Hồ Ngọc Đức", L"Spelling dictionary: word list by Ho Ngoc Duc"),
                                    T(L"LTAKey không ghi lại hay gửi đi chữ bạn gõ", L"LTAKey does not record or send what you type")};
        for (const wchar_t* c : credits) {
            name(c, kInner);
            y_ += kRow;
        }
    }
    void showChecking(bool busy) {
        SetWindowTextW(item(kCheckUpdate), busy ? T(L"Đang kiểm tra...", L"Checking...") : T(L"Kiểm tra cập nhật", L"Check for updates"));
        EnableWindow(item(kCheckUpdate), !busy);
    }
    void checkUpdate() {
        showChecking(true);
        if (!startUpdateCheck(hwnd_, kPosted)) posted(static_cast<WPARAM>(UpdateStatus::Failed), 0);
    }
    void posted(WPARAM status, LPARAM found) override {
        showChecking(false);
        const auto latest = static_cast<std::uint32_t>(found);
        if (static_cast<UpdateStatus>(status) == UpdateStatus::Failed)
            return warn(T(L"Không hỏi được GitHub. Hãy kiểm tra kết nối mạng rồi thử lại.",
                          L"Could not reach GitHub. Check your connection and try again."));
        if (static_cast<UpdateStatus>(status) == UpdateStatus::NoRelease)
            return tell(T(L"Chưa có bản nào được phát hành công khai trên GitHub.", L"No public release on GitHub yet."));
        if (latest <= parseVersion(LTAKEY_VERSION)) return tell(T(L"Bạn đang dùng bản mới nhất.", L"You have the latest version."));
        const std::wstring question = T(L"Có LTAKey ", L"LTAKey ") + versionText(latest) +
            T(L". Bạn đang dùng bản " LTAKEY_WIDE(LTAKEY_VERSION) L".\nMở trang tải về?",
              L" is available. You have " LTAKEY_WIDE(LTAKEY_VERSION) L".\nOpen the download page?");
        if (MessageBoxW(hwnd_, question.c_str(), L"LTAKey", MB_ICONINFORMATION | MB_YESNO) == IDYES) openReleasesPage();
    }
    void tell(const wchar_t* message) { MessageBoxW(hwnd_, message, L"LTAKey", MB_ICONINFORMATION); }
    void openData(const wchar_t* file) {
        std::wstring path = dataPath(file);
        // Bản tự build không có LICENSE.txt: mở thư mục
        if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) path = dataPath(L"");
        ShellExecuteW(hwnd_, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }

    void showIme() {
        bool installed = actions_.imeInstalled();
        bool outdated = actions_.imeOutdated();
        SetWindowTextW(item(kInstallIme), outdated ? T(L"Cập nhật", L"Update") : installed ? T(L"Cài lại", L"Reinstall")
                                                                                           : T(L"Cài...", L"Install..."));
        SetWindowTextW(imeLabel_, outdated ? T(L"IME đang cài là bản cũ", L"Installed IME is outdated")
                                           : installed ? T(L"IME của Windows: đã cài", L"Windows IME: installed")
                                                       : T(L"IME của Windows: chưa cài", L"Windows IME: not installed"));
        ShowWindow(item(kUpdateIme), outdated ? SW_SHOW : SW_HIDE);
        EnableWindow(item(kUninstallIme), installed);
    }

    void setupIme(bool install) {
        const bool update = install && actions_.imeOutdated();
        std::wstring error = actions_.setupIme(hwnd_, install);
        if (!install && !actions_.imeInstalled()) {
            settings_.mechanism = 0;
            select(kMechanism, 0);
        }
        showIme();
        SetForegroundWindow(hwnd_);
        if (!error.empty()) warn(error);
        else if (install)
            MessageBoxW(hwnd_, update ? imeUpdatedText() : T(L"Đã cài IME. Chọn cơ chế \"IME của Windows\" rồi bấm Lưu để dùng.\n"
                                 L"Ứng dụng đang mở có thể phải mở lại mới dùng được.",
                                 L"The IME is installed. Choose the \"Windows IME\" mechanism and click Save.\n"
                                 L"Apps that are already open may need to be restarted."),
                        L"LTAKey", MB_ICONINFORMATION);
    }

    void load() {
        select(kMechanism, settings_.mechanism);
        select(kToneStyle, settings_.modernTone);
        setKey(kMechanismKey, settings_.mechanismKey);
        select(kZoom, settings_.zoom);
        select(kCharset, settings_.charset);
        select(kMethod, settings_.method);
        setKey(kHotkey, settings_.hotkey);
        setKey(kRestoreKey, settings_.restoreKey);
        select(kF4Charset, settings_.f4Charset);
        select(kPopupPosition, settings_.popupPosition);
        for (int i = 0; i < 4; ++i) setCheck(kModifier + i, settings_.fnModifiers >> i & 1);
        for (int i = 0; i < 12; ++i) setCheck(kFn + i, settings_.fnKeys >> i & 1);
        for (int i = 0; i < static_cast<int>(std::size(kChecks)); ++i)
            setCheck(kCheck + i, settings_.*kChecks[i].member != 0);
        setCheck(kAutostart, autostart_);
        showLook();
        showKeyMapButton();
    }

    Settings collect() const {
        Settings s = settings_;
        s.charset = selected(kCharset);
        s.method = selected(kMethod);
        s.mechanism = selected(kMechanism);
        s.modernTone = selected(kToneStyle);
        s.mechanismKey = keyOf(kMechanismKey);
        s.hotkey = keyOf(kHotkey);
        s.restoreKey = keyOf(kRestoreKey);
        s.zoom = selected(kZoom);
        s.f4Charset = selected(kF4Charset);
        s.popupPosition = selected(kPopupPosition);
        s.fnModifiers = s.fnKeys = 0;
        for (int i = 0; i < 4; ++i) s.fnModifiers |= checked(kModifier + i) << i;
        for (int i = 0; i < 12; ++i) s.fnKeys |= checked(kFn + i) << i;
        for (int i = 0; i < static_cast<int>(std::size(kChecks)); ++i)
            s.*kChecks[i].member = checked(kCheck + i);
        return s;
    }

    // Chỉ cần khi chọn kiểu gõ tự định nghĩa
    void showKeyMapButton() {
        ShowWindow(item(kEditKeyMap), page_ == kTyping && selected(kMethod) == 6 ? SW_SHOW : SW_HIDE);
    }

    // Tắt viền thì không còn gì để chọn màu viền
    void showOutlineParts() {
        for (HWND h : outlineParts_) ShowWindow(h, page_ == kLook && settings_.trayOutline ? SW_SHOWNA : SW_HIDE);
    }

    void showPage(int page) {
        page_ = page;
        for (int p = 0; p < kPages; ++p) {
            setCheck(kNavItem + p, p == page);
            for (HWND h : pages_[p]) ShowWindow(h, p == page ? SW_SHOWNA : SW_HIDE);
        }
        showKeyMapButton();
        showOutlineParts();
        RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
    }

    // Phím tắt trùng nhau, hoặc trùng phím chức năng đang bật
    static std::wstring clashing(const Settings& s) {
        if (s.hotkey && s.hotkey == s.mechanismKey) return hotkeyName(s.hotkey);
        const UINT m = (s.fnModifiers & 1 ? MOD_CONTROL : 0) | (s.fnModifiers & 2 ? MOD_SHIFT : 0) | (s.fnModifiers & 4 ? MOD_ALT : 0) |
                       (s.fnModifiers & 8 ? MOD_WIN : 0);
        for (int i = 0; i < 12; ++i)
            for (const int code : {s.hotkey, s.mechanismKey})
                if (m && (s.fnKeys >> i & 1) && code == packHotkey(m, VK_F1 + i)) return hotkeyName(code);
        return {};
    }

    void pickColor(int& color) {
        static COLORREF custom[16];
        CHOOSECOLORW c{sizeof(c)};
        c.hwndOwner = hwnd_;
        c.rgbResult = static_cast<COLORREF>(color);
        c.lpCustColors = custom;
        c.Flags = CC_RGBINIT | CC_FULLOPEN;
        if (ChooseColorW(&c)) color = static_cast<int>(c.rgbResult);
    }

    void command(int id, int code) override {
        if (id >= kNavItem && id < kNavItem + kPages) {
            if (code == BN_CLICKED && id - kNavItem != page_) showPage(id - kNavItem);
            return;
        }
        if (id >= kThemeMode && id < kThemeMode + 3) {
            if (code != BN_CLICKED || settings_.themeMode == id - kThemeMode) return;
            settings_.themeMode = id - kThemeMode;
            return showLook();
        }
        if (id >= kAccent && id < kAccent + kAccentCount) {
            if (code == BN_CLICKED) pickAccent(id - kAccent);
            return;
        }
        if (id >= kCheck && id < kCheck + static_cast<int>(std::size(kChecks)) && kChecks[id - kCheck].member == &Settings::trayOutline) {
            settings_.trayOutline = checked(id);
            return showLook();
        }
        switch (id) {
            case IDCANCEL: return close();
            case IDOK: {
                const Settings s = collect();
                if (s.fnKeys && !s.fnModifiers)
                    return warn(T(L"Hãy chọn ít nhất một phím Ctrl, Shift, Alt hoặc Win cho các phím chức năng.",
                                  L"Choose at least one of Ctrl, Shift, Alt or Win for the function keys."));
                if (const std::wstring clash = clashing(s); !clash.empty())
                    return warn(clash + T(L" đang được dùng cho hai việc. Hãy chọn phím khác.", L" is used twice. Choose another shortcut."));
                std::wstring error = actions_.save(s, checked(kAutostart));
                if (!error.empty()) return warn(error);
                saved_ = true;
                return close();
            }
            case kDefaults:
                settings_ = Settings{};
                autostart_ = checked(kAutostart);   // không đụng tới khởi động cùng Windows
                return load();
            case kMethod:
                if (code == CBN_SELCHANGE) showKeyMapButton();
                return;
            case kLetterV: pickColor(settings_.letterV); return showLook();
            case kOutlineV: pickColor(settings_.outlineV); return showLook();
            case kLetterE: pickColor(settings_.letterE); return showLook();
            case kOutlineE: pickColor(settings_.outlineE); return showLook();
            case kUpdateIme:
            case kInstallIme: return setupIme(true);
            case kUninstallIme: return setupIme(false);
            case kEditMacros: return actions_.editMacros();
            case kEditApps: return actions_.editApps();
            case kEditKeyMap: return actions_.editKeyMap();
            case kCheckUpdate: return checkUpdate();
            case kLicense: return openData(L"LICENSE.txt");
            case kFolder: return openData(L"");
            case kSpelling: return actions_.checkSpelling();
            case kConverter: return actions_.openConverter();
            case kQuit: return actions_.quit();
        }
    }

    Settings settings_, before_;
    bool autostart_, saved_ = false;
    SettingsActions actions_;
    std::vector<HWND> pages_[kPages];
    HWND imeLabel_ = nullptr, accentLabel_ = nullptr, iconBox_[2]{};
    HICON trayIcons_[2]{};
    HWND outlineParts_[4]{};
    int ownAccent_ = RGB(0x5B, 0x6B, 0x8C);
    Page build_ = kTyping;
    int y_ = 0;
};
SettingsWindow* SettingsWindow::current = nullptr;

}  // namespace

bool settingsWindowOpen() { return SettingsWindow::current != nullptr; }

void showSettingsWindow(HINSTANCE instance, const Settings& s, bool autostart, SettingsActions actions) {
    if (SettingsWindow::current) return SettingsWindow::current->front();
    (new SettingsWindow(s, autostart, std::move(actions)))
        ->open(instance, T(L"LTAKey - Bảng điều khiển", L"LTAKey - Control panel"), 608, 428);
}
