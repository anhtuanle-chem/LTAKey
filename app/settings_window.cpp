#include "settings_window.h"

#include "store_package.h"

#include <commdlg.h>
#include <shellapi.h>

#include <algorithm>
#include <utility>
#include <vector>

#include "ai_check.h"
#include "guide_window.h"
#include "hotkey.h"
#include "http.h"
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
    kSpelling, kMechanismKey, kInstallIme, kUninstallIme, kConvertClipboard,
    kZoom, kLicense, kFolder, kReleases, kPrivacyPage, kSource, kReport, kCheckUpdate, kInstallUpdate, kUpdateNow, kGuide, kSpellKey, kAiKeys,
    kModifier = 200,   // 4 ô Ctrl Shift Alt Win
    kFn = 210,         // 12 ô F1..F12
    kNavItem = 230,    // các mục bên trái
    kThemeMode = 240,  // 3 nút: theo Windows, sáng, tối
    kTone = 244, kMechanism = 246, kLanguage = 248,   // mỗi mục 2 nút, nút đầu là giá trị 0
    kAccent = 250,     // các ô màu nhấn
    kAiProvider = 270, kAiKey, kAiGetKey, kAiModel, kAiTest, kAiForget, kAiStatus, kAiLevel,
    kCheck = 300       // các công tắc trong kChecks
};

enum Page { kTyping, kAdvanced, kAi, kGeneral, kAbout, kPages };
static_assert(kAi == kAiPage);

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

struct CheckItem { const wchar_t *vi, *en; int Settings::*member; const wchar_t *tipVi, *tipEn; };

const CheckItem kChecks[] = {
    {L"Đặt dấu tự do", L"Free tone marking", &Settings::freeMarking,
     L"Gõ dấu ở cuối từ vẫn được: \"tieengs\" hay \"tiengse\" đều ra \"tiếng\". Tắt thì phải gõ dấu ngay sau nguyên âm.",
     L"Marks can be typed at the end of the word. When off, type them right after the vowel."},
    {L"Cho phép f j w z làm phụ âm", L"Allow f j w z as consonants", &Settings::foreignConsonants,
     L"Coi f, j, w, z đứng đầu từ như phụ âm tiếng Việt, để gõ được dấu trong các từ viết kiểu \"zui\", \"wá\".",
     L"Treats f, j, w and z at the start of a word as Vietnamese consonants, so such words can take tone marks."},
    {L"Tự viết hoa sau Enter . ! ?", L"Auto-capitalize after Enter . ! ?", &Settings::autoCapitalize,
     L"Chữ đầu tiên sau Enter và sau dấu . ! ? cùng dấu cách tự thành chữ hoa.",
     L"The first letter after Enter, and after . ! ? and a space, becomes a capital."},
    {L"Kiểm tra chính tả", L"Spell check", &Settings::spellCheck,
     L"Chỉ bỏ dấu khi các chữ ghép được thành âm tiếng Việt, nhờ vậy gõ xen tiếng Anh ít bị sai. Không sửa lỗi thay bạn.",
     L"Adds marks only when the letters can form a Vietnamese syllable, so English words are left alone more often. It does not correct mistakes."},
    {L"Trả lại phím gốc khi từ sai", L"Restore keys for invalid words", &Settings::autoRestore,
     L"Khi từ vừa gõ không phải tiếng Việt, trả lại đúng các phím đã bấm. Cần bật \"Kiểm tra chính tả\".",
     L"If the word turns out not to be Vietnamese, puts back the keys you typed. Needs \"Spell check\"."},
    {L"Nhắc lỗi chính tả khi gõ", L"Warn about misspellings", &Settings::spellHint,
     L"Gõ xong một từ sai thì hiện ô nhỏ gợi ý cách viết đúng, theo từ điển trên máy. Bấm Ctrl+dấu cách hoặc bấm vào ô để sửa, gõ tiếp để bỏ qua.",
     L"Shows a hint when you misspell a word, using the built-in dictionary. Press Ctrl+Space or click it to fix the word, or keep typing to ignore it."},
    {L"AI soát lỗi khi đang gõ", L"AI checks as you type", &Settings::aiLive,
     L"Câu bạn đang gõ được gửi tới AI ngay trong lúc gõ, cứ vài chữ một lần. Có lỗi thì hiện gợi ý: Ctrl+dấu cách để sửa, gõ tiếp để bỏ qua. Bỏ qua ô mật khẩu. Mỗi lần gửi tính vào lượt dùng của key.",
     L"The sentence you are typing goes to the AI every few words. If it finds a mistake, press Ctrl+Space to fix it or keep typing. Password boxes are skipped. Each check counts toward your key's usage."},
    {L"Hiện trạng thái AI khi gõ", L"Show AI status as you type", &Settings::aiStatus,
     L"Mỗi khi bạn ngừng gõ, hiện ô nhỏ cho biết AI đang soát hay không thấy lỗi. Tắt thì chỉ hiện khi có lỗi chính tả hoặc AI gặp trục trặc.",
     L"When you pause, shows a small box while the AI is checking and when it finds nothing. When off, it appears only for mistakes and problems."},
    {L"Nhớ chế độ V/E theo ứng dụng", L"Remember V/E per app", &Settings::rememberPerApp,
     L"Bật hay tắt tiếng Việt ở ứng dụng nào thì lần sau quay lại ứng dụng đó vẫn giữ như vậy.",
     L"Each app keeps the Vietnamese on/off state you last used in it."},
    {L"Cài đặt riêng", L"Own settings", &Settings::specialCases,
     L"Dùng danh sách quy tắc riêng: bật/tắt, bảng mã, kiểu gõ, cách gửi phím cho từng ứng dụng hoặc từng trang web theo tiêu đề. Bấm \"Danh sách\" để sửa.",
     L"Applies your own rules for each app or window title: on/off, charset, input method and how keys are sent. Click \"Edit list\" to change them."},
    {L"Chế độ game (nghỉ khi toàn màn hình)", L"Game mode (pause in full screen)", &Settings::gameMode,
     L"Tạm nghỉ khi có game chạy toàn màn hình, để phím không bị trễ hay ra chữ có dấu.",
     L"Pauses while a full-screen game is running, so keys are not delayed or changed."},
    {L"Tắt khi bàn phím không phải US", L"Off when layout is not US", &Settings::usLayoutOnly,
     L"Chỉ gõ tiếng Việt khi bàn phím Windows là tiếng Anh (US). Hữu ích nếu bạn còn dùng bàn phím tiếng Nhật, tiếng Pháp...",
     L"Types Vietnamese only when the Windows layout is English (US). Useful if you also use other layouts."},
    {L"Gửi cả cụm phím một lượt", L"Send keys in one batch", &Settings::standardSend,
     L"Xoá chữ cũ và gửi chữ mới trong một lần, nhanh và ổn định hơn. Tắt nếu ứng dụng bị mất chữ hoặc nhảy chữ.",
     L"Sends deletions and new letters together, which is faster. Turn it off if an app drops or reorders letters."},
    {L"Gửi chữ qua clipboard", L"Send text via clipboard", &Settings::clipboardSend,
     L"Dán chữ qua clipboard thay vì gửi từng phím, rồi trả lại clipboard cũ. Chỉ bật khi ứng dụng không nhận chữ có dấu.",
     L"Pastes letters through the clipboard, then restores it. Use only if an app does not accept accented letters."},
    {L"Sửa lỗi gợi ý, cách 1 (ký tự đệm)", L"Autocomplete fix 1 (filler)", &Settings::suggestFix1,
     L"Chữa lỗi như \"đđ\" hay \"dđ\" trong trình duyệt và Excel do gợi ý tự điền, bằng cách chèn một ký tự rỗng rồi xoá đi.",
     L"Fixes doubled letters caused by autocomplete in browsers and Excel by inserting and removing an empty character."},
    {L"Sửa lỗi gợi ý, cách 2 (bôi đen)", L"Autocomplete fix 2 (select)", &Settings::suggestFix2,
     L"Cũng chữa lỗi gợi ý tự điền, bằng cách bôi đen chữ cũ rồi gõ đè. Thử cách này nếu cách 1 chưa hết. Khi bật cả hai thì dùng cách 2.",
     L"Another autocomplete fix: selects the old letters and types over them. Try it if fix 1 is not enough. If both are on, fix 2 is used."},
    {L"Bật tiếng Việt khi mở LTAKey", L"Start in Vietnamese mode", &Settings::startVietnamese,
     L"Mở LTAKey là gõ được tiếng Việt ngay. Tắt thì bắt đầu ở chế độ E.",
     L"LTAKey starts with Vietnamese on. When off, it starts in E mode."},
    {L"Mở cửa sổ này cùng LTAKey", L"Open this window with LTAKey", &Settings::showSettingsOnStart,
     L"Hiện bảng này mỗi khi bạn tự mở LTAKey. Khi Windows tự mở lúc đăng nhập thì chỉ có biểu tượng ở khay.",
     L"Shows this window when you open LTAKey yourself. When Windows starts it at sign-in, only the tray icon appears."},
    {L"Chạy với quyền admin", L"Run as administrator", &Settings::runAsAdmin,
     L"Cần khi muốn gõ tiếng Việt trong các ứng dụng chạy bằng quyền admin. Có hiệu lực từ lần mở LTAKey sau, Windows có thể hỏi quyền.",
     L"Needed to type Vietnamese in apps that run as administrator. Applies the next time LTAKey starts, and Windows may ask for permission."},
    {L"Hiện thông báo", L"Show notifications", &Settings::notify,
     L"Cho phép LTAKey báo bằng thông báo của Windows, ví dụ khi đổi bảng mã hoặc phím tắt bị trùng.",
     L"Lets LTAKey show Windows notifications, such as when the charset changes or a shortcut is taken."},
    {L"Hiện ô V/E", L"Show V/E", &Settings::popup,
     L"Hiện ô chữ V hoặc E trong chốc lát mỗi khi chuyển chế độ. Chọn chỗ hiện ở ô bên cạnh.",
     L"Briefly shows V or E when the mode changes. Choose where in the box next to it."},
    {L"Âm thanh khi chuyển chế độ", L"Sound when switching mode", &Settings::sound,
     L"Phát một tiếng ngắn khi chuyển giữa V và E.",
     L"Plays a short sound when switching between V and E."},
    {L"Bật gõ tắt", L"Enable macros", &Settings::macrosEnabled,
     L"Gõ từ tắt rồi bấm dấu cách, Enter hoặc Tab để thay bằng nội dung đầy đủ. Bấm \"Sửa bảng\" để thêm từ.",
     L"Type a short form, then Space, Enter or Tab to replace it with the full text. Click \"Edit table\" to add words."},
    {L"Vẫn gõ tắt khi tắt tiếng Việt", L"Also when Vietnamese is off", &Settings::macrosWhenOff,
     L"Gõ tắt vẫn chạy khi đang ở chế độ E. Chỉ có ở cơ chế Hook.",
     L"Macros keep working in E mode. Keyboard hook only."},
    {L"Dùng clipboard khi gõ tắt", L"Use clipboard for macros", &Settings::macroClipboard,
     L"Dán nội dung gõ tắt qua clipboard rồi trả lại clipboard cũ. Bật nếu nội dung dài bị chậm hoặc thiếu chữ.",
     L"Pastes macro text through the clipboard, then restores it. Use it if long macros are slow or lose letters."},
    {L"Viền quanh chữ", L"Outline around the letter", &Settings::trayOutline,
     L"Tắt thì biểu tượng ở khay chỉ có chữ V hoặc E, không có viền quanh chữ.",
     L"When off, the tray icon is just the letter V or E without an outline."},
    {L"Tự kiểm tra mỗi lần mở", L"Check every time LTAKey opens", &Settings::autoUpdate,
     L"Mỗi lần mở, và vài giờ một lần sau đó, LTAKey hỏi GitHub xem có bản mới không. Có thì hiện nút Cập nhật, chỉ cài khi bạn bấm.",
     L"Each time it opens, and every few hours after that, LTAKey asks GitHub for a new version. If there is one, an Update button appears. It installs only when you click."},
};

