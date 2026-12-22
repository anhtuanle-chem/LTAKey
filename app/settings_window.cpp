#include "settings_window.h"

#include <commdlg.h>

#include <utility>
#include <vector>

#include "ui.h"

namespace {

enum Id {
    kCharset = 100, kMethod, kEditKeyMap, kEditMacros, kEditApps, kConverter, kDefaults, kQuit,
    kAutostart, kHotkey, kRestoreKey, kF4Charset, kPopupPosition, kColorV, kColorE,
    kToneStyle, kSpelling, kMechanism, kMechanismKey, kInstallIme, kUninstallIme, kUpdateIme,
    kModifier = 200,   // 4 ô Ctrl Shift Alt Win
    kFn = 210,         // 12 ô F1..F12
    kNavItem = 230,    // các mục bên trái
    kCheck = 300       // các công tắc trong kChecks
};

enum Page { kTyping, kKeys, kApps, kSystem, kTools, kPages };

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
        : settings_(s), autostart_(autostart), actions_(std::move(a)) { current = this; }
    ~SettingsWindow() override { current = nullptr; }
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
            {L"Hệ thống", L"System", 0xE713}, {L"Công cụ", L"Tools", 0xE90F}};
        for (int i = 0; i < kPages; ++i) {
            HWND h = navItem(T(nav[i].vi, nav[i].en), nav[i].icon, kNavItem + i, 8, 8 + i * 38, 136);
            if (!i) SetWindowLongPtrW(h, GWL_STYLE, GetWindowLongPtrW(h, GWL_STYLE) | WS_GROUP | WS_TABSTOP);
        }

        buildTyping();
        buildKeys();
        buildApps();
        buildSystem();
        buildTools();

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
        pick(T(L"Chuyển V/E", L"Switch V/E"), kHotkey, 190);
        pick(T(L"Chuyển Hook/IME", L"Switch hook/IME"), kMechanismKey, 190);
        pick(T(L"Trả từ về phím gốc", L"Restore typed keys"), kRestoreKey, 190);
        const wchar_t* none = T(L"Không", L"None");
        for (int i = 0; i < kHotkeyCount; ++i)
            addItem(kHotkey, kHotkeys[i].modifiers ? kHotkeys[i].name : none);
        for (int i = 0; i < kMechanismKeyCount; ++i)
            addItem(kMechanismKey, kMechanismKeys[i].key ? kMechanismKeys[i].name : none);
        for (int i = 0; i < kRestoreKeyCount; ++i)
            addItem(kRestoreKey, kRestoreKeys[i].key ? kRestoreKeys[i].name : none);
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

    void buildSystem() {
        begin(kSystem);
        group(5);
        on(kSystem, toggle(T(L"Khởi động cùng Windows", L"Start with Windows"), kAutostart, kLeft + kPad, y_ + 2, kInner, kRow - 4));
        y_ += kRow;
        for (auto m : {&Settings::startVietnamese, &Settings::showSettingsOnStart, &Settings::runAsAdmin, &Settings::englishUi})
            flag(m);
        gap();
        group(4);
        flag(&Settings::notify);
        on(kSystem, combo(kPopupPosition, kEnd - 48 - 118, y_ + 3, 110, 26));
        flag(&Settings::popup);
        for (const wchar_t* p : {T(L"Dưới phải", L"Bottom right"), T(L"Dưới trái", L"Bottom left"),
                                 T(L"Trên phải", L"Top right"), T(L"Giữa", L"Center"), T(L"Cạnh chuột", L"Near mouse")})
            addItem(kPopupPosition, p);
        flag(&Settings::sound);
        on(kSystem, button(T(L"Chữ V", L"V"), kColorV, kEnd - 152, y_ + 3, 72, false, 26));
        act(T(L"Màu biểu tượng khay", L"Tray icon color"), T(L"Chữ E", L"E"), kColorE, 72);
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
        select(kMechanismKey, settings_.mechanismKey);
        select(kCharset, settings_.charset);
        select(kMethod, settings_.method);
        select(kHotkey, settings_.hotkey);
        select(kRestoreKey, settings_.restoreKey);
        select(kF4Charset, settings_.f4Charset);
        select(kPopupPosition, settings_.popupPosition);
        for (int i = 0; i < 4; ++i) setCheck(kModifier + i, settings_.fnModifiers >> i & 1);
        for (int i = 0; i < 12; ++i) setCheck(kFn + i, settings_.fnKeys >> i & 1);
        for (int i = 0; i < static_cast<int>(std::size(kChecks)); ++i)
            setCheck(kCheck + i, settings_.*kChecks[i].member != 0);
        setCheck(kAutostart, autostart_);
        showKeyMapButton();
    }

    Settings collect() const {
        Settings s = settings_;
        s.charset = selected(kCharset);
        s.method = selected(kMethod);
        s.mechanism = selected(kMechanism);
        s.modernTone = selected(kToneStyle);
        s.mechanismKey = selected(kMechanismKey);
        s.hotkey = selected(kHotkey);
        s.restoreKey = selected(kRestoreKey);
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

    void showPage(int page) {
        page_ = page;
        for (int p = 0; p < kPages; ++p) {
            setCheck(kNavItem + p, p == page);
            for (HWND h : pages_[p]) ShowWindow(h, p == page ? SW_SHOWNA : SW_HIDE);
        }
        showKeyMapButton();
        RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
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
        switch (id) {
            case IDCANCEL: return close();
            case IDOK: {
                const Settings s = collect();
                if (s.fnKeys && !s.fnModifiers)
                    return warn(T(L"Hãy chọn ít nhất một phím Ctrl, Shift, Alt hoặc Win cho các phím chức năng.",
                                  L"Choose at least one of Ctrl, Shift, Alt or Win for the function keys."));
                std::wstring error = actions_.save(s, checked(kAutostart));
                return error.empty() ? close() : warn(error);
            }
            case kDefaults:
                settings_ = Settings{};
                autostart_ = checked(kAutostart);   // không đụng tới khởi động cùng Windows
                return load();
            case kMethod:
                if (code == CBN_SELCHANGE) showKeyMapButton();
                return;
            case kColorV: return pickColor(settings_.colorV);
            case kColorE: return pickColor(settings_.colorE);
            case kUpdateIme:
            case kInstallIme: return setupIme(true);
            case kUninstallIme: return setupIme(false);
            case kEditMacros: return actions_.editMacros();
            case kEditApps: return actions_.editApps();
            case kEditKeyMap: return actions_.editKeyMap();
            case kSpelling: return actions_.checkSpelling();
            case kConverter: return actions_.openConverter();
            case kQuit: return actions_.quit();
        }
    }

    Settings settings_;
    bool autostart_;
    SettingsActions actions_;
    std::vector<HWND> pages_[kPages];
    HWND imeLabel_ = nullptr;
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
