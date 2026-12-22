#include "settings_window.h"

#include <commctrl.h>
#include <commdlg.h>

#include <utility>
#include <vector>

#include "ui.h"

namespace {

enum Id {
    kCharset = 100, kMethod, kEditKeyMap, kTabs, kEditMacros, kEditApps, kConverter, kDefaults, kQuit,
    kAutostart, kHotkey, kRestoreKey, kF4Charset, kPopupPosition, kColorV, kColorE,
    kToneStyle, kSpelling, kMechanism, kMechanismKey, kInstallIme, kUninstallIme, kUpdateIme,
    kModifier = 200,   // 4 ô Ctrl Shift Alt Win
    kFn = 210,         // 12 ô F1..F12
    kCheck = 300       // các ô trong kChecks
};

enum Page { kBasic, kKeys, kSystem, kPages };

struct CheckItem { Page page; int column, row; const wchar_t *vi, *en; int Settings::*member; };

const CheckItem kChecks[] = {
    {kBasic, 0, 1, L"Đặt dấu tự do", L"Free tone marking", &Settings::freeMarking},
    {kBasic, 0, 2, L"Cho phép f j w z làm phụ âm", L"Allow f j w z as consonants", &Settings::foreignConsonants},
    {kBasic, 0, 3, L"Tự viết hoa sau Enter . ! ?", L"Auto-capitalize after Enter . ! ?", &Settings::autoCapitalize},
    {kBasic, 0, 4, L"Gửi chữ qua clipboard", L"Send text via clipboard", &Settings::clipboardSend},
    {kBasic, 0, 5, L"Gửi cả cụm phím một lượt", L"Send keys in one batch", &Settings::standardSend},
    {kBasic, 1, 0, L"Kiểm tra chính tả", L"Spell check", &Settings::spellCheck},
    {kBasic, 1, 1, L"Tự khôi phục phím với từ sai", L"Restore keys for invalid words", &Settings::autoRestore},
    {kBasic, 1, 2, L"Tắt khi bàn phím không phải US", L"Off when layout is not US", &Settings::usLayoutOnly},
    {kBasic, 1, 3, L"Sửa lỗi gợi ý, cách 1 (ký tự đệm)", L"Autocomplete fix 1 (filler)", &Settings::suggestFix1},
    {kBasic, 1, 4, L"Sửa lỗi gợi ý, cách 2 (bôi đen)", L"Autocomplete fix 2 (select)", &Settings::suggestFix2},
    {kBasic, 1, 5, L"Nhắc lỗi chính tả khi gõ", L"Warn about misspellings while typing", &Settings::spellHint},
    {kBasic, 0, 7, L"Cho phép gõ tắt", L"Enable macros", &Settings::macrosEnabled},
    {kBasic, 0, 8, L"Vẫn gõ tắt khi tắt tiếng Việt", L"Macros also when Vietnamese is off", &Settings::macrosWhenOff},
    {kBasic, 1, 8, L"Dùng clipboard khi gõ tắt", L"Use clipboard for macros", &Settings::macroClipboard},
    {kSystem, 0, 1, L"Chạy với quyền admin", L"Run as administrator", &Settings::runAsAdmin},
    {kSystem, 0, 2, L"Bật tiếng Việt khi mở LTAKey", L"Start in Vietnamese mode", &Settings::startVietnamese},
    {kSystem, 0, 3, L"Hiện cửa sổ này khi mở LTAKey", L"Show this window when opened", &Settings::showSettingsOnStart},
    {kSystem, 0, 4, L"Âm thanh khi chuyển chế độ", L"Sound when switching mode", &Settings::sound},
    {kSystem, 0, 5, L"Hiện thông báo", L"Show notifications", &Settings::notify},
    {kSystem, 0, 6, L"Hiện V/E khi chuyển:", L"Show V/E popup:", &Settings::popup},
    {kSystem, 1, 0, L"Nhớ chế độ V/E theo ứng dụng", L"Remember V/E per app", &Settings::rememberPerApp},
    {kSystem, 1, 1, L"Dùng cài đặt riêng theo ứng dụng", L"Use per-app settings", &Settings::specialCases},
    {kSystem, 1, 3, L"Chế độ game (nghỉ khi toàn màn hình)", L"Game mode (pause in full screen)", &Settings::gameMode},
    {kSystem, 1, 4, L"Giao diện tiếng Anh", L"English interface", &Settings::englishUi},
};

const wchar_t* fnName(int i) {
    switch (i) {
        case 0: return T(L"F1  Bật tiếng Việt", L"F1  Vietnamese on");
        case 1: return T(L"F2  Tắt tiếng Việt", L"F2  Vietnamese off");
        case 2: return T(L"F3  Bảng mã Unicode", L"F3  Unicode charset");
        case 3: return T(L"F4  Bảng mã:", L"F4  Charset:");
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
    static constexpr int kLeft = 32, kRight = 318, kTop = 170, kRow = 28;
    static int columnX(int c) { return c ? kRight : kLeft; }
    static int rowY(int r) { return kTop + r * kRow; }

    HWND on(Page p, HWND control) {
        pages_[p].push_back(control);
        return control;
    }
    void heading(Page p, const wchar_t* text, int row) {
        HWND h = on(p, label(text, kLeft, rowY(row) + 4, 540));
        SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(bold_), FALSE);
    }

    void build() override {
        INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_TAB_CLASSES};
        InitCommonControlsEx(&icc);

        label(T(L"Bảng mã", L"Charset"), 20, 20, 90);
        combo(kCharset, 116, 16, 340);
        button(T(L"Cập nhật IME", L"Update IME"), kUpdateIme, 468, 15, 116);   // chỉ hiện khi IME đang cài là bản cũ
        label(T(L"Kiểu gõ", L"Input method"), 20, 54, 90);
        combo(kMethod, 116, 50, 340);
        button(T(L"Chính tả...", L"Spelling..."), kSpelling, 468, 83, 116);
        button(T(L"Sửa phím...", L"Edit keys..."), kEditKeyMap, 468, 49, 116);
        label(T(L"Cơ chế", L"Mechanism"), 20, 88, 90);
        combo(kMechanism, 116, 84, 340);
        addItem(kMechanism, T(L"Hook bàn phím (không cần cài)", L"Keyboard hook (no installation)"));
        addItem(kMechanism, T(L"IME của Windows (cần cài một lần)", L"Windows IME (installed once)"));
        for (int i = 0; i < kCharsetCount; ++i) addItem(kCharset, kCharsets[i]);
        for (int i = 0; i < kMethodCount; ++i) addItem(kMethod, kMethods[i]);

        HWND tabs = add(WC_TABCONTROLW, L"", WS_TABSTOP, kTabs, 16, 126, 568, 27);   // chỉ lấy dải tên tab
        const wchar_t* names[kPages] = {T(L"Cơ bản", L"Basic"), T(L"Phím tắt", L"Shortcuts"), T(L"Hệ thống", L"System")};
        for (int i = 0; i < kPages; ++i) {
            TCITEMW t{};
            t.mask = TCIF_TEXT;
            t.pszText = const_cast<wchar_t*>(names[i]);
            TabCtrl_InsertItem(tabs, i, &t);
        }

        on(kSystem, check(T(L"Khởi động cùng Windows", L"Start with Windows"), kAutostart, kLeft, rowY(0), 260));
        for (int i = 0; i < static_cast<int>(std::size(kChecks)); ++i) {
            const CheckItem& c = kChecks[i];
            int width = c.member == &Settings::popup ? 156 : 258;
            on(c.page, check(T(c.vi, c.en), kCheck + i, columnX(c.column), rowY(c.row), width));
        }
        on(kBasic, label(T(L"Đặt dấu", L"Tones"), kLeft, rowY(0) + 2, 60));
        on(kBasic, combo(kToneStyle, kLeft + 66, rowY(0) - 3, 192));
        addItem(kToneStyle, T(L"Kiểu cũ (hòa, thủy)", L"Old style (hòa, thủy)"));
        addItem(kToneStyle, T(L"Kiểu mới (hoà, thuỷ)", L"New style (hoà, thuỷ)"));
        heading(kBasic, T(L"Gõ tắt", L"Macros"), 6);
        on(kBasic, button(T(L"Bảng gõ tắt...", L"Macro table..."), kEditMacros, kRight, rowY(7) - 3, 150));

        buildKeys();

        on(kSystem, combo(kPopupPosition, kLeft + 158, rowY(6) - 2, 110));
        for (const wchar_t* p : {T(L"Dưới phải", L"Bottom right"), T(L"Dưới trái", L"Bottom left"),
                                 T(L"Trên phải", L"Top right"), T(L"Giữa", L"Center"), T(L"Cạnh chuột", L"Near mouse")})
            addItem(kPopupPosition, p);
        on(kSystem, button(T(L"Sửa danh sách...", L"Edit list..."), kEditApps, kRight + 18, rowY(2) - 3, 150));
        on(kSystem, label(T(L"Màu biểu tượng khay:", L"Tray icon color:"), kRight, rowY(5) + 2, 140));
        on(kSystem, button(T(L"Chữ V...", L"V..."), kColorV, kRight + 18, rowY(6) - 3, 90));
        on(kSystem, button(T(L"Chữ E...", L"E..."), kColorE, kRight + 116, rowY(6) - 3, 90));

        button(T(L"Mặc định", L"Defaults"), kDefaults, 16, 476, 92);
        button(T(L"Chuyển mã...", L"Converter..."), kConverter, 116, 476, 112);
        button(T(L"Thoát LTAKey", L"Quit LTAKey"), kQuit, 236, 476, 112);
        button(T(L"Lưu", L"Save"), IDOK, 392, 476, 92, true);
        button(T(L"Huỷ", L"Cancel"), IDCANCEL, 492, 476, 92);

        imeLabel_ = on(kSystem, label(L"", kLeft, rowY(8) + 2, 156));
        on(kSystem, button(L"", kInstallIme, kLeft + 158, rowY(8) - 3, 110));
        on(kSystem, button(T(L"Gỡ", L"Remove"), kUninstallIme, kLeft + 276, rowY(8) - 3, 90));
        showIme();

        // Tab nằm dưới cùng để không che các ô bên trong
        SetWindowPos(tabs, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        load();
        showPage(0);
    }

    void buildKeys() {
        on(kKeys, label(T(L"Chuyển V/E", L"Switch V/E"), kLeft, rowY(0) + 3, 130));
        on(kKeys, combo(kHotkey, kLeft + 170, rowY(0), 190));
        on(kKeys, label(T(L"Chuyển Hook/IME", L"Switch hook/IME"), kLeft, rowY(1) + 4, 160));
        on(kKeys, combo(kMechanismKey, kLeft + 170, rowY(1) + 1, 190));
        on(kKeys, label(T(L"Trả từ về phím gốc", L"Restore typed keys"), kLeft, rowY(2) + 5, 160));
        on(kKeys, combo(kRestoreKey, kLeft + 170, rowY(2) + 2, 190));
        const wchar_t* none = T(L"Không", L"None");
        for (int i = 0; i < kHotkeyCount; ++i)
            addItem(kHotkey, kHotkeys[i].modifiers ? kHotkeys[i].name : none);
        for (int i = 0; i < kMechanismKeyCount; ++i)
            addItem(kMechanismKey, kMechanismKeys[i].key ? kMechanismKeys[i].name : none);
        for (int i = 0; i < kRestoreKeyCount; ++i)
            addItem(kRestoreKey, kRestoreKeys[i].key ? kRestoreKeys[i].name : none);

        HWND h = on(kKeys, label(T(L"Phím chức năng, bấm cùng:", L"Function keys, together with:"), kLeft,
                                 rowY(3) + 8, 200));
        SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(bold_), FALSE);
        const wchar_t* mods[] = {L"Ctrl", L"Shift", L"Alt", L"Win"};
        for (int i = 0; i < 4; ++i)
            on(kKeys, check(mods[i], kModifier + i, kLeft + 210 + i * 76, rowY(3) + 6, 70));
        for (int i = 0; i < 12; ++i)
            on(kKeys, check(fnName(i), kFn + i, columnX(i / 6), rowY(4) + 8 + (i % 6) * kRow, i == 3 ? 104 : 250));
        on(kKeys, combo(kF4Charset, kLeft + 106, rowY(4) + 6 + 3 * kRow, 164));
        for (int i = 0; i < kCharsetCount; ++i) addItem(kF4Charset, kCharsets[i]);
    }