const wchar_t* fnName(int i) {
    switch (i) {
        case 0: return T(L"F1  Bật tiếng Việt", L"F1  Vietnamese on");
        case 1: return T(L"F2  Tắt tiếng Việt", L"F2  Vietnamese off");
        case 2: return T(L"F3  Bảng mã Unicode", L"F3  Unicode charset");
        case 3: return T(L"F4  Bảng mã đã chọn", L"F4  Chosen charset");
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

bool askAiConsent(HWND owner, int provider) {
    const std::wstring ai = aiProviders()[provider].name;
    return MessageBoxW(owner, (T(L"Khi bật, câu bạn đang gõ trong mọi ứng dụng sẽ được gửi tới ", L"The sentences you type in every app will be sent to ") + ai +
                               T(L" ngay trong lúc gõ. LTAKey bỏ qua ô mật khẩu và chế độ E, nhưng không biết nội dung nào khác là riêng tư.\n\nBật chứ?",
                                 L" while you type. LTAKey skips password boxes and E mode, but cannot tell what else is private.\n\nTurn it on?")).c_str(),
                       L"LTAKey", MB_ICONWARNING | MB_YESNO | (owner ? 0 : MB_SETFOREGROUND | MB_TOPMOST)) == IDYES;
}

bool askAiTextConsent(HWND owner, int provider) {
    const std::wstring ai = aiProviders()[provider].name;
    return MessageBoxW(owner, (T(L"Văn bản trong ô này sẽ được gửi tới ", L"The text in this box will be sent to ") + ai +
                               T(L" để tìm lỗi, bằng API key của bạn. Hãng đó xử lý văn bản theo chính sách của họ. Đừng gửi mật khẩu hay nội dung cần giữ kín.\n\n"
                                 L"Từ lần sau LTAKey không hỏi lại. Muốn thôi gửi, hãy xoá key trong mục Trợ lý AI.\n\nĐồng ý gửi?",
                                 L" to find mistakes, using your API key. That provider handles it under its own policy. Do not send passwords or confidential text.\n\n"
                                 L"LTAKey will not ask again. To stop sending text, forget the key on the AI assistant page.\n\nSend it?")).c_str(),
                       L"LTAKey", MB_ICONINFORMATION | MB_YESNO) == IDYES;
}

namespace {

class SettingsWindow : public Dialog {
public:
    SettingsWindow(const Settings& s, bool autostart, SettingsActions a, int page)
        : settings_(s), before_(s), autostart_(autostart), autostartBefore_(autostart), actions_(std::move(a)) {
        current = this;
        page_ = page < 0 ? 0 : page;
    }
    ~SettingsWindow() override {
        current = nullptr;
        for (HICON icon : trayIcons_) if (icon) DestroyIcon(icon);
        SecureZeroMemory(ai_.key.data(), ai_.key.size() * sizeof(wchar_t));
        if (!saved_) preview(before_);   // chưa lưu thì trả lại màu cũ
    }
    static SettingsWindow* current;
    void refreshUpdate() { showUpdate(); }
    void show(int page) {   // đang mở mà được gọi lại
        front();
        if (page >= 0 && page != page_) showPage(page);
    }

private:
    static constexpr int kX = 156, kCol = 300, kGap = 10, kWide = 2 * kCol + kGap;   // hai cột thẻ
    static constexpr int kRow = 30, kHead = 30, kPad = 12, kInner = kCol - 2 * kPad;
    static constexpr int kFoot = 372;   // hàng nút dưới cùng

    HWND on(HWND control) {
        pages_[build_].push_back(control);
        return control;
    }
    // Các hàm dưới xếp từ trên xuống trong thẻ đang dựng, y_ là vị trí hàng kế tiếp
    void begin(Page p) { build_ = p; y_ = 8; bottom_[0] = bottom_[1] = 8; }
    void box(int column, const wchar_t* title, int height, bool wide = false) {
        left_ = kX + column * (kCol + kGap);
        y_ = bottom_[column];
        end_ = left_ + (wide ? kWide : kCol) - kPad;
        card(left_, y_, wide ? kWide : kCol, 1, height, build_);
        bottom_[column] = y_ + height + kGap;
        if (wide) bottom_[1 - column] = bottom_[column];
        HWND h = on(add(L"STATIC", title, SS_NOPREFIX | SS_CENTERIMAGE, -1, left_ + kPad, y_ + 4, kInner, kHead - 4));
        SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(bold_), FALSE);
        emphasize(h);
        y_ += kHead;
        described_ = pages_[build_].size();
    }
    void rows(int column, const wchar_t* title, int count) { box(column, title, kHead + count * kRow + 6); }
    HWND name(const wchar_t* text, int width) {
        return on(add(L"STATIC", text, SS_NOPREFIX | SS_CENTERIMAGE | SS_ENDELLIPSIS, -1, left_ + kPad, y_ + 1, width, kRow - 2));
    }
    void pick(const wchar_t* text, int id, int width) {
        name(text, kInner - width - 8);
        on(combo(id, end_ - width, y_ + 2, width, 26));
        y_ += kRow;
    }
    // Vài nút liền nhau, chọn một
    void choose(const wchar_t* text, int id, std::initializer_list<const wchar_t*> options, int width) {
        const int count = static_cast<int>(options.size());
        name(text, kInner - count * width - 8);
        int i = 0;
        for (const wchar_t* o : options) {
            on(segment(o, id + i, end_ - (count - i) * width + 1, y_ + 2, width - 2, 26, !i));
            ++i;
        }
        y_ += kRow;
    }
    int chosen(int id, int count) const {
        for (int i = 0; i < count; ++i)
            if (checked(id + i)) return i;
        return 0;
    }
    void setChosen(int id, int count, int value) {
        for (int i = 0; i < count; ++i) setCheck(id + i, i == value);
    }
    void keyRow(const wchar_t* text, int id, bool single) {
        name(text, kInner - 158);
        on(keyBox(id, end_ - 154, y_ + 2, 154, 26, single));
        y_ += kRow;
    }
    void recordingKey(bool on) override { actions_.pauseKeys(on); }
    void act(const wchar_t* text, const wchar_t* verb, int id, int width = 84) {
        name(text, kInner - width - 8);
        on(button(verb, id, end_ - width, y_ + 2, width, false, 26));
        y_ += kRow;
    }
    void flag(int Settings::*member, int width = kInner) {   // width nhỏ hơn: chừa chỗ cho ô khác ở bên trái công tắc
        for (int i = 0; i < static_cast<int>(std::size(kChecks)); ++i)
            if (kChecks[i].member == member)
                tip(on(toggle(T(kChecks[i].vi, kChecks[i].en), kCheck + i, end_ - width, y_ + 1, width, kRow - 2)),
                    T(kChecks[i].tipVi, kChecks[i].tipEn));
        described_ = pages_[build_].size();
        y_ += kRow;
    }
    // Lời giải thích cho hàng vừa tạo, gồm cả tên và các ô bên phải
    void about(const wchar_t* text) {
        for (; described_ < pages_[build_].size(); ++described_) tip(pages_[build_][described_], text);
    }

    void build() override {
        struct { const wchar_t *vi, *en; wchar_t icon; } const nav[kPages] = {
            {L"Gõ phím", L"Typing", 0xE765}, {L"Nâng cao", L"Advanced", 0xE9E9}, {L"Trợ lý AI", L"AI assistant", 0xE945},
            {L"Cài đặt chung", L"General", 0xE713}, {L"Thông tin", L"About", 0xE946}};
        for (int i = 0; i < kPages; ++i) {
            HWND h = navItem(T(nav[i].vi, nav[i].en), nav[i].icon, kNavItem + i, 12, 8 + i * 37, 132);
            if (!i) SetWindowLongPtrW(h, GWL_STYLE, GetWindowLongPtrW(h, GWL_STYLE) | WS_GROUP | WS_TABSTOP);
        }

        buildTyping();
        buildAdvanced();
        buildAi();
        buildGeneral();
        buildAbout();

        // Báo có bản mới, hiện ở mọi trang
        banner_ = cardCount();
        card(12, 262, 132, 1, 68);
        bannerText_ = add(L"STATIC", L"", SS_NOPREFIX | SS_CENTER | SS_ENDELLIPSIS, -1, 16, 270, 124, 18);
        SendMessageW(bannerText_, WM_SETFONT, reinterpret_cast<WPARAM>(bold_), FALSE);
        emphasize(bannerText_);
        tip(button(L"", kUpdateNow, 20, 294, 116, true), updateTip());

        tip(button(T(L"Hướng dẫn", L"Guide"), kGuide, 12, kFoot - 34, 132),
            T(L"Mở hướng dẫn cho mục đang xem. Bấm F1 cũng được.", L"Opens the guide for this page. F1 does the same."));
        tip(button(T(L"Thoát LTAKey", L"Quit LTAKey"), kQuit, 12, kFoot, 132),
            T(L"Tắt hẳn bộ gõ. Muốn tiếp tục gõ tiếng Việt thì chỉ cần đóng cửa sổ này.", L"Stops LTAKey completely. To keep typing Vietnamese, just close this window."));
        tip(button(T(L"Mặc định", L"Defaults"), kDefaults, kX, kFoot, 92),
            T(L"Đưa mọi mục về giá trị ban đầu. Chỉ có hiệu lực khi bấm Lưu.", L"Resets every option. Takes effect only when you click Save."));
        button(T(L"Lưu", L"Save"), IDOK, kX + kWide - 192, kFoot, 92, true);
        button(T(L"Huỷ", L"Cancel"), IDCANCEL, kX + kWide - 92, kFoot, 92);
        load();
        showUpdate();
        showPage(page_);
    }

    void buildTyping() {
        begin(kTyping);
        rows(0, T(L"Cách gõ", L"Typing"), packaged() ? 4 : 6);
        tip(on(button(T(L"Sửa", L"Edit"), kEditKeyMap, end_ - 224, y_ + 2, 46, false, 26)),
            T(L"Chọn phím nào ra dấu nào cho kiểu gõ tự định nghĩa.", L"Choose which key makes which mark in the custom input method."));
        described_ = pages_[build_].size();
        name(T(L"Kiểu gõ", L"Method"), 50);
        on(combo(kMethod, end_ - 172, y_ + 2, 172, 26));
        y_ += kRow;
        about(T(L"Phím dùng để bỏ dấu. Telex dùng chữ: s f r x j là sắc huyền hỏi ngã nặng, aa ra â, dd ra đ. VNI dùng số: 1 đến 5 là dấu, a6 ra â, d9 ra đ.",
                L"Which keys make the marks. Telex uses letters: s f r x j for tones, aa for â, dd for đ. VNI uses digits: 1 to 5 for tones, a6 for â, d9 for đ."));
        pick(T(L"Bảng mã", L"Charset"), kCharset, 172);
        about(T(L"Cách lưu chữ có dấu. Để Unicode cho hầu hết mọi việc. Chỉ chọn TCVN3 hoặc VNI khi văn bản dùng font cũ như .VnTime, VNI-Times.",
                L"How accented letters are stored. Keep Unicode for almost everything. Use TCVN3 or VNI only with old fonts such as .VnTime or VNI-Times."));
        choose(T(L"Đặt dấu", L"Tones"), kTone, {T(L"Cũ: hòa", L"Old: hòa"), T(L"Mới: hoà", L"New: hoà")}, 86);
        about(T(L"Vị trí dấu ở các vần như oa, oe, uy: hòa, thủy hay hoà, thuỷ. Cả hai cách đều đúng, hãy chọn theo thói quen hoặc quy định nơi bạn làm việc.",
                L"Where the tone goes in oa, oe and uy: hòa, thủy or hoà, thuỷ. Both are correct, so follow your habit or your workplace."));
        if (!packaged()) {   // bản Store chỉ có Hook
        choose(T(L"Cơ chế", L"Mechanism"), kMechanism, {L"Hook", L"IME"}, 86);
        about(T(L"Hook: dùng ngay, hợp với đa số máy. IME của Windows: Windows đưa phím thẳng cho bộ gõ, hợp khi một ứng dụng gõ bằng Hook bị lỗi. IME phải cài một lần, nút cài ở ngay dưới.",
                L"Hook works at once and suits most computers. With the Windows IME, Windows passes keys straight to LTAKey, which helps when an app misbehaves with the hook. The IME is installed once, using the button below."));
        imeLabel_ = name(L"", kInner - 160);
        on(button(L"", kInstallIme, end_ - 154, y_ + 2, 96, true, 26));
        on(button(T(L"Gỡ", L"Remove"), kUninstallIme, end_ - 52, y_ + 2, 52, false, 26));
        about(T(L"Phần cần có để dùng cơ chế IME. Cài, cập nhật hoặc gỡ đều phải có quyền admin. Dùng cơ chế Hook thì không cần cài.",
                L"Needed for the IME mechanism. Installing, updating or removing it requires administrator permission. The hook does not need it."));
        y_ += kRow;
        }
        flag(&Settings::startVietnamese);
        for (int i = 0; i < kCharsetCount; ++i) addItem(kCharset, kCharsets[i]);
        for (int i = 0; i < kMethodCount; ++i) addItem(kMethod, kMethods[i]);

        rows(1, T(L"Chính tả và bỏ dấu", L"Spelling and marks"), 6);
        for (auto m : {&Settings::spellCheck, &Settings::autoRestore, &Settings::spellHint, &Settings::freeMarking,
                       &Settings::autoCapitalize, &Settings::foreignConsonants})
            flag(m);

        rows(0, T(L"Gõ tắt", L"Macros"), 3);
        tip(on(button(T(L"Sửa bảng", L"Edit table"), kEditMacros, end_ - 48 - 84, y_ + 2, 80, false, 26)),
            T(L"Danh sách từ tắt và nội dung thay thế. Nội dung có thể chèn ngày giờ và đặt sẵn chỗ con trỏ.", L"Your short forms and their full text. Macros can insert the date and place the cursor."));
        for (auto m : {&Settings::macrosEnabled, &Settings::macrosWhenOff, &Settings::macroClipboard}) flag(m);

        rows(1, T(L"Phím tắt", L"Shortcuts"), packaged() ? 2 : 3);
        keyRow(T(L"Chuyển V/E", L"Switch V/E"), kHotkey, false);
        about(T(L"Bấm vào ô rồi bấm tổ hợp phím mới. Delete để bỏ, Esc để giữ phím cũ. Dùng ở mọi nơi để bật hoặc tắt tiếng Việt.",
                L"Click the box, then press the new shortcut. Delete removes it, Esc keeps the old one. It turns Vietnamese on or off anywhere."));
        if (!packaged()) {
        keyRow(T(L"Chuyển Hook/IME", L"Switch hook/IME"), kMechanismKey, false);
        about(T(L"Đổi nhanh giữa cơ chế Hook và IME. Chỉ có tác dụng khi đã cài IME.", L"Switches between the hook and the IME. Works only when the IME is installed."));
        }
        keyRow(T(L"Trả về phím gốc", L"Restore typed keys"), kRestoreKey, true);
        about(T(L"Bấm phím này khi đang gõ dở một từ để trả lại đúng các phím đã gõ, ví dụ \"tét\" về \"test\". Nên chọn phím ít dùng như Esc hay Pause.",
                L"Press it in the middle of a word to get back the keys you typed, for example \"tét\" back to \"test\". Choose a rarely used key such as Esc or Pause."));
    }

    void buildAdvanced() {
        begin(kAdvanced);
        rows(0, T(L"Theo ứng dụng", L"Per app"), 4);
        tip(on(button(T(L"Danh sách", L"Edit list"), kEditApps, end_ - 48 - 84, y_ + 2, 80, false, 26)),
            T(L"Thêm ứng dụng và chọn cách gõ riêng cho từng ứng dụng.", L"Add apps and choose how typing works in each one."));
        for (auto m : {&Settings::specialCases, &Settings::rememberPerApp, &Settings::gameMode, &Settings::usLayoutOnly}) flag(m);
        rows(1, T(L"Tương thích của cơ chế Hook", L"Hook compatibility"), 4);
        for (auto m : {&Settings::standardSend, &Settings::suggestFix1, &Settings::suggestFix2, &Settings::clipboardSend}) flag(m);

        box(0, T(L"Phím chức năng", L"Function keys"), kHead + kRow + 4 * 28 + 10, true);
        name(T(L"Bấm cùng", L"Together with"), 88);
        const wchar_t* mods[] = {L"Ctrl", L"Shift", L"Alt", L"Win"};
        for (int i = 0; i < 4; ++i) on(check(mods[i], kModifier + i, left_ + kPad + 92 + i * 60, y_ + 4, 58));
        about(T(L"Các phím giữ cùng F1 đến F12. Mặc định là Ctrl+Shift+Alt để không đụng phím của ứng dụng khác.",
                L"Keys held together with F1 to F12. Ctrl+Shift+Alt is the default, so other apps are not affected."));
        on(add(L"STATIC", T(L"F4 đổi sang", L"F4 switches to"), SS_NOPREFIX | SS_CENTERIMAGE | SS_RIGHT, -1, end_ - 260, y_ + 1, 100, kRow - 2));
        on(combo(kF4Charset, end_ - 154, y_ + 2, 154, 26));
        for (int i = 0; i < kCharsetCount; ++i) addItem(kF4Charset, kCharsets[i]);
        about(T(L"Bảng mã mà phím F4 chuyển sang. F3 đưa về Unicode.", L"The charset that F4 switches to. F3 goes back to Unicode."));
        y_ += kRow + 2;
        for (int i = 0; i < 12; ++i) on(check(fnName(i), kFn + i, left_ + kPad + (i / 4) * 198, y_ + (i % 4) * 28, 192));
        about(T(L"Đánh dấu những phím bạn muốn dùng. Bấm cùng các phím đã chọn ở trên.", L"Tick the keys you want to use, together with the keys chosen above."));
    }

    void buildAi() {
        begin(kAi);
        // Kết nối: mọi việc với key nằm ngay đây, không mở thêm cửa sổ
        box(0, T(L"Kết nối AI", L"AI connection"), kHead + 3 * kRow + 42, true);
        const int x = left_ + kPad + 84, side = 140, w = end_ - side - 8 - x;
        name(T(L"Dịch vụ", L"Provider"), 80);
        on(combo(kAiProvider, x, y_ + 2, w, 26));
        for (const AiProvider& p : aiProviders())
            addItem(kAiProvider, (std::wstring(p.name) + (p.free ? T(L"  \u00B7  có gói miễn phí", L"  \u00B7  free tier") : L"")).c_str());
        about(T(L"Mỗi dịch vụ giữ key riêng, nên bạn có thể nhập vài key rồi đổi qua lại. Gemini, Groq và OpenRouter có gói miễn phí.",
                L"Each provider keeps its own key, so you can enter several and switch between them. Gemini, Groq and OpenRouter have a free tier."));
        tip(on(button(L"", kAiGetKey, end_ - side, y_ + 2, side, false, 26)),
            T(L"Mở trang của dịch vụ này trong trình duyệt. Bạn đăng nhập và tạo key ở đó, rồi chép về ô bên dưới.",
              L"Opens this provider's page in your browser. Sign in, create a key there and paste it below."));
        described_ = pages_[build_].size();
        y_ += kRow;
        name(L"API key", 80);
        HWND key = on(add(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL | ES_PASSWORD, kAiKey, x, y_ + 2, w, 26, WS_EX_CLIENTEDGE));
        SendMessageW(key, EM_SETLIMITTEXT, 500, 0);
        hint(key, L"");
        about(T(L"Key được mã hoá theo tài khoản Windows của bạn rồi lưu trong ai.ini. Chép file này sang máy khác thì không đọc được.",
                L"The key is encrypted for your Windows account and saved in ai.ini. The file cannot be read on another computer."));
        tip(on(button(T(L"Kiểm tra kết nối", L"Test connection"), kAiTest, end_ - side, y_ + 2, side, false, 26)),
            T(L"Lấy danh sách model rồi nhờ AI sửa một câu mẫu có sẵn, để biết chắc key và model chạy được. Chạy được thì lưu luôn. Tốn một lượt dùng rất nhỏ.",
              L"Gets the model list, then asks the AI to fix a built-in sample sentence, so you know the key and model really work. Saves them if they do. Uses one very small request."));
        described_ = pages_[build_].size();
        y_ += kRow;
        name(L"Model", 80);
        on(combo(kAiModel, x, y_ + 2, w, 26));
        about(T(L"Dùng khi soát một đoạn văn. Bấm \"Kiểm tra kết nối\" để lấy danh sách mới nhất. Khi đang gõ, Gemini luôn dùng bản flash-lite vì trả lời nhanh nhất.",
                L"Used when checking a text. Click \"Test connection\" to get the current list. While you type, Gemini always uses flash-lite, its fastest model."));
        tip(on(button(T(L"Xoá key", L"Forget key"), kAiForget, end_ - side, y_ + 2, side, false, 26)), T(L"Xoá key của dịch vụ này khỏi máy.", L"Deletes this provider's key from this computer."));
        described_ = pages_[build_].size();
        y_ += kRow;
        on(add(L"STATIC", L"", SS_NOPREFIX, kAiStatus, left_ + kPad, y_ + 3, kWide - 2 * kPad, 36));

        rows(0, T(L"Khi đang gõ", L"As you type"), 4);
        flag(&Settings::aiLive);
        pick(T(L"Tìm lỗi", L"Look for"), kAiLevel, 168);
        addItem(kAiLevel, T(L"Chính tả", L"Spelling"));
        addItem(kAiLevel, T(L"Chính tả và ngữ pháp", L"Spelling and grammar"));
        about(T(L"Mức soát của AI, áp dụng cả khi soát một đoạn văn. Chọn thêm ngữ pháp thì AI nhắc cả từ thừa, thiếu từ, sai trật tự từ.",
                L"What the AI looks for, also when checking a text. With grammar it also reports missing, repeated or misplaced words."));
        flag(&Settings::aiStatus);
        keyRow(T(L"Bật/tắt nhanh", L"Quick on/off"), kAiKeys, false);
        about(T(L"Bật hoặc tắt \"AI soát lỗi khi đang gõ\" ở bất kỳ đâu, ví dụ trước khi viết nội dung riêng tư.",
                L"Turns \"AI checks as you type\" on or off anywhere, for example before writing something private."));

        rows(1, T(L"Văn bản có sẵn", L"Existing text"), 4);
        keyRow(T(L"Soát chữ đã chọn", L"Check selection"), kSpellKey, false);
        about(T(L"Bôi đen chữ ở bất kỳ ứng dụng nào rồi bấm phím này. LTAKey soát bằng từ điển, rồi gửi đoạn đó tới AI nếu bạn đã nhập key. Bấm \"Thay chỗ cũ\" để đưa bản đã sửa về chỗ đang chọn.",
                L"Select text in any app and press this shortcut. LTAKey checks it with the dictionary, then sends it to the AI if you entered a key. Click \"Replace\" to put the corrected text back."));
        const wchar_t* open = T(L"Mở", L"Open");
        act(T(L"Soát một đoạn văn", L"Check a text"), open, kSpelling);
        about(T(L"Dán một đoạn văn để tìm lỗi chính tả. AI chính xác nhất vì hiểu nghĩa của câu. Từ điển trên máy nhanh, không cần mạng, nhưng bỏ sót nhiều hơn.",
                L"Paste a text to find misspellings. AI is the most accurate because it understands the sentence. The built-in dictionary is fast and offline but misses more."));
        act(T(L"Chuyển mã tiếng Việt", L"Vietnamese converter"), open, kConverter);
        about(T(L"Đổi văn bản giữa Unicode, TCVN3, VNI và các bảng mã khác, đổi chữ hoa thường, bỏ dấu. Dùng được với clipboard và file .txt.",
                L"Converts text between Unicode, TCVN3, VNI and other charsets, changes letter case and removes marks. Works on the clipboard and .txt files."));
        act(T(L"Chuyển mã clipboard", L"Convert the clipboard"), T(L"Chuyển", L"Convert"), kConvertClipboard);
        about(T(L"Đổi ngay chữ trong clipboard theo hai bảng mã đã chọn trong \"Chuyển mã tiếng Việt\".", L"Converts the clipboard text at once, using the charsets chosen in \"Vietnamese converter\"."));
        select(kAiProvider, ai_.provider);
        select(kAiLevel, ai_.grammar);
        showProvider();
    }

    void buildGeneral() {
        begin(kGeneral);
        rows(0, T(L"Khởi động và thông báo", L"Startup and notifications"), packaged() ? 5 : 6);
        on(toggle(T(L"Khởi động cùng Windows", L"Start with Windows"), kAutostart, left_ + kPad, y_ + 1, kInner, kRow - 2));
        about(T(L"Tự chạy LTAKey khi bạn đăng nhập, chỉ hiện biểu tượng ở khay.", L"Runs LTAKey when you sign in, showing only the tray icon."));
        y_ += kRow;
        for (auto m : {&Settings::showSettingsOnStart, &Settings::runAsAdmin, &Settings::notify})
            if (m != &Settings::runAsAdmin || !packaged()) flag(m);
        tip(on(combo(kPopupPosition, end_ - 48 - 124, y_ + 2, 120, 26)), T(L"Chỗ hiện ô V/E và lời nhắc chính tả.", L"Where the V/E popup and spelling hints appear."));
        flag(&Settings::popup);
        for (const wchar_t* p : {T(L"Dưới phải", L"Bottom right"), T(L"Dưới trái", L"Bottom left"),
                                 T(L"Trên phải", L"Top right"), T(L"Giữa", L"Center"), T(L"Cạnh chuột", L"Near mouse")})
            addItem(kPopupPosition, p);
        flag(&Settings::sound);

        rows(1, T(L"Giao diện", L"Appearance"), 4);
        choose(T(L"Ngôn ngữ", L"Language"), kLanguage, {L"Tiếng Việt", L"English"}, 86);
        about(T(L"Ngôn ngữ của menu và các cửa sổ LTAKey. Có hiệu lực khi mở lại cửa sổ.", L"Language of LTAKey's menus and windows. Reopen the window to see it."));
        choose(T(L"Chủ đề", L"Theme"), kThemeMode, {T(L"Máy", L"System"), T(L"Sáng", L"Light"), T(L"Tối", L"Dark")}, 58);
        about(T(L"Màu nền các cửa sổ của LTAKey. \"Máy\" sẽ tự đổi sáng tối cùng Windows.", L"Colors of LTAKey's windows. \"System\" follows Windows' light or dark mode."));
        name(T(L"Màu nhấn", L"Accent"), 60);
        for (int i = 0; i < kAccentCount; ++i)
            on(swatch(T(kAccents[i].vi, kAccents[i].en), kAccent + i, end_ - kAccentCount * 23 + i * 23, y_ + 4, 22, 22, kAccents[i].color, true, !i));
        about(T(L"Màu của công tắc và nút chính. Ô đầu theo màu của Windows, ô cuối để tự chọn màu.", L"Color of switches and main buttons. The first follows Windows, the last lets you pick any color."));
        y_ += kRow;
        pick(T(L"Cỡ cửa sổ", L"Window size"), kZoom, 88);
        about(T(L"Phóng to chữ và nút trong các cửa sổ của LTAKey. Có hiệu lực khi mở lại cửa sổ.", L"Enlarges text and buttons in LTAKey's windows. Reopen the window to see it."));
        for (const int z : kZooms) addItem(kZoom, (std::to_wstring(z) + L"%").c_str());

        rows(0, T(L"Dữ liệu của bạn", L"Your data"), 1);
        act(T(L"Cài đặt, gõ tắt, ứng dụng", L"Settings, macros, apps"), T(L"Mở thư mục", L"Open folder"), kFolder, 100);
        about(T(L"Mở thư mục chứa LTAKey.exe, settings.ini, macro.txt và apps.txt. Chép các file này để sao lưu.",
                L"Opens the folder with LTAKey.exe, settings.ini, macro.txt and apps.txt. Copy these files to back them up."));

        rows(1, T(L"Biểu tượng khay và ô V/E", L"Tray icon and V/E popup"), 3);
        flag(&Settings::trayOutline);
        trayRow(0, T(L"Tiếng Việt", L"Vietnamese"), kLetterV, kOutlineV);
        trayRow(1, T(L"Tiếng Anh", L"English"), kLetterE, kOutlineE);
    }
    void trayRow(int i, const wchar_t* text, int letter, int outline) {
        iconBox_[i] = on(add(L"STATIC", L"", SS_ICON | SS_REALSIZECONTROL, -1, left_ + kPad, y_ + 4, 22, 22));
        const DWORD style = SS_NOPREFIX | SS_CENTERIMAGE;
        on(add(L"STATIC", text, style, -1, left_ + kPad + 30, y_ + 1, 76, kRow - 2));
        on(add(L"STATIC", T(L"Chữ", L"Letter"), style | SS_RIGHT, -1, end_ - 166, y_ + 1, 40, kRow - 2));
        on(swatch(T(L"Màu chữ", L"Letter color"), letter, end_ - 120, y_ + 5, 34, 20, 0, false));
        outlineParts_[i * 2] = on(add(L"STATIC", T(L"Viền", L"Outline"), style | SS_RIGHT, -1, end_ - 84, y_ + 1, 44, kRow - 2));
        outlineParts_[i * 2 + 1] = on(swatch(T(L"Màu viền", L"Outline color"), outline, end_ - 34, y_ + 5, 34, 20, 0, false));
        about(T(L"Bấm vào ô màu để đổi màu chữ và màu viền. Màu viền cũng là màu nền của ô V/E hiện lên khi chuyển chế độ.",
                L"Click a color to change the letter and the outline. The outline color is also the background of the V/E popup."));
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
        setChosen(kAccent, kAccentCount, chosen);
        setChosen(kThemeMode, 3, settings_.themeMode);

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

    void buildAbout() {
        begin(kAbout);
        rows(0, L"LTAKey", 4);
        HWND logo = on(add(L"STATIC", L"", SS_ICON | SS_REALSIZECONTROL, -1, left_ + kPad, y_ + 5, 48, 48));
        SendMessageW(logo, STM_SETICON, reinterpret_cast<WPARAM>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), IMAGE_ICON, px(48), px(48), LR_SHARED)), 0);
        const int text = left_ + kPad + 60;
        SendMessageW(on(add(L"STATIC", T(L"Phiên bản " LTAKEY_WIDE(LTAKEY_VERSION), L"Version " LTAKEY_WIDE(LTAKEY_VERSION)), SS_NOPREFIX, -1, text, y_ + 10, kInner - 60, 19)),
                     WM_SETFONT, reinterpret_cast<WPARAM>(bold_), FALSE);
        on(add(L"STATIC", T(L"Bộ gõ tiếng Việt của LTA", L"Vietnamese input method by LTA"), SS_NOPREFIX, -1, text, y_ + 31, kInner - 60, 19));
        y_ += 2 * kRow;
        act(T(L"Giấy phép GPL, miễn phí", L"Free software (GPL)"), T(L"Giấy phép", L"License"), kLicense);
        about(T(L"Phần mềm tự do GPL-2.0-or-later, không kèm bảo hành.", L"Free software under GPL-2.0-or-later, with no warranty."));
        const wchar_t* page = T(L"Mở trang", L"Open page");
        if (packaged()) {   // Store tự cập nhật, và yêu cầu có chính sách riêng tư cùng chỗ báo nội dung AI
            act(T(L"Chính sách riêng tư", L"Privacy policy"), page, kPrivacyPage);
            about(T(L"LTAKey dùng dữ liệu nào, gửi cho ai và cách tắt. Mở trong trình duyệt.", L"What data LTAKey uses, who receives it and how to turn that off. Opens in your browser."));
            rows(1, T(L"Cập nhật và hỗ trợ", L"Updates and support"), 3);
            name(T(L"Microsoft Store tự cập nhật LTAKey.", L"Microsoft Store keeps LTAKey up to date."), kInner);
            y_ += kRow;
            act(T(L"Báo lỗi, nội dung AI", L"Report a problem or AI content"), page, kReport);
            about(T(L"Báo lỗi của LTAKey, hoặc gợi ý không phù hợp do AI tạo ra. Mở trang công khai trên GitHub, cần tài khoản GitHub. Đừng dán nội dung riêng tư hay API key.",
                    L"Report a problem in LTAKey or an inappropriate suggestion made by the AI. Opens a public GitHub page and needs a GitHub account. Do not paste private text or your API key."));
            act(T(L"Mã nguồn", L"Source code"), page, kSource);
            about(T(L"Mã nguồn đầy đủ của LTAKey trên GitHub.", L"LTAKey's full source code on GitHub."));
        } else {
        act(T(L"Các bản đã phát hành", L"All releases"), page, kReleases);
        about(T(L"Mở trang phát hành của LTAKey trên GitHub.", L"Opens LTAKey's releases page on GitHub."));
        rows(1, T(L"Cập nhật", L"Updates"), 4);
        updateLabel_ = on(add(L"STATIC", L"", SS_NOPREFIX, -1, left_ + kPad, y_ + 5, kInner, 2 * kRow - 8));
        y_ += 2 * kRow;
        on(button(L"", kCheckUpdate, left_ + kPad, y_ + 1, 134, false, 28));
        tip(on(button(L"", kInstallUpdate, end_ - 134, y_ + 1, 134, true, 28)), updateTip());
        tip(kCheckUpdate, T(L"Hỏi GitHub số phiên bản mới nhất. Không gửi thông tin nào về bạn.", L"Asks GitHub for the latest version number. Nothing about you is sent."));
        y_ += kRow;
        flag(&Settings::autoUpdate);
        }

        box(0, T(L"Ghi công và riêng tư", L"Credits and privacy"), kHead + 3 * 24 + 8, true);
        const wchar_t* credits[] = {T(L"Engine gõ: ukengine của UniKey, tác giả Phạm Kim Long", L"Typing engine: ukengine from UniKey, by Pham Kim Long"),
                                    T(L"Từ điển chính tả: danh sách từ của Hồ Ngọc Đức", L"Spelling dictionary: word list by Ho Ngoc Duc"),
                                    T(L"Chữ bạn gõ không bị ghi lại. Văn bản chỉ tới AI khi bạn bấm nút hoặc bật AI soát lỗi khi gõ.",
                                      L"What you type is never recorded. Text goes to the AI only when you use or turn on AI checking.")};
        for (const wchar_t* c : credits) {
            on(add(L"STATIC", c, SS_NOPREFIX | SS_CENTERIMAGE | SS_ENDELLIPSIS, -1, left_ + kPad, y_, kWide - 2 * kPad, 22));
            y_ += 24;
        }
    }
    static const wchar_t* updateTip() {
        return T(L"Tải trình cài đặt từ GitHub, kiểm tra chữ ký, cài đè rồi mở lại LTAKey. Cài đặt của bạn được giữ nguyên. Bản portable thì mở trang tải về.",
                 L"Downloads the installer from GitHub, checks its signature, installs over this version and reopens LTAKey. Your settings are kept. The portable version opens the download page.");
    }
    void showUpdate() {
        const UpdateState& u = updateState();
        const std::wstring version = versionText(u.version);
        const bool busy = u.kind == UpdateState::Checking || u.kind == UpdateState::Downloading || u.kind == UpdateState::Installing, found = u.version != 0;
        std::wstring status, shortly = T(L"Có bản ", L"Version ") + version;
        switch (u.kind) {
            case UpdateState::Unknown: status = T(L"Chưa kiểm tra lần nào.", L"Not checked yet."); break;
            case UpdateState::Checking: status = T(L"Đang hỏi GitHub...", L"Asking GitHub..."); break;
            case UpdateState::NoRelease: status = T(L"Chưa có bản nào được phát hành công khai trên GitHub.", L"No public release on GitHub yet."); break;
            case UpdateState::Latest: status = T(L"Bạn đang dùng bản mới nhất.", L"You have the latest version."); break;
            case UpdateState::Available:
                status = T(L"Có LTAKey ", L"LTAKey ") + version + T(L". Cài đặt của bạn sẽ được giữ nguyên.", L" is available. Your settings are kept.");
                break;
            case UpdateState::Downloading:
                status = T(L"Đang tải và kiểm tra LTAKey ", L"Downloading and checking LTAKey ") + version + L"...";
                shortly = T(L"Đang tải...", L"Downloading...");
                break;
            case UpdateState::Installing: status = shortly = T(L"Đang cài...", L"Installing..."); break;
            case UpdateState::CheckFailed: status = T(L"Không hỏi được GitHub. Hãy kiểm tra kết nối mạng rồi thử lại.", L"Could not reach GitHub. Check your connection and try again."); break;
            case UpdateState::DownloadFailed:
                status = T(L"Chưa tải hoặc chưa chạy được trình cài đặt. Hãy thử lại.", L"The installer could not be downloaded or started. Try again.");
                shortly = T(L"Chưa tải được", L"Download failed");
                break;
            case UpdateState::Rejected:
                status = T(L"File tải về không đúng chữ ký của LTAKey nên không cài.", L"The download is not signed by LTAKey, so it was not installed.");
                shortly = T(L"File không đúng", L"Bad download");
                break;
        }
        SetWindowTextW(updateLabel_, status.c_str());
        SetWindowTextW(item(kCheckUpdate), u.kind == UpdateState::Checking ? T(L"Đang kiểm tra...", L"Checking...") : T(L"Kiểm tra cập nhật", L"Check for updates"));
        EnableWindow(item(kCheckUpdate), !busy);
        const wchar_t* verb = !canInstallUpdate() ? T(L"Mở trang tải", L"Open download page")
            : u.kind == UpdateState::DownloadFailed || u.kind == UpdateState::Rejected ? T(L"Thử lại", L"Try again") : T(L"Cập nhật ngay", L"Update now");
        SetWindowTextW(bannerText_, shortly.c_str());
        for (const int id : {kUpdateNow, kInstallUpdate}) {
            SetWindowTextW(item(id), verb);
            EnableWindow(item(id), !busy);
        }
        ShowWindow(item(kUpdateNow), found ? SW_SHOWNA : SW_HIDE);
        ShowWindow(bannerText_, found ? SW_SHOWNA : SW_HIDE);
        ShowWindow(item(kInstallUpdate), found && page_ == kAbout ? SW_SHOWNA : SW_HIDE);
        setCardShown(banner_, found);
    }
    void installUpdate() {
        // Cập nhật sẽ đóng cửa sổ này
        if (canInstallUpdate() && changed() &&
            MessageBoxW(hwnd_, T(L"Bạn có thay đổi chưa lưu. Cập nhật sẽ đóng LTAKey và bỏ các thay đổi đó. Vẫn cập nhật?",
                                 L"You have unsaved changes. Updating closes LTAKey and discards them. Update anyway?"),
                        L"LTAKey", MB_ICONWARNING | MB_YESNO) != IDYES)
            return;
        actions_.installUpdate();
    }
    bool changed() const {
        const Settings now = collect();   // chỉ gồm các số nguyên
        return memcmp(&now, &before_, sizeof(now)) || checked(kAutostart) != autostartBefore_ || aiEdited();
    }

    // ---- Trang Trợ lý AI. ai_: hãng đang chọn, với key và model đã lưu của hãng đó ----

    void aiStatus(const std::wstring& text) { SetWindowTextW(item(kAiStatus), text.c_str()); }
    void showProvider() {
        const AiProvider& p = aiProviders()[ai_.provider];
        SetWindowTextW(item(kAiKey), L"");
        hint(item(kAiKey), ai_.key.empty() ? T(L"Dán key vào đây", L"Paste your key here") : T(L"Đã lưu một key. Dán key mới để thay", L"A key is saved. Paste a new one to replace it"));
        InvalidateRect(item(kAiKey), nullptr, TRUE);
        SetWindowTextW(item(kAiGetKey), p.free ? T(L"Lấy key miễn phí", L"Get a free key") : T(L"Lấy key", L"Get a key"));
        EnableWindow(item(kAiForget), !ai_.key.empty());
        models_.assign(p.models.begin(), p.models.end());
        showModels(ai_.model);
        const std::wstring recent = ai_.key.empty() || !actions_.aiRecent ? L"" : actions_.aiRecent();
        aiStatus(recent.empty() ? T(p.noteVi, p.noteEn) : recent);
    }
    void showModels(const std::wstring& chosen) {
        SendMessageW(item(kAiModel), CB_RESETCONTENT, 0, 0);
        auto at = std::find(models_.begin(), models_.end(), chosen);
        if (at == models_.end()) at = models_.insert(models_.begin(), chosen);
        for (const std::wstring& m : models_) addItem(kAiModel, m.c_str());
        select(kAiModel, static_cast<int>(at - models_.begin()));
    }
    // Lấy từ các ô. Trả về false nếu key chưa dùng được, đã báo cho người dùng.
    bool collectAi(AiConfig& c, bool needKey) {
        c = ai_;
        c.model = models_[selected(kAiModel)];
        c.grammar = selected(kAiLevel) == 1;
        std::wstring typed = text(kAiKey);
        while (!typed.empty() && typed.back() <= L' ') typed.pop_back();
        while (!typed.empty() && typed.front() <= L' ') typed.erase(0, 1);
        if (!typed.empty()) c.key = typed;
        if (typed.empty() ? !needKey || !c.key.empty() : aiKeyLooksValid(typed)) return true;
        if (page_ != kAi) showPage(kAi);
        warn(typed.empty() ? T(L"Hãy dán API key trước.", L"Paste an API key first.")
                           : T(L"Đây không giống một API key. Hãy chép lại cả key, không có dấu cách.",
                               L"This does not look like an API key. Copy the whole key again, without spaces."));
        SetFocus(item(kAiKey));
        return false;
    }
    bool aiEdited() const {
        const AiConfig old = loadAiConfig();
        return old.provider != ai_.provider || old.model != models_[selected(kAiModel)] || old.grammar != (selected(kAiLevel) == 1) || GetWindowTextLengthW(item(kAiKey));
    }
    bool saveAi(const AiConfig& c) {
        if (!saveAiConfig(c)) {
            warn(T(L"Không lưu được file ai.ini.", L"Could not save ai.ini."));
            return false;
        }
        ai_ = c;
        actions_.aiChanged();
        return true;
    }
    void stopTest() {
        job_.reset();
        EnableWindow(item(kAiTest), TRUE);
    }
    void testAi() {
        if (!collectAi(testing_, true)) return;
        job_ = startAiKeyTest(hwnd_, kPosted, testing_);
        if (!job_) return warn(T(L"Không bắt đầu được, hãy thử lại.", L"Could not start, try again."));
        EnableWindow(item(kAiTest), FALSE);
        aiStatus(T(L"Đang hỏi máy chủ...", L"Asking the server..."));
    }
    void posted(WPARAM, LPARAM) override {
        if (!job_ || !job_->done) return;
        const std::shared_ptr<AiJob> job = job_;
        stopTest();
        const std::wstring model = testing_.model;
        const bool known = job->models.empty() || std::find(job->models.begin(), job->models.end(), model) != job->models.end();
        if (!job->models.empty()) {
            models_ = job->models;
            showModels(model);
        }
        if (job->reply.status != vk::AiStatus::Ok) {
            aiStatus(job->models.empty() ? L"" : T(L"Key đúng, nhưng AI chưa soát được câu thử. Hãy chọn model khác rồi thử lại.",
                                                   L"The key is right, but the AI could not check the sample. Choose another model and test again."));
            return warn(aiErrorText(job->reply, testing_.provider));
        }
        if (!saveAi(testing_)) return;
        SetWindowTextW(item(kAiKey), L"");
        hint(item(kAiKey), T(L"Đã lưu một key. Dán key mới để thay", L"A key is saved. Paste a new one to replace it"));
        InvalidateRect(item(kAiKey), nullptr, TRUE);
        EnableWindow(item(kAiForget), TRUE);
        const std::wstring seconds = std::to_wstring(job->ms / 1000) + T(L",", L".") + std::to_wstring(job->ms / 100 % 10);
        const bool right = std::any_of(job->reply.fixes.begin(), job->reply.fixes.end(), [](const vk::AiFix& f) { return f.right.find(u"giành") != std::u16string::npos; });
        std::wstring done = right ? T(L"Kết nối tốt, đã lưu. AI sửa đúng câu thử sau ", L"Connected and saved. The AI fixed the sample in ") + seconds + T(L" giây.", L" seconds.")
                                  : T(L"Kết nối được, đã lưu. AI trả lời sau ", L"Connected and saved. The AI answered in ") + seconds +
                                        T(L" giây nhưng bỏ sót lỗi trong câu thử. Model khác có thể tốt hơn.", L" seconds but missed the sample mistake. Another model may do better.");
        if (!known) done += T(L" Model đang chọn không có trong danh sách của tài khoản, nên chọn model khác.", L" The chosen model is not in your account's list, so choose another one.");
        else if (!checked(liveCheck())) done += T(L" Hãy bật \"AI soát lỗi khi đang gõ\" bên dưới rồi bấm Lưu.", L" Turn on \"AI checks as you type\" below, then click Save.");
        aiStatus(done);
    }
    static int liveCheck() {   // số của công tắc "AI soát lỗi khi đang gõ"
        for (int i = 0; i < static_cast<int>(std::size(kChecks)); ++i)
            if (kChecks[i].member == &Settings::aiLive) return kCheck + i;
        return 0;
    }
    void changeProvider() {
        stopTest();
        ai_ = loadAiConfig(selected(kAiProvider));
        showProvider();
    }
    void forgetKey() {
        AiConfig c = loadAiConfig(ai_.provider);
        c.key.clear();
        SetFocus(item(kAiKey));
        if (!saveAi(c)) return;
        showProvider();
        aiStatus(T(L"Đã xoá key khỏi máy này. Muốn huỷ hẳn key, hãy xoá nó trên trang của dịch vụ.",
                   L"The key was deleted from this computer. To revoke it, delete it on the provider's site."));
    }

    void help() override {
        const Guide topics[kPages] = {Guide::Typing, Guide::Apps, Guide::Ai, Guide::Start, Guide::Privacy};
        showGuide(topics[page_]);
    }
    void openData(const wchar_t* file) {
        std::wstring path = !wcscmp(file, L"LICENSE.txt") ? programPath(file) : dataPath(file);
        // Bản tự build không có LICENSE.txt: mở thư mục
        if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) path = dataPath(L"");
        ShellExecuteW(hwnd_, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }

    // Hàng ngay dưới Cơ chế: chọn IME thì có nút cài hoặc cập nhật, chọn Hook thì chỉ nhắc khi có việc cần làm
    void showIme() {
        if (packaged()) return;
        const bool ime = chosen(kMechanism, 2) != 0, installed = actions_.imeInstalled(), outdated = installed && actions_.imeOutdated();
        const bool setup = ime || outdated;
        SetWindowTextW(imeLabel_, outdated ? T(L"IME là bản cũ", L"IME is outdated") : installed ? T(L"IME đã cài", L"IME installed")
                                  : ime ? T(L"Chưa cài IME", L"IME not installed") : T(L"Dùng ngay, không cần cài", L"Works without installing"));
        SetWindowTextW(item(kInstallIme), outdated ? T(L"Cập nhật IME", L"Update IME") : installed ? T(L"Cài lại IME", L"Reinstall IME") : T(L"Cài IME", L"Install IME"));
        setPrimary(kInstallIme, outdated || !installed);
        // Chữ dài khi không có nút nào
        RECT r;
        GetWindowRect(imeLabel_, &r);
        SetWindowPos(imeLabel_, nullptr, 0, 0, px(setup ? kInner - 160 : installed ? kInner - 60 : kInner), r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        const bool here = page_ == kTyping;
        ShowWindow(item(kInstallIme), here && setup ? SW_SHOWNA : SW_HIDE);
        ShowWindow(item(kUninstallIme), here && installed ? SW_SHOWNA : SW_HIDE);
    }

    void setupIme(bool install) {
        const bool update = install && actions_.imeOutdated();
        std::wstring error = actions_.setupIme(hwnd_, install);
        if (!install && !actions_.imeInstalled()) {
            settings_.mechanism = 0;
            setChosen(kMechanism, 2, 0);
        }
        showIme();
        SetForegroundWindow(hwnd_);
        if (!error.empty()) warn(error);
        else if (install)
            MessageBoxW(hwnd_, update ? imeUpdatedText() : T(L"Đã cài IME. Bấm Lưu để bắt đầu dùng.\nỨng dụng đang mở có thể phải mở lại mới dùng được.",
                                 L"The IME is installed. Click Save to start using it.\nApps that are already open may need to be restarted."),
                        L"LTAKey", MB_ICONINFORMATION);
    }

    void load() {
        setChosen(kMechanism, 2, settings_.mechanism);
        setChosen(kTone, 2, settings_.modernTone);
        setChosen(kLanguage, 2, settings_.englishUi);
        if (!packaged()) setKey(kMechanismKey, settings_.mechanismKey);
        select(kZoom, settings_.zoom);
        select(kCharset, settings_.charset);
        select(kMethod, settings_.method);
        setKey(kHotkey, settings_.hotkey);
        setKey(kSpellKey, settings_.spellKey);
        setKey(kAiKeys, settings_.aiKey);
        setKey(kRestoreKey, settings_.restoreKey);
        select(kF4Charset, settings_.f4Charset);
        select(kPopupPosition, settings_.popupPosition);
        for (int i = 0; i < 4; ++i) setCheck(kModifier + i, settings_.fnModifiers >> i & 1);
        for (int i = 0; i < 12; ++i) setCheck(kFn + i, settings_.fnKeys >> i & 1);
        for (int i = 0; i < static_cast<int>(std::size(kChecks)); ++i)
            setCheck(kCheck + i, settings_.*kChecks[i].member != 0);
        setCheck(kAutostart, autostart_);
        showLook();
        showIme();
        showKeyMapButton();
    }

    Settings collect() const {
        Settings s = settings_;
        s.charset = selected(kCharset);
        s.method = selected(kMethod);
        s.mechanism = chosen(kMechanism, 2);
        s.modernTone = chosen(kTone, 2);
        s.englishUi = chosen(kLanguage, 2);
        if (!packaged()) s.mechanismKey = keyOf(kMechanismKey);
        s.hotkey = keyOf(kHotkey);
        s.spellKey = keyOf(kSpellKey);
        s.aiKey = keyOf(kAiKeys);
        s.restoreKey = keyOf(kRestoreKey);
        s.zoom = selected(kZoom);
        s.f4Charset = selected(kF4Charset);
        s.popupPosition = selected(kPopupPosition);
        s.fnModifiers = s.fnKeys = 0;
        for (int i = 0; i < 4; ++i) s.fnModifiers |= checked(kModifier + i) << i;
        for (int i = 0; i < 12; ++i) s.fnKeys |= checked(kFn + i) << i;
        for (int i = 0; i < static_cast<int>(std::size(kChecks)); ++i)
            if (item(kCheck + i)) s.*kChecks[i].member = checked(kCheck + i);   // mục bị ẩn thì giữ giá trị cũ
        return s;
    }

    // Chỉ cần khi chọn kiểu gõ tự định nghĩa
    void showKeyMapButton() {
        const bool own = selected(kMethod) == 6;
        ShowWindow(item(kEditKeyMap), page_ == kTyping && own ? SW_SHOWNA : SW_HIDE);
    }

    // Tắt viền thì không còn gì để chọn màu viền
    void showOutlineParts() {
        for (HWND h : outlineParts_) ShowWindow(h, page_ == kGeneral && settings_.trayOutline ? SW_SHOWNA : SW_HIDE);
    }

    void showPage(int page) {
        page_ = page;
        for (int p = 0; p < kPages; ++p) {
            setCheck(kNavItem + p, p == page);
            for (HWND h : pages_[p]) ShowWindow(h, p == page ? SW_SHOWNA : SW_HIDE);
        }
        showKeyMapButton();
        showOutlineParts();
        showIme();
        showUpdate();
        RedrawWindow(hwnd_, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
    }

    // Phím tắt trùng nhau, hoặc trùng phím chức năng đang bật
    static std::wstring clashing(const Settings& s) {
        const int keys[] = {s.hotkey, s.mechanismKey, s.spellKey, s.aiKey};
        for (int i = 0; i < 4; ++i)
            for (int k = i + 1; k < 4; ++k)
                if (keys[i] && keys[i] == keys[k]) return hotkeyName(keys[i]);
        const UINT m = (s.fnModifiers & 1 ? MOD_CONTROL : 0) | (s.fnModifiers & 2 ? MOD_SHIFT : 0) | (s.fnModifiers & 4 ? MOD_ALT : 0) |
                       (s.fnModifiers & 8 ? MOD_WIN : 0);
        for (int i = 0; i < 12; ++i)
            for (const int code : keys)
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
        if (id >= kCheck && id < kCheck + static_cast<int>(std::size(kChecks)) && kChecks[id - kCheck].member == &Settings::aiLive) {
            if (!checked(id)) return;
            if (!settings_.aiConsent && !askAiConsent(hwnd_, ai_.provider)) return setCheck(id, false);
            settings_.aiConsent = 1;
            if (ai_.key.empty() && !GetWindowTextLengthW(item(kAiKey))) SetFocus(item(kAiKey));
            return;
        }
        if (id == kMechanism || id == kMechanism + 1) return showIme();
        switch (id) {
            case IDCANCEL: return close();
            case IDOK: {
                const Settings s = collect();
                if (s.fnKeys && !s.fnModifiers)
                    return warn(T(L"Hãy chọn ít nhất một phím Ctrl, Shift, Alt hoặc Win cho các phím chức năng.",
                                  L"Choose at least one of Ctrl, Shift, Alt or Win for the function keys."));
                if (const std::wstring clash = clashing(s); !clash.empty())
                    return warn(clash + T(L" đang được dùng cho hai việc. Hãy chọn phím khác.", L" is used twice. Choose another shortcut."));
                AiConfig c;
                if (!collectAi(c, false) || (aiEdited() && !saveAi(c))) return;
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
            case kInstallIme: return setupIme(true);
            case kUninstallIme: return setupIme(false);
            case kEditMacros: return actions_.editMacros();
            case kEditApps: return actions_.editApps();
            case kEditKeyMap: return actions_.editKeyMap();
            case kCheckUpdate: return actions_.checkUpdate();
            case kUpdateNow:
            case kInstallUpdate: return installUpdate();
            case kReleases: return openReleasesPage();
            case kPrivacyPage: return openProjectPage(L"/blob/main/docs/QUYEN-RIENG-TU.md");
            case kSource: return openProjectPage(L"");
            case kReport: return openProjectPage(L"/issues/new");
            case kLicense: return openData(L"LICENSE.txt");
            case kFolder: return openData(L"");
            case kSpelling: return actions_.checkSpelling();
            case kConverter: return actions_.openConverter();
            case kConvertClipboard: return actions_.convertClipboard();
            case kGuide: return help();
            case kAiProvider:
                if (code == CBN_SELCHANGE && selected(kAiProvider) != ai_.provider) changeProvider();
                return;
            case kAiGetKey: return openWebPage(aiProviders()[ai_.provider].keyPage);
            case kAiTest: return testAi();
            case kAiForget: return forgetKey();
            case kQuit: return actions_.quit();
        }
    }

    Settings settings_, before_;
    bool autostart_, autostartBefore_, saved_ = false;
    SettingsActions actions_;
    AiConfig ai_ = loadAiConfig(), testing_;   // testing_: đang thử, chưa lưu
    std::vector<std::wstring> models_;
    std::shared_ptr<AiJob> job_;
    std::vector<HWND> pages_[kPages];
    HWND imeLabel_ = nullptr, updateLabel_ = nullptr, bannerText_ = nullptr, iconBox_[2]{};
    int banner_ = 0;
    HICON trayIcons_[2]{};
    HWND outlineParts_[4]{};
    int ownAccent_ = RGB(0x5B, 0x6B, 0x8C);
    Page build_ = kTyping;
    int y_ = 0, left_ = 0, end_ = 0, bottom_[2]{};   // vị trí hàng kế tiếp, mép thẻ đang dựng, đáy hai cột
    size_t described_ = 0;   // số ô của trang đang dựng đã có lời giải thích
};
SettingsWindow* SettingsWindow::current = nullptr;

}  // namespace

bool settingsWindowOpen() { return SettingsWindow::current != nullptr; }
void refreshSettingsUpdate() { if (SettingsWindow::current) SettingsWindow::current->refreshUpdate(); }

void showSettingsWindow(HINSTANCE instance, const Settings& s, bool autostart, SettingsActions actions, int page) {
    if (SettingsWindow::current) return SettingsWindow::current->show(page);
    (new SettingsWindow(s, autostart, std::move(actions), page))
        ->open(instance, T(L"LTAKey - Bảng điều khiển", L"LTAKey - Control panel"), 778, 412);
}