    void showIme() {
        bool installed = actions_.imeInstalled();
        bool outdated = actions_.imeOutdated();
        SetWindowTextW(item(kInstallIme), outdated ? T(L"Cập nhật", L"Update") : installed ? T(L"Cài lại", L"Reinstall")
                                                                                           : T(L"Cài...", L"Install..."));
        SetWindowTextW(imeLabel_, outdated ? T(L"IME đang cài là bản cũ:", L"Installed IME is outdated:")
                                           : T(L"IME của Windows:", L"Windows IME:"));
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
        EnableWindow(item(kEditKeyMap), settings_.method == 6);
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

    void showPage(int page) {
        for (int p = 0; p < kPages; ++p)
            for (HWND h : pages_[p]) ShowWindow(h, p == page ? SW_SHOW : SW_HIDE);
    }

    void notify(NMHDR* n) override {
        if (n->idFrom == kTabs && n->code == TCN_SELCHANGE) showPage(TabCtrl_GetCurSel(n->hwndFrom));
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
                if (code == CBN_SELCHANGE) EnableWindow(item(kEditKeyMap), selected(kMethod) == 6);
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
};
SettingsWindow* SettingsWindow::current = nullptr;

}  // namespace

bool settingsWindowOpen() { return SettingsWindow::current != nullptr; }

void showSettingsWindow(HINSTANCE instance, const Settings& s, bool autostart, SettingsActions actions) {
    if (SettingsWindow::current) return SettingsWindow::current->front();
    (new SettingsWindow(s, autostart, std::move(actions)))
        ->open(instance, T(L"LTAKey - Bảng điều khiển", L"LTAKey - Control panel"), 600, 520);
}
