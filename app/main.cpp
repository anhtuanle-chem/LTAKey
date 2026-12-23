// LTAKey: hook bàn phím, chế độ theo ứng dụng, phím tắt và menu khay. Không ghi lại phím đã gõ.
#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <deque>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "ai_check.h"
#include "apps_window.h"
#include "caret.h"
#include "composer.h"
#include "convert_window.h"
#include "chord.h"
#include "guide_window.h"
#include "hotkey.h"
#include "ime_control.h"
#include "inline_text.h"
#include "live_check.h"
#include "macro_window.h"
#include "output.h"
#include "settings.h"
#include "settings_window.h"
#include "store_package.h"
#include "spell_window.h"
#include "spelling.h"
#include "tray.h"
#include "tray_menu.h"
#include "theme.h"
#include "ui.h"
#include "update_check.h"
#include "version.h"

namespace {

constexpr UINT WM_TRAY = WM_APP + 1;
constexpr UINT WM_SHOW_SETTINGS = WM_APP + 2;
constexpr UINT WM_SPELL_HINT = WM_APP + 3;
constexpr UINT WM_UPDATE_REPLY = WM_APP + 4;
constexpr UINT WM_LIVE_REPLY = WM_APP + 5;
constexpr UINT WM_CARET = WM_APP + 6;
constexpr UINT WM_WARM = WM_APP + 7;
constexpr int kHotkeyToggle = 1, kHotkeyMechanism = 2, kHotkeySpell = 3, kHotkeyAi = 4, kHotkeyFn = 20;   // kHotkeyFn + i: phím F(i+1)
constexpr UINT_PTR kGameTimer = 1, kUpdateTimer = 3, kLiveTimer = 4, kOfferTimer = 5, kCaretTimer = 6, kGrabTimer = 7, kHookTimer = 8, kWaitingTimer = 9;
enum Menu : UINT { kMenuToggle = 1, kMenuExit, kMenuSettings, kMenuAppOff, kMenuAppOn, kMenuMacros, kMenuConverter, kMenuIme, kMenuSpelling, kMenuApps, kMenuUpdateIme, kMenuGuide, kMenuNewVersion, kMenuReleases, kMenuConvertClipboard, kMenuFixWord, kMenuAiSettings, kMenuAiLive,
                   kMenuCharset = 100, kMenuMethod = 200, kMenuTone = 300 };

HWND g_window;
HINSTANCE g_instance;
HHOOK g_keyboard, g_mouse;
Tray g_tray;
Settings g_settings;
AppRules g_rules;
SendOptions g_send;             // cách gửi phím cho ứng dụng hiện tại
std::wstring g_app;             // ứng dụng đang gõ, vd. "code.exe"
HWND g_foreground;              // cửa sổ đã xử lý gần nhất
HWND g_appWindow;               // như trên, trừ thanh tác vụ và cửa sổ của LTAKey
bool g_vietnamese = true;       // chế độ chung, cho ứng dụng không có quy tắc riêng
vk::Speller g_speller;
vk::Hint g_offer;               // chỗ sai đang được gợi ý, rỗng nếu không có
bool g_offerFromAi = false, g_acceptOnRelease = false;
vk::Hint g_told;                // lỗi từ điển vừa nhắc, để không nhắc lại khi gõ tiếp
std::shared_ptr<CaretJob> g_caret;   // đang tìm con trỏ để đặt ô nhắc
vk::LiveCheck g_live;           // AI soát khi đang gõ
struct LiveCall {               // một câu hỏi đang chờ AI trả lời
    std::shared_ptr<AiJob> job;
    vk::LiveCheck::Sent sent;
    ULONGLONG at, typedAt;      // lúc gửi, và phím cuối trước khi gửi
    int provider;
    bool paused;                // gửi khi đã ngừng tay
};
std::vector<LiveCall> g_liveCalls;
unsigned g_field = 1;           // đổi mỗi khi có thể đã sang ô khác, xem startAiSpelling
ULONGLONG g_liveLast = 0;       // lần gần nhất dùng kết nối tới hãng AI
int g_liveFails = 0;            // số lần liền nhau máy chủ bận hoặc mất mạng
struct LiveResult { int ms; bool ok; };
std::deque<LiveResult> g_liveResults;   // vài chục lần gần đây, chỉ để hiện tốc độ
HWND g_liveSkipped;             // cửa sổ đã báo là không soát được
bool g_toldNoKey = false;
ULONGLONG g_liveNext = 0;       // chưa gửi trước lúc này
std::deque<ULONGLONG> g_liveSent;   // các lần gửi trong một phút qua
int g_livePace = 0;             // số lần mỗi phút, hạ xuống khi máy chủ báo hết lượt. 0: theo hãng
int g_liveWords = 0;            // số chữ gõ xong từ lần gửi trước
ULONGLONG g_typedAt = 0;        // lúc gõ phím gần nhất
ULONGLONG g_livePaceUntil = 0;  // hết lúc này thì trở lại nhịp của hãng
bool g_liveAgain = false;       // có chữ mới trong lúc chờ
DWORD g_hookAt = 0;             // lần gần nhất Windows gọi hook
std::wstring g_liveRefused;     // key và model đã bị từ chối: thôi gửi tới khi người dùng đổi
bool g_gameRunning = false;
bool g_useHook = true;          // false: IME lo việc gõ, hook chỉ theo dõi phím tắt
ChordTracker g_chord;           // phím chuyển chỉ gồm phím bổ trợ, kiểu Ctrl+Shift
bool g_keysPaused = false;      // cửa sổ cài đặt đang chờ bấm phím tắt mới
std::wstring g_title;           // tiêu đề cửa sổ, chỉ đọc khi ứng dụng có quy tắc theo tiêu đề
AppRule g_rule;                 // quy tắc đang áp dụng
HWINEVENTHOOK g_titleWatch;
DWORD g_titleProcess = 0;
UINT g_taskbarCreated;
std::uint32_t g_toldVersion = 0;   // bản mới đã báo cho người dùng

void foregroundChanged(HWND window);

// Phải tạo muộn (không để biến toàn cục): ukengine có các bảng toàn cục riêng, và C++ không
// bảo đảm chúng được khởi tạo trước biến toàn cục của file này.
vk::Composer& composer() {
    static vk::Composer c;
    return c;
}

// Ở cơ chế IME, DLL trong ứng dụng mới là bên gõ chữ. Bản sao này chạy cùng các phím đó để biết
// vừa gõ từ gì mà nhắc chính tả, nhờ vậy DLL không phải gửi chữ của người dùng đi đâu.
vk::InlineText& shadow() {
    static vk::InlineText t(composer());
    return t;
}

void dropOffer() {
    if (!g_offer) return;
    g_offer = {};
    g_acceptOnRelease = false;
    g_caret = nullptr;
    KillTimer(g_window, kOfferTimer);
    hidePopup();
}

void resetTyping() {
    shadow().abandon();   // xoá cả composer()
    dropOffer();
    g_told = {};
    g_live.reset();
    g_liveWords = 0;
    ++g_field;
}

// Enter, Tab: có thể đã gửi tin hoặc sang ô khác, chữ phía trước không sửa được nữa
void nextField() {
    ++g_field;
    g_live.reset();
    g_liveWords = 0;
}

HKL currentLayout() {
    return GetKeyboardLayout(GetWindowThreadProcessId(GetForegroundWindow(), nullptr));
}

char16_t toChar(const KBDLLHOOKSTRUCT& k) {
    BYTE state[256]{};
    if (down(VK_SHIFT)) state[VK_SHIFT] = 0x80;
    if (GetKeyState(VK_CAPITAL) & 1) state[VK_CAPITAL] = 1;
    wchar_t buf[4]{};
    // cờ 4: không làm thay đổi trạng thái bàn phím của Windows
    int n = ToUnicodeEx(k.vkCode, k.scanCode, state, buf, 4, 4, currentLayout());
    return n == 1 && buf[0] >= 0x20 ? static_cast<char16_t>(buf[0]) : 0;
}

bool layoutBlocked() {
    return g_settings.usLayoutOnly && HIWORD(reinterpret_cast<ULONG_PTR>(currentLayout())) != 0x0409;
}

bool wordEnd(char16_t c) { return c && std::u16string(u" .,;:!?").find(c) != std::u16string::npos; }

// Vừa gõ dấu cách hoặc dấu câu ngay sau một chữ
void hintSpelling(char16_t ch) {
    const std::u16string& recent = composer().recent();
    if (!g_settings.spellHint || !composer().vietnamese || !wordEnd(ch) || recent.size() < 2 || recent.back() != ch ||
        recent[recent.size() - 2] == u' ' || wordEnd(recent[recent.size() - 2]))
        return;
    vk::Hint h;
    // Chữ sai cấu tạo thường đã bị trả về phím gốc, nên phải xét chữ lúc còn dấu
    if (!composer().undone().empty()) {
        h.right = g_speller.meant(recent, composer().undone());
        const size_t space = recent.rfind(u' ', recent.size() - 2);
        h.pos = space == std::u16string::npos ? 0 : space + 1;
        if (!h.right.empty()) h.wrong = recent.substr(h.pos, recent.size() - 1 - h.pos);
    }
    if (!h && !g_speller.checkTail(recent, h.wrong, h.right, &h.pos)) return;
    if ((h.pos == g_told.pos && h.wrong == g_told.wrong) || !vk::hintFits(recent, h)) return;
    g_offer = g_told = h;
    g_offerFromAi = false;
    PostMessageW(g_window, WM_SPELL_HINT, 0, 0);
}

// ---- AI soát khi đang gõ ----

constexpr int kLiveWords = 4;            // đủ ngần này chữ mới thì gửi luôn, không đợi ngừng tay
constexpr ULONGLONG kLivePause = 280;    // lâu hơn thì coi là đã ngừng tay
constexpr ULONGLONG kLiveGap = 600;      // hai lần gửi cách nhau ít nhất ngần này
constexpr ULONGLONG kLiveSlow = 1200;    // chờ lâu hơn thì gửi thêm một câu hỏi song song, để một lần chậm không chặn mọi lần sau
constexpr ULONGLONG kLiveIdle = 45000;   // nghỉ lâu hơn thì kết nối có thể đã đóng, nên mở lại trước

int livePace(const AiProvider& p) {
    if (g_livePace && GetTickCount64() > g_livePaceUntil) g_livePace = 0;
    return g_livePace ? g_livePace : p.pace;
}

// Soát ngay trong lúc gõ: hết câu, hoặc đủ vài chữ mới, hoặc vừa ngừng tay. Kết quả về vẫn dùng được khi đã gõ tiếp,
// vì LiveCheck chỉ đòi phần đã gửi còn nguyên.
void typed(char16_t ch) {
    if (!g_settings.aiLive || !composer().vietnamese) return;
    g_typedAt = GetTickCount64();
    const std::u16string& recent = composer().recent();
    const size_t n = recent.size();
    const bool word = n > 1 && wordEnd(ch) && recent[n - 1] == ch && !wordEnd(recent[n - 2]);
    const bool sentence = word && (ch == u'.' || ch == u'!' || ch == u'?');
    g_liveWords += word;
    if (word && g_typedAt - g_liveLast > kLiveIdle) {   // mở kết nối ngay từ chữ đầu, để câu hỏi đầu khỏi phải chờ
        g_liveLast = g_typedAt;
        PostMessageW(g_window, WM_WARM, 0, 0);
    }
    SetTimer(g_window, kLiveTimer, sentence ? 60 : word && g_liveWords >= kLiveWords ? 15 : word ? 300 : 700, nullptr);
}

void placeOffer(const RECT* caret) {
    g_caret = nullptr;
    KillTimer(g_window, kCaretTimer);
    if (!g_offer) return;
    const std::wstring wrong(g_offer.wrong.begin(), g_offer.wrong.end()), right(g_offer.right.begin(), g_offer.right.end());
    // Ở cơ chế IME, chữ do DLL trong ứng dụng gõ nên LTAKey chỉ nhắc, không sửa thay được
    const std::wstring how = g_useHook ? T(L"     Ctrl+Cách để sửa", L"     Ctrl+Space to fix") : L"";
    showTextPopup(g_instance, (g_offerFromAi ? L"AI:  " : L"") + wrong + L"  \u2192  " + right + how, RGB(0xB0, 0x5A, 0x00), g_settings.popupPosition,
                  g_useHook ? g_window : nullptr, g_useHook ? kMenuFixWord : 0, RGB(255, 255, 255), caret);
    SetTimer(g_window, kOfferTimer, g_useHook ? 9000 : 2500, nullptr);
}

// Ô nhắc nằm ngay dưới chữ đang gõ. Ứng dụng không cho biết con trỏ ở đâu, hoặc trả lời chậm, thì dùng chỗ của ô V/E
void showOffer() {
    if (!g_offer) return;
    g_caret = findCaret(g_window, WM_CARET);
    if (!g_caret) return placeOffer(nullptr);
    SetTimer(g_window, kCaretTimer, 150, nullptr);
}

// Vài chữ về AI, không che lời nhắc đang chờ trả lời
void showStatus(const std::wstring& text, COLORREF color, UINT command = 0) {
    if (!g_offer) showTextPopup(g_instance, text, color, g_settings.popupPosition, command ? g_window : nullptr, command);
}

void nextOffer() {
    if (g_offer) return;
    g_offer = g_live.next(composer().recent());
    g_offerFromAi = true;
    showOffer();
}

void offerExpired() {   // không nhận gợi ý: đừng nhắc lại lỗi này
    KillTimer(g_window, kOfferTimer);
    if (g_offerFromAi) g_live.ignore(g_offer);
    dropOffer();
    nextOffer();
}

void acceptOffer() {
    const vk::Hint h = g_offer;
    dropOffer();
    if (!g_useHook || !vk::hintFits(composer().recent(), h)) return;
    const vk::Edit e = composer().fix(h.pos, h.wrong.size(), h.right);
    if (!e.passThrough) sendEdit(g_window, e, g_send);
    nextOffer();
}

constexpr COLORREF kStatusColor = RGB(0x44, 0x50, 0x5E), kWarnColor = RGB(0xB0, 0x5A, 0x00);

std::wstring liveAccount(const AiConfig& c) { return std::to_wstring(c.provider) + L" " + c.model + L" " + c.key; }

std::wstring secondsText(int ms) { return std::to_wstring(ms / 1000) + T(L",", L".") + std::to_wstring(ms / 100 % 10); }

void warmLive() {
    if (!g_settings.aiLive) return;
    const AiConfig c = loadAiConfig();
    if (!c.key.empty() && liveAccount(c) != g_liveRefused) warmAiConnection(c.provider);
}

void liveTimer() {
    KillTimer(g_window, kLiveTimer);
    if (!g_settings.aiLive || !composer().vietnamese || g_gameRunning) return;
    const ULONGLONG now = GetTickCount64();
    if (!g_liveCalls.empty()) {
        const ULONGLONG waited = now - g_liveCalls.back().at;
        if (g_liveCalls.size() > 1 || waited < kLiveSlow) {   // gửi tiếp ngay khi có trả lời
            g_liveAgain = true;
            if (g_liveCalls.size() == 1) SetTimer(g_window, kLiveTimer, static_cast<UINT>(kLiveSlow - waited) + 20, nullptr);
            return;
        }
    }
    if (now < g_liveNext) {
        SetTimer(g_window, kLiveTimer, static_cast<UINT>(g_liveNext - now) + 20, nullptr);
        return;
    }
    const std::u16string& recent = composer().recent();
    const bool ended = !recent.empty() && (recent.back() == u'.' || recent.back() == u'!' || recent.back() == u'?');
    const bool paused = ended || now - g_typedAt >= kLivePause;
    const AiConfig c = loadAiConfig();
    const int pace = livePace(aiProviders()[c.provider]);
    while (!g_liveSent.empty() && now - g_liveSent.front() >= 60000) g_liveSent.pop_front();
    const int used = static_cast<int>(g_liveSent.size());
    if (!paused && (pace < 8 || used >= pace * 2 / 3)) {   // chừa lượt cho lúc ngừng tay, kẻo gõ nhanh là hết lượt rồi im cả phút
        SetTimer(g_window, kLiveTimer, 300, nullptr);
        return;
    }
    if (used >= pace) {
        SetTimer(g_window, kLiveTimer, static_cast<UINT>(60000 - (now - g_liveSent.front())) + 20, nullptr);
        return;
    }
    if (c.key.empty()) {
        if (g_live.passage(recent, paused).empty()) return;
        if (!g_toldNoKey) showStatus(T(L"AI chưa soát được vì chưa có API key. Bấm vào đây để nhập.", L"AI checking needs an API key. Click here to enter it."), kWarnColor, kMenuAiSettings);
        g_toldNoKey = true;
        return;
    }
    if (liveAccount(c) == g_liveRefused) return;
    const std::u16string text = g_live.passage(recent, paused);
    if (text.empty()) return;
    LiveCall call{startAiSpelling(g_window, WM_LIVE_REPLY, c, text, g_settings.modernTone != 0, true, g_field), g_live.sent(), now, g_typedAt, c.provider, paused};
    if (!call.job) return;
    g_liveCalls.push_back(std::move(call));
    g_liveNext = now + kLiveGap;
    g_liveLast = now;
    g_liveSent.push_back(now);
    g_liveWords = 0;
    g_liveAgain = false;
    if (g_settings.aiStatus && paused) SetTimer(g_window, kWaitingTimer, 800, nullptr);
}

// Đã ngừng tay mà AI chưa trả lời: cho biết là đang soát
void liveWaiting() {
    KillTimer(g_window, kWaitingTimer);
    if (g_settings.aiStatus && !g_liveCalls.empty() && g_liveCalls.back().typedAt == g_typedAt) showStatus(T(L"AI đang soát...", L"AI is checking..."), kStatusColor);
}

void takeReply(const LiveCall& call) {
    AiJob& job = *call.job;
    const bool stillPaused = call.paused && call.typedAt == g_typedAt;   // đang gõ tiếp thì chỉ báo khi có lỗi, để ô trạng thái khỏi nhấp nháy
    if (job.skipped) {
        if (g_settings.aiStatus && g_liveSkipped != g_foreground)
            showStatus(T(L"AI không soát ở ô này: ô mật khẩu, hoặc ứng dụng không cho biết đó là ô gì.", L"AI skips this box: it is a password box, or the app does not say what it is."), kStatusColor);
        g_liveSkipped = g_foreground;
        return;
    }
    using S = vk::AiStatus;
    g_liveResults.push_back({job.ms, job.reply.status == S::Ok});
    if (g_liveResults.size() > 20) g_liveResults.pop_front();
    std::vector<vk::AiFix>& fixes = job.reply.fixes;
    switch (job.reply.status) {
        case S::Ok: {
            g_liveFails = 0;
            fixes.erase(std::remove_if(fixes.begin(), fixes.end(), [&](const vk::AiFix& f) {
                return g_speller.accepts(f.wrong) || g_live.ignores(f.wrong) || f.wrong.size() > 40 || f.right.size() > 60 || call.sent.text.find(f.wrong) == std::u16string::npos;
            }), fixes.end());
            const bool before = !!g_offer;
            g_live.answered(composer().recent(), call.sent, fixes);
            nextOffer();
            if (g_offer || before || (fixes.empty() && !(g_settings.aiStatus && stillPaused))) return;
            if (fixes.empty())
                return showStatus(T(L"AI không thấy lỗi  \u00B7  ", L"AI found no mistakes  \u00B7  ") + secondsText(job.ms) + T(L" giây", L" s"), RGB(0x1B, 0x7A, 0x3D));
            // Người dùng đã gửi tin hoặc sang chỗ khác: không sửa thay được nữa nhưng vẫn cho biết. Còn ở chỗ cũ thì chữ đó vừa được sửa
            if (call.sent.place == g_live.place()) return;
            const vk::AiFix& f = fixes.front();
            return showStatus(L"AI:  " + std::wstring(f.wrong.begin(), f.wrong.end()) + L"  \u2192  " + std::wstring(f.right.begin(), f.right.end()), kWarnColor);
        }
        case S::TooMany: {
            if (!job.reply.daily) {   // gửi thưa hơn trong vài phút
                g_livePace = (std::max)(4, livePace(aiProviders()[call.provider]) * 2 / 3);
                g_livePaceUntil = GetTickCount64() + 180000;
            }
            const int wait = job.reply.daily ? 1800 : job.reply.waitSeconds ? (std::min)((std::max)(job.reply.waitSeconds + 1, 3), 120) : 30;
            g_liveNext = GetTickCount64() + wait * 1000ULL;
            return showStatus(aiErrorShort(job.reply, call.provider), kWarnColor);
        }
        case S::NoConnection: case S::Busy:   // thường chỉ thoáng qua: thử lại sớm, hỏng liền mấy lần mới nghỉ lâu và báo
            g_liveNext = GetTickCount64() + (std::min)(1000 << (std::min)(++g_liveFails, 5), 30000);
            g_live.retry();
            g_liveAgain = true;
            if (g_liveFails == 3) showStatus(aiErrorShort(job.reply, call.provider), kWarnColor);
            return;
        case S::BadKey: case S::NoMoney: case S::NotAllowed: case S::NoModel: case S::Other:
            g_liveRefused = liveAccount(loadAiConfig());
            return showStatus(aiErrorShort(job.reply, call.provider) + T(L". Đã thôi soát, bấm vào đây để xem lại key.", L". Checking stopped. Click here to review the key."),
                              kWarnColor, kMenuAiSettings);
        default:
            if (g_settings.aiStatus) showStatus(aiErrorShort(job.reply, call.provider), kStatusColor);
            return;
    }
}

void liveReply() {
    if (!g_settings.aiLive) g_liveCalls.clear();   // vừa tắt trong cửa sổ cài đặt
    for (size_t i = 0; i < g_liveCalls.size();) {
        if (!g_liveCalls[i].job->done) {
            ++i;
            continue;
        }
        const LiveCall call = std::move(g_liveCalls[i]);
        g_liveCalls.erase(g_liveCalls.begin() + i);
        takeReply(call);
        g_liveLast = GetTickCount64();
    }
    if (g_liveAgain) SetTimer(g_window, kLiveTimer, 20, nullptr);
}

// Một dòng cho mục Trợ lý AI
std::wstring liveSummary() {
    int total = 0, slowest = 0, good = 0;
    for (const LiveResult& r : g_liveResults)
        if (r.ok) {
            total += r.ms;
            slowest = (std::max)(slowest, r.ms);
            ++good;
        }
    if (g_liveResults.empty()) return {};
    const int bad = static_cast<int>(g_liveResults.size()) - good;
    std::wstring s = std::to_wstring(g_liveResults.size()) + T(L" lần soát gần đây khi gõ: ", L" recent checks while typing: ");
    if (good) s += T(L"trung bình ", L"average ") + secondsText(total / good) + T(L" giây, chậm nhất ", L" s, slowest ") + secondsText(slowest) + T(L" giây", L" s");
    if (bad) s += (good ? L", " : L"") + std::to_wstring(bad) + T(L" lần không được", L" failed");
    return s + L".";
}

// Vừa lưu key, model hoặc hãng khác: bỏ các lần nghỉ và từ chối cũ
void aiChanged() {
    g_liveRefused.clear();
    g_toldNoKey = false;
    g_liveNext = 0;
    g_livePace = 0;
    g_liveFails = 0;
    g_liveLast = 0;   // mở kết nối tới hãng mới ở chữ kế tiếp
    g_liveSkipped = nullptr;
    refreshSpellWindow();
}

// Cơ chế IME: chỉ theo dõi, không chặn hay gửi phím nào. Thứ tự các bước giống process() trong DLL.
void followKey(const KBDLLHOOKSTRUCT& k) {
    if ((!g_settings.spellHint && !g_settings.aiLive) || !composer().vietnamese || g_gameRunning ||
        down(VK_CONTROL) || down(VK_MENU) || down(VK_LWIN) || down(VK_RWIN)) return resetTyping();
    if (g_settings.restoreKey && k.vkCode == hotkeyKey(g_settings.restoreKey)) shadow().restore();
    else if (k.vkCode == VK_BACK) {
        g_told = {};
        shadow().backspace();
    }
    else if (k.vkCode == VK_RETURN || k.vkCode == VK_TAB) {
        nextField();
        shadow().delimiter(k.vkCode == VK_RETURN);
    }
    else if (char16_t ch = toChar(k)) {
        shadow().key(ch);
        hintSpelling(ch);
        typed(ch);
    } else {
        resetTyping();
    }
}

// Trả về true nếu chặn phím gốc
bool handleKey(const KBDLLHOOKSTRUCT& k) {
    if (g_keysPaused) return false;
    switch (k.vkCode) {
        case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT: case VK_CAPITAL:
            return false;
    }
    // Sự kiện đổi cửa sổ có thể đến trễ, nên kiểm tra ngay trước khi xử lý phím
    foregroundChanged(GetForegroundWindow());
    if (!g_useHook) {
        followKey(k);
        return false;
    }
    if (g_offer) {   // Ctrl+dấu cách nhận gợi ý. Sửa khi đã nhả Ctrl, vì Ctrl+Backspace xoá cả từ
        const bool ctrl = k.vkCode == VK_LCONTROL || k.vkCode == VK_RCONTROL || k.vkCode == VK_CONTROL;
        if (ctrl) return false;
        if (k.vkCode == VK_SPACE && down(VK_CONTROL) && !down(VK_SHIFT) && !down(VK_MENU) && !down(VK_LWIN) && !down(VK_RWIN)) {
            g_acceptOnRelease = true;
            return true;
        }
    }
    if (g_gameRunning || layoutBlocked() ||
        down(VK_CONTROL) || down(VK_MENU) || down(VK_LWIN) || down(VK_RWIN)) {
        resetTyping();
        return false;
    }
    if (g_settings.restoreKey && k.vkCode == hotkeyKey(g_settings.restoreKey)) {
        vk::Edit e = composer().restoreWord();
        resetTyping();
        if (e.passThrough) return false;
        sendEdit(g_window, e, g_send);
        return true;
    }
    if (k.vkCode == VK_BACK) {
        g_told = {};
        vk::Edit e = composer().backspace();
        if (e.passThrough) return false;
        sendEdit(g_window, e, g_send);
        return true;
    }
    if (k.vkCode == VK_RETURN || k.vkCode == VK_TAB) {
        nextField();
        vk::Edit e = composer().delimiter(k.vkCode == VK_RETURN);
        if (e.passThrough) return false;
        sendEdit(g_window, e, g_send, e.caret ? 0 : static_cast<WORD>(k.vkCode));
        return true;
    }
    char16_t ch = toChar(k);
    if (!ch) {                 // mũi tên, Home, Delete, F1...
        resetTyping();
        return false;
    }
    vk::Edit e = composer().key(ch);
    hintSpelling(ch);
    typed(ch);
    if (e.passThrough) return false;
    sendEdit(g_window, e, g_send);
    return true;
}

// Phím chuyển chỉ gồm phím bổ trợ (Ctrl+Shift): tính khi nhả ra mà chưa bấm phím nào khác
void trackChord(DWORD vkCode, bool press) {
    const UINT self = modifierOf(vkCode);
    if (!press) {
        const int chord = packHotkey(g_chord.release(self), 0);
        if (!chord || g_keysPaused) return;
        if (chord == g_settings.hotkey) PostMessageW(g_window, WM_HOTKEY, kHotkeyToggle, 0);
        else if (chord == g_settings.mechanismKey) PostMessageW(g_window, WM_HOTKEY, kHotkeyMechanism, 0);
        return;
    }
    // Trạng thái của chính phím này chưa được cập nhật lúc hook chạy
    const UINT held = (down(VK_CONTROL) ? MOD_CONTROL : 0) | (down(VK_SHIFT) ? MOD_SHIFT : 0) | (down(VK_MENU) ? MOD_ALT : 0) |
                      (down(VK_LWIN) || down(VK_RWIN) ? MOD_WIN : 0);
    g_chord.press(held & ~self, self);
}

LRESULT CALLBACK keyboardProc(int code, WPARAM wParam, LPARAM lParam) {
    g_hookAt = GetTickCount();
    if (code == HC_ACTION) {
        const auto& k = *reinterpret_cast<KBDLLHOOKSTRUCT*>(lParam);
        bool press = wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN;
        if (k.dwExtraInfo != kSelfTag) {
            trackChord(k.vkCode, press);
            if (!press && g_acceptOnRelease && modifierOf(k.vkCode) == MOD_CONTROL) {
                g_acceptOnRelease = false;
                PostMessageW(g_window, WM_COMMAND, kMenuFixWord, 0);
            }
            if (press && handleKey(k)) return 1;
        }
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

LRESULT CALLBACK mouseProc(int code, WPARAM wParam, LPARAM lParam) {
    g_hookAt = GetTickCount();
    if (code == HC_ACTION &&
        (wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN || wParam == WM_MBUTTONDOWN) &&
        !popupAt(reinterpret_cast<const MSLLHOOKSTRUCT*>(lParam)->pt)) {   // bấm vào ô gợi ý thì vẫn đang ở chỗ gõ cũ
        resetTyping();
        g_chord.cancel();
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

bool installHooks() {
    if (g_keyboard) UnhookWindowsHookEx(g_keyboard);
    if (g_mouse) UnhookWindowsHookEx(g_mouse);
    g_keyboard = SetWindowsHookExW(WH_KEYBOARD_LL, keyboardProc, g_instance, 0);
    g_mouse = SetWindowsHookExW(WH_MOUSE_LL, mouseProc, g_instance, 0);
    return g_keyboard != nullptr;
}

// Hook trả lời chậm vài lần thì Windows lẳng lặng bỏ nó, và chữ không ra dấu nữa cho tới khi mở lại LTAKey.
// Có phím hay chuột mới mà hook không được gọi thì cài lại.
void watchHooks() {
    LASTINPUTINFO last{sizeof(last)};
    if (!GetLastInputInfo(&last) || static_cast<int>(last.dwTime - g_hookAt) < 1000) return;
    g_hookAt = GetTickCount();
    installHooks();
}

void CALLBACK focusChanged(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD) {
    foregroundChanged(GetForegroundWindow());
}

DWORD processOf(HWND window) {
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    return pid;
}

std::wstring exeName(DWORD pid) {
    std::wstring name;
    if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
        wchar_t path[1024];
        DWORD n = static_cast<DWORD>(std::size(path));
        if (QueryFullProcessImageNameW(p, 0, path, &n)) name = AppRules::normalize(path);
        CloseHandle(p);
    }
    return name;
}

std::wstring appOf(HWND window) {
    DWORD pid = processOf(window);
    std::wstring name = exeName(pid);
    if (name == L"applicationframehost.exe") {
        // Ứng dụng Store nằm trong khung chung: tìm tiến trình thật ở cửa sổ con
        struct Search { DWORD frame, app; } s{pid, 0};
        EnumChildWindows(window, [](HWND child, LPARAM p) -> BOOL {
            auto& search = *reinterpret_cast<Search*>(p);
            DWORD id = processOf(child);
            if (id == search.frame) return TRUE;
            search.app = id;
            return FALSE;
        }, reinterpret_cast<LPARAM>(&s));
        if (s.app) name = exeName(s.app);
    }
    return name;
}

// Thanh tác vụ, khay và cửa sổ của LTAKey không tính là ứng dụng đang gõ
bool isShellOrSelf(HWND window) {
    if (processOf(window) == GetCurrentProcessId()) return true;
    wchar_t cls[64]{};
    GetClassNameW(window, cls, static_cast<int>(std::size(cls)));
    for (const wchar_t* s : {L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd", L"NotifyIconOverflowWindow",
                             L"TopLevelWindowForOverflowXamlIsland"})
        if (!wcscmp(cls, s)) return true;
    return false;
}

// ---- Chế độ và cài đặt đang có hiệu lực ----

void updateTray() {
    bool vi = composer().vietnamese;
    std::wstring tip = vi ? T(L"LTAKey: tiếng Việt", L"LTAKey: Vietnamese") : L"LTAKey: English";
    int charset = static_cast<int>(composer().charset);
    if (charset) tip += std::wstring(L", ") + kCharsets[charset];
    if (g_settings.hotkey) tip += L" (" + hotkeyName(g_settings.hotkey) + L")";
    const int outline = vi ? g_settings.outlineV : g_settings.outlineE;
    g_tray.update(vi, static_cast<COLORREF>(vi ? g_settings.letterV : g_settings.letterE),
                  g_settings.trayOutline ? static_cast<COLORREF>(outline) : CLR_INVALID, tip);
}

void notify(const std::wstring& text) {
    if (g_settings.notify) g_tray.notify(text);
}

AppRule currentRule() {
    if (g_settings.specialCases) return g_rules.find(g_app, g_title);
    return AppRule{g_settings.rememberPerApp ? g_rules.find(g_app).mode : AppMode::Default};   // chỉ phần nhớ chế độ V/E
}

bool titleRules() { return g_settings.specialCases && !g_app.empty() && g_rules.usesTitles(g_app); }

void readTitle() {
    wchar_t text[512] = L"";
    // Tiêu đề do Windows giữ sẵn, đọc không phải chờ ứng dụng trả lời
    if (titleRules() && g_appWindow) InternalGetWindowText(g_appWindow, text, static_cast<int>(std::size(text)));
    g_title = text;
}

void applySettings();
void titleChanged() {
    readTitle();
    // Nhiều ứng dụng đổi tiêu đề khi đang gõ, chỉ làm lại khi quy tắc thật sự khác
    if (!(currentRule() == g_rule)) applySettings();
}

// Đổi thẻ trong trình duyệt không đổi cửa sổ, nên phải theo dõi tiêu đề của ứng dụng đang dùng
void watchTitle() {
    DWORD pid = 0;
    if (titleRules() && g_appWindow) GetWindowThreadProcessId(g_appWindow, &pid);
    if (pid == g_titleProcess) return;
    if (g_titleWatch) UnhookWinEvent(g_titleWatch);
    g_titleProcess = pid;
    g_titleWatch = !pid ? nullptr : SetWinEventHook(EVENT_OBJECT_NAMECHANGE, EVENT_OBJECT_NAMECHANGE, nullptr,
        [](HWINEVENTHOOK, DWORD, HWND window, LONG object, LONG, DWORD, DWORD) {
            if (window == g_appWindow && object == OBJID_WINDOW) titleChanged();
        }, pid, 0, WINEVENT_OUTOFCONTEXT);
}

void publishIme() {
    if (!g_settings.mechanism && !imeInstalled()) return;
    const vk::Composer& c = composer();
    AppRule rule = g_settings.specialCases ? currentRule() : AppRule{};
    ImeState s;
    s.on = !g_useHook && c.vietnamese && !g_gameRunning;
    s.method = rule.method >= 0 ? rule.method : g_settings.method;
    s.charset = static_cast<DWORD>(c.charset);
    s.freeMarking = g_settings.freeMarking;
    s.modernTone = g_settings.modernTone;
    s.spellCheck = g_settings.spellCheck;
    s.autoRestore = g_settings.autoRestore;
    s.foreignConsonants = g_settings.foreignConsonants;
    s.macros = c.macrosEnabled;
    s.autoCapitalize = c.autoCapitalize;
    s.restoreKey = hotkeyKey(g_settings.restoreKey);
    publishImeState(s);
}

bool needsSuggestFix() {
    for (const wchar_t* app : {L"chrome.exe", L"msedge.exe", L"firefox.exe", L"brave.exe", L"opera.exe",
                               L"vivaldi.exe", L"browser.exe", L"excel.exe"})   // browser.exe: Cốc Cốc
        if (g_app == app) return true;
    return false;
}

// Tính lại mọi thứ từ cài đặt chung và quy tắc của ứng dụng hiện tại
void applySettings() {
    readTitle();
    watchTitle();
    const AppRule rule = currentRule();
    g_rule = rule;
    g_speller.modernTone = g_settings.modernTone != 0;
    vk::Composer& c = composer();
    vk::EngineOptions o;
    o.freeMarking = g_settings.freeMarking;
    o.modernTone = g_settings.modernTone;
    o.spellCheck = g_settings.spellCheck;
    o.autoRestore = g_settings.autoRestore;
    o.foreignConsonants = g_settings.foreignConsonants;
    c.engine.setOptions(o);
    c.engine.setMethod(static_cast<vk::InputMethod>(rule.method >= 0 ? rule.method : g_settings.method));
    o.spellCheck = o.autoRestore = false;
    c.loose.setOptions(o);
    c.loose.setMethod(static_cast<vk::InputMethod>(rule.method >= 0 ? rule.method : g_settings.method));
    c.findSlips = g_settings.spellHint != 0;
    c.charset = static_cast<vk::Charset>(rule.charset >= 0 ? rule.charset : g_settings.charset);
    c.macrosEnabled = rule.macros >= 0 ? rule.macros != 0 : g_settings.macrosEnabled != 0;
    c.macrosWhenOff = g_settings.macrosWhenOff;
    c.autoCapitalize = g_settings.autoCapitalize;
    c.vietnamese = rule.mode == AppMode::Default ? g_vietnamese : rule.mode == AppMode::On;
    resetTyping();

    g_send.mode = g_settings.clipboardSend ? SendMode::Clipboard
                  : g_settings.standardSend ? SendMode::Batch : SendMode::Single;
    if (rule.send >= 0) g_send.mode = static_cast<SendMode>(rule.send);
    g_send.macroClipboard = g_settings.macroClipboard;
    g_send.suggestFix = !needsSuggestFix() ? 0 : g_settings.suggestFix2 ? 2 : g_settings.suggestFix1 ? 1 : 0;
    if (rule.suggestFix >= 0) g_send.suggestFix = rule.suggestFix;
    g_useHook = !g_settings.mechanism || rule.engine == 0;
    publishIme();
    updateTray();
}

void foregroundChanged(HWND window) {
    if (!window) return;
    if (window == g_foreground) {
        if (window == g_appWindow && titleRules()) titleChanged();   // tin báo đổi tiêu đề có thể đến trễ hơn phím
        return;
    }
    g_foreground = window;
    resetTyping();
    if (isShellOrSelf(window)) return;
    g_appWindow = window;
    std::wstring app = appOf(window);
    if (app == g_app) {   // cửa sổ khác của cùng ứng dụng: giữ chế độ đang dùng
        if (titleRules()) titleChanged();
        return;
    }
    g_app = app;
    applySettings();
}

void saveRules() {
    if (!writeText(dataPath(L"apps.txt"), g_rules.serialize()))
        notify(T(L"Không ghi được apps.txt.", L"Could not write apps.txt."));
}

// Trong ứng dụng có quy tắc riêng, bật/tắt chỉ có tác dụng tới khi rời ứng dụng đó,
// trừ khi đang bật "Nhớ chế độ V/E theo ứng dụng"
void setVietnamese(bool on) {
    // Quy tắc theo tiêu đề đã định V/E thì chỉ bật/tắt tạm, không nhớ vào quy tắc chung của ứng dụng
    const bool byTitle = titleRules() && currentRule().mode != g_rules.find(g_app).mode;
    if (g_settings.rememberPerApp && !byTitle && !g_app.empty() && !textEditorOpen() && !appsWindowOpen()) {
        g_rules.setMode(g_app, on ? AppMode::On : AppMode::Off);
        saveRules();
    } else if (currentRule().mode == AppMode::Default) {
        g_vietnamese = on;
    }
    composer().vietnamese = on;
    resetTyping();
    publishIme();
    updateTray();
    if (g_settings.popup)
        showModePopup(g_instance, on, static_cast<COLORREF>(on ? g_settings.letterV : g_settings.letterE),
                      static_cast<COLORREF>(on ? g_settings.outlineV : g_settings.outlineE), g_settings.popupPosition);
    if (g_settings.sound) MessageBeep(on ? MB_ICONASTERISK : MB_OK);
}

void toggleRule(AppMode m) {
    g_rules.setMode(g_app, g_rules.find(g_app).mode == m ? AppMode::Default : m);
    applySettings();
    saveRules();
}

// Đổi một mục từ menu hoặc phím tắt. Bỏ qua khi cửa sổ cài đặt đang mở vì nó sẽ ghi đè lúc lưu.
void change(int Settings::*member, int value, const std::wstring& message) {
    if (settingsWindowOpen()) {
        MessageBeep(MB_ICONWARNING);
        return;
    }
    g_settings.*member = value;
    applySettings();
    notify(saveSettings(g_settings) ? message : T(L"Không ghi được settings.ini.", L"Could not write settings.ini."));
}

void toggleSetting(int Settings::*member, const wchar_t* name) {
    bool on = !(g_settings.*member);
    change(member, on, std::wstring(name) + (on ? T(L": bật", L": on") : T(L": tắt", L": off")));
}

// ---- File dữ liệu ----

void loadMacros() {
    std::ifstream in(dataPath(L"macro.txt"), std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    composer().loadMacros(text);
}

std::u16string to16(const std::wstring& s) { return {s.begin(), s.end()}; }

void publishTables() {
    if (g_settings.mechanism || imeInstalled())
        publishImeTables(readText(dataPath(L"macro.txt")), readText(dataPath(L"keymap.txt")));
}

void loadKeyMap() {
    std::wstring text = readText(dataPath(L"keymap.txt"));
    vk::KeyMap map;
    if (text.empty() || vk::parseKeyMap(to16(text), map)) vk::parseKeyMap(vk::defaultKeyMapText(), map);
    composer().engine.setUserKeyMap(map);
    composer().loose.setUserKeyMap(map);
}

std::wstring writeError() {
    return T(L"Không ghi được vào thư mục chứa LTAKey.exe. Hãy chuyển LTAKey sang thư mục khác.",
             L"Could not write next to LTAKey.exe. Move LTAKey to another folder.");
}

std::wstring badLineError(int line) {
    return T(L"Dòng số ", L"Line ") + std::to_wstring(line) + T(L" chưa đúng định dạng.", L" is not valid.");
}

void editMacros() {
    showMacroWindow(g_instance, readText(dataPath(L"macro.txt")), [](const std::wstring& text) -> std::wstring {
        if (!writeText(dataPath(L"macro.txt"), text)) return writeError();
        loadMacros();
        publishTables();
        return {};
    });
}

void applyTheme() {
    setThemeChoice(g_settings.themeMode, g_settings.accentCustom ? static_cast<COLORREF>(g_settings.accentColor) : CLR_INVALID);
    Dialog::rethemeAll();
}

void editAppsText() {
    showTextEditor(g_instance, T(L"Cài đặt riêng theo ứng dụng", L"Per-app settings"),
                   T(L"Mỗi dòng: tên.exe = các mục, cách nhau bằng dấu cách. Ví dụ: winword.exe = on charset=tcvn3\n"
                     L"Theo tiêu đề cửa sổ: chrome.exe \"*Google Docs*;*Gmail*\" = off\n"
                     L"on | off    macro=on|off    send=batch|single|clipboard    engine=hook    fix=off|1|2\n"
                     L"method=telex|telex[]|telexdongian|vni|viqr|telexvni|tudinhnghia\n"
                     L"charset=unicode|tcvn3|vni|viqr|tohop|cp1258|ncr|ncrhex|utf8|viscii|vps|...",
                     L"One per line: name.exe = items separated by spaces. Example: winword.exe = on charset=tcvn3\n"
                     L"By window title: chrome.exe \"*Google Docs*;*Gmail*\" = off\n"
                     L"on | off    macro=on|off    send=batch|single|clipboard    engine=hook    fix=off|1|2\n"
                     L"method=telex|telex[]|telexdongian|vni|viqr|telexvni|tudinhnghia\n"
                     L"charset=unicode|tcvn3|vni|viqr|tohop|cp1258|ncr|ncrhex|utf8|viscii|vps|..."),
                   g_rules.serialize(), [](const std::wstring& text, int& bad) -> std::wstring {
                       AppRules rules = AppRules::parse(text, &bad);
                       if (bad) return badLineError(bad);
                       if (!writeText(dataPath(L"apps.txt"), rules.serialize())) return writeError();
                       g_rules = rules;
                       applySettings();
                       return {};
                   });
}

std::vector<std::wstring> runningApps() {
    std::set<std::wstring> names;
    EnumWindows([](HWND w, LPARAM out) -> BOOL {
        if (IsWindowVisible(w) && GetWindowTextLengthW(w) && !isShellOrSelf(w)) {
            std::wstring name = appOf(w);
            if (!name.empty()) reinterpret_cast<std::set<std::wstring>*>(out)->insert(name);
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&names));
    return {names.begin(), names.end()};
}

void editApps() {
    if (textEditorOpen()) return editAppsText();   // đưa cửa sổ đang mở lên trước
    showAppsWindow(g_instance, g_rules,
                   {runningApps,
                    [](const AppRules& rules) -> std::wstring {
                        if (!writeText(dataPath(L"apps.txt"), rules.serialize())) return writeError();
                        g_rules = rules;
                        applySettings();
                        return {};
                    },
                    editAppsText});
}

void editWords() {
    std::wstring text = readText(dataPath(L"chinhta.txt"));
    showTextEditor(g_instance, T(L"Từ của tôi", L"My words"),
                   T(L"Mỗi dòng: sai = đúng. Ví dụ: ko = không\nĐể không báo lỗi một từ nữa, ghi từ đó ở cả hai bên: Đăk = Đăk",
                     L"One per line: wrong = right. Example: ko = không\nTo stop flagging a word, write it on both sides: Đăk = Đăk"),
                   text, [](const std::wstring& edited, int& bad) -> std::wstring {
                       bad = g_speller.setUserWords(to16(edited));
                       if (bad) return badLineError(bad);
                       return writeText(dataPath(L"chinhta.txt"), edited) ? std::wstring() : writeError();
                   });
}

std::wstring ignoreWord(const std::wstring& word) {
    if (textEditorOpen())   // cửa sổ đó sẽ ghi đè lúc lưu
        return T(L"Hãy đóng cửa sổ sửa danh sách đang mở trước.", L"Close the open list editor first.");
    if (word.find_first_of(L"=\r\n") != std::wstring::npos) return T(L"Không thêm được cụm từ này.", L"This phrase cannot be added.");
    const std::wstring path = dataPath(L"chinhta.txt");
    std::wstring text = readText(path);
    if (!text.empty() && text.back() != L'\n') text += L"\r\n";
    text += word + L" = " + word + L"\r\n";
    if (!writeText(path, text)) return writeError();
    if (const int bad = g_speller.setUserWords(to16(text))) return badLineError(bad);
    return {};
}

void pasteBack(HWND window, const std::wstring& text);
void openAiPage();
// Microsoft Store đòi hỏi ý kiến trước lần gửi đầu tiên
bool mayAskAi(HWND owner, int provider) {
    if (!packaged() || g_settings.aiTextConsent) return true;
    if (!askAiTextConsent(owner, provider)) return false;
    g_settings.aiTextConsent = 1;
    saveSettings(g_settings);
    return true;
}
SpellActions spellActions() { return {editWords, ignoreWord, pasteBack, openAiPage, mayAskAi}; }
void checkSpelling() { showSpellWindow(g_instance, g_speller, spellActions()); }

// ---- Soát chữ đang bôi đen: nhờ ứng dụng chép ra clipboard, đọc rồi trả clipboard lại ----

struct Grab {
    int step = 0;   // 1 chờ nhả phím tắt, 2 chờ ứng dụng chép, 3 chờ cửa sổ cũ lên trước rồi dán
    ULONGLONG until = 0;
    DWORD sequence = 0;
    HWND window = nullptr;
    std::wstring old;
} g_grab;

void press(WORD modifier, WORD key, DWORD flags) {
    INPUT in[4]{};
    for (int i = 0; i < 4; ++i) {
        in[i].type = INPUT_KEYBOARD;
        in[i].ki.wVk = i == 0 || i == 3 ? modifier : key;
        in[i].ki.dwFlags = (i > 1 ? KEYEVENTF_KEYUP : 0) | (i == 1 || i == 2 ? flags : 0);
        in[i].ki.dwExtraInfo = kSelfTag;
    }
    SendInput(4, in, sizeof(INPUT));
}

void checkSelection() {
    const HWND window = GetForegroundWindow();
    if (!window || isShellOrSelf(window)) return checkSpelling();
    resetTyping();
    g_grab = {1, GetTickCount64() + 2000, 0, window, {}};
    SetTimer(g_window, kGrabTimer, 20, nullptr);
}

void pasteBack(HWND window, const std::wstring& text) {
    if (!setClipboardText(g_window, text)) return notify(T(L"Không mở được clipboard.", L"Could not open the clipboard."));
    if (!IsWindow(window) || !SetForegroundWindow(window))
        return notify(T(L"Không quay lại được cửa sổ cũ. Văn bản đã sửa đang ở clipboard, hãy tự dán.", L"Could not return to the window. The corrected text is on the clipboard, paste it yourself."));
    g_grab = {3, GetTickCount64() + 2000, 0, window, {}};
    SetTimer(g_window, kGrabTimer, 60, nullptr);
}

void grabStep() {
    const bool late = GetTickCount64() > g_grab.until;
    auto finish = [] {
        KillTimer(g_window, kGrabTimer);
        g_grab.step = 0;
    };
    const bool held = down(VK_CONTROL) || down(VK_MENU) || down(VK_SHIFT) || down(VK_LWIN) || down(VK_RWIN);
    if (g_grab.step == 1) {
        if (late || GetForegroundWindow() != g_grab.window) return finish();
        if (held) return;
        getClipboardText(g_window, g_grab.old);
        g_grab.sequence = GetClipboardSequenceNumber();
        press(VK_CONTROL, VK_INSERT, KEYEVENTF_EXTENDEDKEY);   // Ctrl+C trong cửa sổ dòng lệnh sẽ ngắt chương trình đang chạy
        g_grab.step = 2;
        g_grab.until = GetTickCount64() + 1000;
    } else if (g_grab.step == 2) {
        const bool copied = GetClipboardSequenceNumber() != g_grab.sequence;
        if (!copied && !late) return;
        std::wstring text;
        if (!copied || (!getClipboardText(g_window, text) && !late)) {
            if (copied) return;   // ứng dụng còn đang ghi
            finish();
            return notify(T(L"Hãy bôi đen đoạn cần soát trước, rồi bấm ", L"Select the text to check first, then press ") + hotkeyName(g_settings.spellKey) + L".");
        }
        finish();
        if (!g_grab.old.empty()) setClipboardText(g_window, g_grab.old, true);
        if (text.find_first_not_of(L" \t\r\n") == std::wstring::npos) return notify(T(L"Chỗ đang chọn không có chữ.", L"The selection has no text."));
        showSpellWindow(g_instance, g_speller, spellActions(), text, g_grab.window);
    } else if (g_grab.step == 3) {
        if (late) return finish();
        if (held || GetForegroundWindow() != g_grab.window) return;
        finish();
        press(VK_CONTROL, 'V', 0);
    } else {
        finish();
    }
}

void editKeyMap() {
    std::wstring text = readText(dataPath(L"keymap.txt"));
    if (text.empty()) {
        std::u16string d = vk::defaultKeyMapText();
        text.assign(d.begin(), d.end());
    }
    showTextEditor(g_instance, T(L"Kiểu gõ tự định nghĩa", L"Custom input method"),
                   T(L"Mỗi dòng: phím = tác dụng. Chỉ dùng khi chọn kiểu gõ \"Tự định nghĩa\".",
                     L"One per line: key = action. Used only with the custom input method."),
                   text, [](const std::wstring& edited, int& bad) -> std::wstring {
                       vk::KeyMap map;
                       bad = vk::parseKeyMap(to16(edited), map);
                       if (bad) return badLineError(bad);
                       if (!writeText(dataPath(L"keymap.txt"), edited)) return writeError();
                       composer().engine.setUserKeyMap(map);
                       composer().loose.setUserKeyMap(map);
                       publishTables();
                       applySettings();
                       return {};
                   });
}

// ---- Công cụ chuyển mã ----

void openConverter() {
    showConvertWindow(g_instance, g_settings.toolFrom, g_settings.toolTo, [](int from, int to) {
        if (g_settings.toolFrom == from && g_settings.toolTo == to) return;
        g_settings.toolFrom = from;
        g_settings.toolTo = to;
        saveSettings(g_settings);
    });
}

void convertClipboard() {
    std::wstring text;
    if (!getClipboardText(g_window, text)) return notify(T(L"Clipboard không có chữ.", L"No text on the clipboard."));
    bool ok = setClipboardText(g_window, convertText(text, g_settings.toolFrom, g_settings.toolTo));
    notify(ok ? std::wstring(T(L"Đã chuyển clipboard: ", L"Clipboard converted: ")) + kCharsets[g_settings.toolFrom] +
                    L" \u2192 " + kCharsets[g_settings.toolTo]
              : T(L"Không mở được clipboard.", L"Could not open the clipboard."));
}

// ---- Phím tắt ----

// Phím chỉ gồm phím bổ trợ do trackChord theo dõi, không cần đăng ký
bool registerKey(int id, int code) {
    return !hotkeyKey(code) || RegisterHotKey(g_window, id, hotkeyModifiers(code) | MOD_NOREPEAT, hotkeyKey(code));
}

// Trả về danh sách phím không đăng ký được vì ứng dụng khác đang dùng
std::wstring registerFnKeys(const Settings& s) {
    std::wstring failed;
    UINT mods = MOD_NOREPEAT;
    if (s.fnModifiers & 1) mods |= MOD_CONTROL;
    if (s.fnModifiers & 2) mods |= MOD_SHIFT;
    if (s.fnModifiers & 4) mods |= MOD_ALT;
    if (s.fnModifiers & 8) mods |= MOD_WIN;
    for (int i = 0; i < 12; ++i) {
        UnregisterHotKey(g_window, kHotkeyFn + i);
        if (!(s.fnModifiers && (s.fnKeys >> i & 1))) continue;
        if (!RegisterHotKey(g_window, kHotkeyFn + i, mods, VK_F1 + i)) failed += L" F" + std::to_wstring(i + 1);
    }
    return failed;
}

void pauseKeys(bool pause) {
    if (pause == g_keysPaused) return;
    g_keysPaused = pause;
    g_chord.cancel();
    resetTyping();
    for (int id : {kHotkeyToggle, kHotkeyMechanism, kHotkeySpell, kHotkeyAi}) UnregisterHotKey(g_window, id);
    if (pause) {
        for (int i = 0; i < 12; ++i) UnregisterHotKey(g_window, kHotkeyFn + i);
        return;
    }
    registerKey(kHotkeyToggle, g_settings.hotkey);
    registerKey(kHotkeyMechanism, g_settings.mechanismKey);
    registerKey(kHotkeySpell, g_settings.spellKey);
    registerKey(kHotkeyAi, g_settings.aiKey);
    registerFnKeys(g_settings);
}

// Áp dụng cơ chế đang chọn. Trả về câu báo lỗi và quay lại hook nếu không dùng được IME.
std::wstring applyMechanism() {
    std::wstring error;
    if (g_settings.mechanism && !imeInstalled())
        error = T(L"Chưa cài IME. Hãy bấm \"Cài IME\" ngay dưới mục Cơ chế trước.",
                  L"The IME is not installed. Click \"Install IME\" right below Mechanism first.");
    else if (!activateIme(g_settings.mechanism != 0) && g_settings.mechanism)
        error = T(L"Windows không cho chọn IME LTAKey. LTAKey tạm dùng hook bàn phím.",
                  L"Windows did not allow selecting the LTAKey IME. Using the keyboard hook.");
    if (!error.empty()) g_settings.mechanism = 0;
    publishTables();
    applySettings();
    return error;
}

void switchMechanism() {
    if (settingsWindowOpen()) {
        MessageBeep(MB_ICONWARNING);
        return;
    }
    g_settings.mechanism = !g_settings.mechanism;
    std::wstring error = applyMechanism();
    saveSettings(g_settings);
    notify(!error.empty() ? error : g_settings.mechanism ? T(L"Cơ chế: IME của Windows", L"Mechanism: Windows IME")
                                                         : T(L"Cơ chế: hook bàn phím", L"Mechanism: keyboard hook"));
}

std::wstring setupIme(HWND owner, bool install) {
    static bool busy = false;   // menu khay vẫn bấm được trong lúc chờ Windows hỏi quyền
    if (busy) return T(L"Đang chờ bạn trả lời hộp thoại xin quyền của Windows.", L"Waiting for the Windows permission prompt.");
    busy = true;
    struct Done { ~Done() { busy = false; } } done;
    if (!install) {
        std::wstring error = uninstallIme(owner);
        if (!imeInstalled() && g_settings.mechanism) {
            g_settings.mechanism = 0;
            saveSettings(g_settings);
        }
        applyMechanism();
        return error;
    }
    std::wstring error = installIme(owner);
    publishTables();
    applySettings();
    return error;
}

void openSettings(int page = -1);

void updateIme() {
    if (settingsWindowOpen()) return openSettings();   // nút Cập nhật nằm ngay ở đó
    SetForegroundWindow(g_window);
    std::wstring error = setupIme(g_window, true);
    if (error.empty())
        showTextPopup(g_instance, T(L"Đã cập nhật IME. Hãy mở lại ứng dụng đang dùng.", L"IME updated. Restart the apps you are using."),
                      RGB(0x1B, 0x7A, 0x3D), g_settings.popupPosition);
    else
        MessageBoxW(nullptr, error.c_str(), L"LTAKey", MB_ICONWARNING);
}

void functionKey(int i) {
    switch (i) {
        case 0: return setVietnamese(true);
        case 1: return setVietnamese(false);
        case 2: return change(&Settings::charset, 0, kCharsets[0]);
        case 3: return change(&Settings::charset, g_settings.f4Charset, kCharsets[g_settings.f4Charset]);
        case 4: return openSettings();
        case 5: return openConverter();
        case 6: return convertClipboard();
        case 7: return editMacros();
        case 8: return toggleSetting(&Settings::macrosEnabled, T(L"Gõ tắt", L"Macros"));
        case 9: return toggleSetting(&Settings::standardSend, T(L"Gửi phím một lượt", L"Batch sending"));
        case 10: return toggleSetting(&Settings::specialCases, T(L"Cài đặt riêng theo ứng dụng", L"Per-app settings"));
        case 11:
            installHooks();
            g_foreground = nullptr;
            applySettings();
            return notify(T(L"Đã khởi động lại bộ gõ.", L"LTAKey was reset."));
    }
}

// ---- Cửa sổ và menu ----

void updateGameTimer() {
    g_gameRunning = false;
    if (g_settings.gameMode) SetTimer(g_window, kGameTimer, 1000, nullptr);
    else KillTimer(g_window, kGameTimer);
}

// Khi mở, rồi 6 giờ một lần
void updateVersionTimer(UINT delay = 6 * 60 * 60 * 1000) {
    if (g_settings.autoUpdate && !packaged()) SetTimer(g_window, kUpdateTimer, delay, nullptr);
    else KillTimer(g_window, kUpdateTimer);
}

void askVersion() {
    checkForUpdate(g_window, WM_UPDATE_REPLY);
    refreshSettingsUpdate();
}

void updateNow() {
    if (!canInstallUpdate()) return openReleasesPage();
    installUpdate(g_window, WM_UPDATE_REPLY);
    refreshSettingsUpdate();
}

void updateReply(LPARAM reply) {
    takeUpdateReply(reply);
    refreshSettingsUpdate();
    const UpdateState& u = updateState();
    if (u.kind == UpdateState::Installing) {   // trình cài đặt đang chờ LTAKey thoát, xong sẽ mở lại
        DestroyWindow(g_window);
        return;
    }
    if (settingsWindowOpen()) {   // đã hiện ở đó
        g_toldVersion = u.version;
        return;
    }
    const bool failed = u.kind == UpdateState::DownloadFailed || u.kind == UpdateState::Rejected;
    if (failed)
        showTextPopup(g_instance, T(L"Chưa cập nhật được. Bấm vào đây để tải thủ công.", L"The update failed. Click here to download it yourself."),
                      RGB(0xB0, 0x5A, 0x00), g_settings.popupPosition, g_window, kMenuReleases);
    else if (u.kind == UpdateState::Available && u.version != g_toldVersion)
        showTextPopup(g_instance, T(L"Có LTAKey ", L"LTAKey ") + versionText(u.version) + T(L". Bấm vào đây để cập nhật.", L" is available. Click here to update."),
                      RGB(0x20, 0x70, 0x40), g_settings.popupPosition, g_window, kMenuNewVersion);
    g_toldVersion = u.version;
}

std::wstring saveSettingsForm(const Settings& s, bool autostart) {
    if (s.hotkey != g_settings.hotkey || s.mechanismKey != g_settings.mechanismKey || s.spellKey != g_settings.spellKey || s.aiKey != g_settings.aiKey) {
        // Nhả hết trước, vì người dùng có thể đổi chỗ các phím cho nhau
        auto registerAll = [](const Settings& from) -> int {   // trả về phím không đăng ký được
            for (int id : {kHotkeyToggle, kHotkeyMechanism, kHotkeySpell, kHotkeyAi}) UnregisterHotKey(g_window, id);
            const bool third = registerKey(kHotkeySpell, from.spellKey), first = registerKey(kHotkeyToggle, from.hotkey), second = registerKey(kHotkeyMechanism, from.mechanismKey);
            const bool fourth = registerKey(kHotkeyAi, from.aiKey);
            if (!fourth && from.aiKey != g_settings.aiKey) return from.aiKey;
            return !first ? from.hotkey : !second ? from.mechanismKey : !third && from.spellKey != g_settings.spellKey ? from.spellKey : 0;
        };
        // Phím chức năng có thể đang giữ đúng phím vừa chọn, đăng ký lại ở dưới
        for (int i = 0; i < 12; ++i) UnregisterHotKey(g_window, kHotkeyFn + i);
        if (const int failed = registerAll(s)) {
            registerAll(g_settings);
            registerFnKeys(g_settings);
            return T(L"Phím ", L"The shortcut ") + hotkeyName(failed) +
                   T(L" đang được ứng dụng khác dùng. Hãy chọn phím khác.", L" is used by another app.");
        }
    }
    bool adminChanged = s.runAsAdmin != g_settings.runAsAdmin;
    int from = g_settings.toolFrom, to = g_settings.toolTo, consent = g_settings.aiTextConsent;   // có thể vừa đổi ở cửa sổ khác
    g_settings = s;
    g_settings.aiTextConsent = consent;
    g_settings.toolFrom = from;
    g_settings.toolTo = to;
    applyTheme();
    setUiZoom(kZooms[g_settings.zoom]);
    setEnglishUi(g_settings.englishUi);
    std::wstring imeError = applyMechanism();
    updateGameTimer();
    updateVersionTimer();
    std::wstring failed = registerFnKeys(g_settings);
    if (!saveSettings(g_settings)) return writeError();
    if (!imeError.empty()) return imeError;
    if (autostart != autostartEnabled() && !setAutostart(autostart))
        return packaged() ? T(L"Windows đang giữ LTAKey ở trạng thái tắt khởi động. Hãy bật lại trong Settings > Apps > Startup.",
                              L"Windows is keeping LTAKey from starting. Turn it on in Settings > Apps > Startup.")
                          : T(L"Không đổi được cài đặt khởi động cùng Windows.", L"Could not change the startup setting.");
    if (!failed.empty())
        notify(T(L"Phím chức năng đang bị ứng dụng khác dùng:", L"Function keys used by another app:") + failed);
    else if (adminChanged)
        notify(T(L"Quyền admin có hiệu lực từ lần mở LTAKey sau.", L"Admin mode applies the next time LTAKey starts."));
    return {};
}

void openSettings(int page) {
    showSettingsWindow(g_instance, g_settings, autostartEnabled(),
                       {saveSettingsForm, editMacros, editApps, editKeyMap, openConverter, convertClipboard, checkSpelling,
                        [] { PostMessageW(g_window, WM_COMMAND, kMenuExit, 0); }, imeInstalled, imeOutdated, setupIme,
                        askVersion, updateNow, pauseKeys, aiChanged, liveSummary}, page);
}
void openAiPage() { openSettings(kAiPage); }

void toggleAi() {
    if (settingsWindowOpen()) return openAiPage();   // cửa sổ đó sẽ ghi đè lúc lưu
    if (!g_settings.aiLive) {
        const AiConfig c = loadAiConfig();
        if (c.key.empty()) return openAiPage();
        if (!g_settings.aiConsent) {
            SetForegroundWindow(g_window);
            if (!askAiConsent(nullptr, c.provider)) return;
            g_settings.aiConsent = 1;
        }
        aiChanged();
    }
    g_settings.aiLive = !g_settings.aiLive;
    if (!g_settings.aiLive) {
        KillTimer(g_window, kLiveTimer);
        g_liveCalls.clear();
        if (g_offerFromAi) dropOffer();
    }
    saveSettings(g_settings);
    showTextPopup(g_instance, g_settings.aiLive ? T(L"AI soát khi đang gõ: bật", L"AI checks as you type: on") : T(L"AI soát khi đang gõ: tắt", L"AI checks as you type: off"),
                  g_settings.aiLive ? RGB(0x1B, 0x7A, 0x3D) : kStatusColor, g_settings.popupPosition);
}

MenuRow choices(const wchar_t* text, wchar_t icon, UINT base, const wchar_t* const* names, int count, int current) {
    MenuRow row{0, text, names[current], icon};
    row.grayed = settingsWindowOpen();   // cửa sổ đó sẽ ghi đè lúc lưu
    for (int i = 0; i < count; ++i) {
        MenuRow r{base + i, names[i]};
        r.checked = i == current;
        row.rows.push_back(r);
    }
    return row;
}

// Chế độ V/E riêng cho ứng dụng đang dùng
MenuRow appChoices() {
    const wchar_t* modes[] = {T(L"Theo chế độ chung", L"Same as everywhere"), T(L"Luôn bật tiếng Việt", L"Vietnamese always on"), T(L"Luôn tắt tiếng Việt", L"Vietnamese always off")};
    const AppMode mode = g_rules.find(g_app).mode;
    const int current = mode == AppMode::On ? 1 : mode == AppMode::Off ? 2 : 0;
    std::wstring name = g_app;
    if (name.size() > 28) name = name.substr(0, 27) + L"\u2026";
    MenuRow row{0, T(L"Trong ", L"In ") + name, L"", 0xE71D};
    if (current) row.value = current == 1 ? T(L"luôn bật", L"always on") : T(L"luôn tắt", L"always off");
    const bool locked = textEditorOpen() || appsWindowOpen() || !(g_settings.specialCases || g_settings.rememberPerApp);
    const UINT ids[] = {current ? static_cast<UINT>(current == 1 ? kMenuAppOn : kMenuAppOff) : 0, kMenuAppOn, kMenuAppOff};
    for (int i = 0; i < 3; ++i) {
        MenuRow r{i == current ? 0 : ids[i], modes[i]};
        r.checked = i == current;
        r.grayed = locked;
        row.rows.push_back(r);
    }
    row.rows.push_back({});
    row.rows.push_back({kMenuApps, T(L"Danh sách ứng dụng...", L"App list..."), L"", 0xE8FD});
    return row;
}

std::wstring functionKeyName(int i) {   // rỗng khi phím chức năng đó đang tắt
    if (!g_settings.fnModifiers || !(g_settings.fnKeys >> i & 1)) return {};
    const int m = g_settings.fnModifiers;
    return hotkeyName(packHotkey((m & 1 ? MOD_CONTROL : 0) | (m & 2 ? MOD_SHIFT : 0) | (m & 4 ? MOD_ALT : 0) | (m & 8 ? MOD_WIN : 0), VK_F1 + i));
}

std::vector<MenuRow> trayRows() {
    std::vector<MenuRow> rows;
    auto add = [&](UINT id, std::wstring text, wchar_t icon = 0, std::wstring value = {}) -> MenuRow& {
        rows.push_back({id, std::move(text), std::move(value), icon});
        return rows.back();
    };
    auto line = [&] { rows.push_back({}); };

    const UpdateState& u = updateState();
    if (u.version) {
        MenuRow& r = add(kMenuNewVersion, T(L"Cập nhật LTAKey ", L"Update to LTAKey ") + versionText(u.version), 0xE896);
        r.accent = r.strong = true;
        r.grayed = u.kind == UpdateState::Downloading;
        line();
    }
    add(kMenuToggle, T(L"Gõ tiếng Việt", L"Vietnamese typing"), 0, g_settings.hotkey ? hotkeyName(g_settings.hotkey) : L"").checked = composer().vietnamese;
    if (!g_app.empty()) rows.push_back(appChoices());
    line();
    rows.push_back(choices(T(L"Kiểu gõ", L"Input method"), 0xE765, kMenuMethod, kMethods, kMethodCount, g_settings.method));
    rows.push_back(choices(T(L"Bảng mã", L"Charset"), 0xE8D2, kMenuCharset, kCharsets, kCharsetCount, g_settings.charset));
    const wchar_t* tones[] = {T(L"Kiểu cũ: hòa, thủy", L"Old: hòa, thủy"), T(L"Kiểu mới: hoà, thuỷ", L"New: hoà, thuỷ")};
    rows.push_back(choices(T(L"Đặt dấu", L"Tone placement"), 0xE8C1, kMenuTone, tones, 2, g_settings.modernTone));
    if (imeInstalled()) {
        MenuRow& r = add(kMenuIme, T(L"Dùng IME của Windows", L"Use the Windows IME"), 0xE775, g_settings.mechanismKey ? hotkeyName(g_settings.mechanismKey) : L"");
        r.checked = g_settings.mechanism != 0;
        r.grayed = settingsWindowOpen();
    }
    if (imeOutdated()) add(kMenuUpdateIme, T(L"Cập nhật IME...", L"Update the IME..."), 0xE777).accent = true;
    line();
    {
        MenuRow& r = add(kMenuAiLive, T(L"AI soát khi đang gõ", L"AI checks as you type"), 0xE945, g_settings.aiKey ? hotkeyName(g_settings.aiKey) : L"");
        r.checked = g_settings.aiLive != 0;
        r.grayed = settingsWindowOpen();
    }
    add(kMenuSpelling, T(L"Soát một đoạn văn...", L"Check a text..."), 0xE82D);
    add(kMenuConvertClipboard, T(L"Chuyển mã clipboard", L"Convert the clipboard"), 0xE77F, functionKeyName(6));
    add(kMenuConverter, T(L"Chuyển mã văn bản...", L"Converter..."), 0xE8AB, functionKeyName(5));
    add(kMenuMacros, T(L"Bảng gõ tắt...", L"Macro table..."), 0xE8A4, functionKeyName(7));
    line();
    add(kMenuSettings, T(L"Cài đặt...", L"Settings..."), 0xE713, functionKeyName(4)).strong = true;
    add(kMenuGuide, T(L"Hướng dẫn", L"Guide"), 0xE897);
    add(kMenuExit, T(L"Thoát", L"Quit"), 0xE7E8);
    return rows;
}

void menuCommand(UINT id);

void showMenu() {
    if (const UINT id = showTrayMenu(g_window, trayRows())) menuCommand(id);
}

void menuCommand(UINT id) {
    if (id == kMenuTone || id == kMenuTone + 1)
        return change(&Settings::modernTone, id - kMenuTone, id == kMenuTone ? T(L"Đặt dấu kiểu cũ: hòa, thủy", L"Old tone placement: hòa, thủy")
                                                                            : T(L"Đặt dấu kiểu mới: hoà, thuỷ", L"New tone placement: hoà, thuỷ"));
    if (id >= kMenuMethod && id < kMenuMethod + kMethodCount)
        return change(&Settings::method, id - kMenuMethod, kMethods[id - kMenuMethod]);
    if (id >= kMenuCharset && id < kMenuCharset + kCharsetCount)
        return change(&Settings::charset, id - kMenuCharset, kCharsets[id - kMenuCharset]);
    switch (id) {
        case kMenuToggle: return setVietnamese(!composer().vietnamese);
        case kMenuSettings: return openSettings();
        case kMenuAppOff: return toggleRule(AppMode::Off);
        case kMenuAppOn: return toggleRule(AppMode::On);
        case kMenuIme: return switchMechanism();
        case kMenuUpdateIme: return updateIme();
        case kMenuApps: return editApps();
        case kMenuSpelling: return checkSpelling();
        case kMenuFixWord: return acceptOffer();
        case kMenuAiSettings: return openAiPage();
        case kMenuAiLive: return toggleAi();
        case kMenuMacros: return editMacros();
        case kMenuConverter: return openConverter();
        case kMenuGuide: return showGuide(Guide::Start);
        case kMenuConvertClipboard: return convertClipboard();
        case kMenuNewVersion: return updateNow();
        case kMenuReleases: return openReleasesPage();
        case kMenuExit: DestroyWindow(g_window); return;
    }
}

LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (g_taskbarCreated && msg == g_taskbarCreated) {   // Explorer khởi động lại: đặt lại biểu tượng
        g_tray.forget();
        updateTray();
        return 0;
    }
    switch (msg) {
        case WM_HOTKEY:
            if (wParam == kHotkeyToggle) setVietnamese(!composer().vietnamese);
            else if (wParam == kHotkeyMechanism) switchMechanism();
            else if (wParam == kHotkeySpell) checkSelection();
            else if (wParam == kHotkeyAi) toggleAi();
            else functionKey(static_cast<int>(wParam) - kHotkeyFn);
            return 0;
        case WM_TRAY:
            if (lParam == WM_LBUTTONUP) setVietnamese(!composer().vietnamese);
            if (lParam == WM_RBUTTONUP) showMenu();
            return 0;
        case WM_TIMER:
            if (wParam == kClipboardTimer) restoreClipboard(hwnd);
            if (wParam == kLiveTimer) liveTimer();
            if (wParam == kWaitingTimer) liveWaiting();
            if (wParam == kHookTimer) watchHooks();
            if (wParam == kOfferTimer) offerExpired();
            if (wParam == kCaretTimer) placeOffer(nullptr);
            if (wParam == kGrabTimer) grabStep();
            if (wParam == kUpdateTimer) {
                updateVersionTimer();
                askVersion();
            }
            if (wParam == kGameTimer) {
                QUERY_USER_NOTIFICATION_STATE state;
                g_gameRunning = SUCCEEDED(SHQueryUserNotificationState(&state)) && state == QUNS_RUNNING_D3D_FULL_SCREEN;
                publishIme();
            }
            return 0;
        case WM_SETTINGCHANGE:   // menu ở khay theo nền sáng/tối của Windows
            if (lParam && !wcscmp(reinterpret_cast<const wchar_t*>(lParam), L"ImmersiveColorSet")) reloadTheme();
            break;
        case WM_UPDATE_REPLY:
            updateReply(lParam);
            return 0;
        case WM_SPELL_HINT:
            showOffer();
            return 0;
        case WM_LIVE_REPLY:
            liveReply();
            return 0;
        case WM_WARM:
            warmLive();
            return 0;
        case WM_CARET:
            if (g_caret && g_caret->done) {
                const std::shared_ptr<CaretJob> job = g_caret;
                placeOffer(job->found ? &job->rect : nullptr);
            }
            return 0;
        case WM_SHOW_SETTINGS:
            openSettings();
            return 0;
        case WM_COMMAND:
            menuCommand(LOWORD(wParam));
            return 0;
        case WM_DESTROY:
            restoreClipboard(hwnd);
            if (g_settings.mechanism) {   // tắt LTAKey là tắt cả IME
                publishImeState({});
                activateIme(false);
            }
            g_tray.remove();
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

bool isElevated() {
    HANDLE token;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    TOKEN_ELEVATION e{};
    DWORD size = sizeof(e);
    bool ok = GetTokenInformation(token, TokenElevation, &e, size, &size) && e.TokenIsElevated;
    CloseHandle(token);
    return ok;
}

// Mở lại chính mình bằng quyền admin (Windows sẽ hỏi). false nếu người dùng từ chối.
bool relaunchElevated(const wchar_t* args) {
    wchar_t path[32768];
    GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
    SHELLEXECUTEINFOW info{sizeof(info)};
    info.lpVerb = L"runas";
    info.lpFile = path;
    info.lpParameters = args;
    info.nShow = SW_SHOWNORMAL;
    return ShellExecuteExW(&info) != FALSE;
}

// Dùng cho trình cài đặt: đóng bản đang chạy và chờ nó thoát hẳn
int quitRunning() {
    HWND running = FindWindowW(L"LTAKeyWindow", nullptr);
    if (!running) return 2;
    DWORD pid = 0;
    GetWindowThreadProcessId(running, &pid);
    HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, pid);
    if (!PostMessageW(running, WM_CLOSE, 0, 0) || !process) return 1;
    const bool gone = WaitForSingleObject(process, 5000) == WAIT_OBJECT_0;
    CloseHandle(process);
    return gone ? 0 : 1;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR args, int) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (!wcsncmp(args, L"--ime-install ", 14)) return imeInstallElevated(static_cast<LANGID>(wcstoul(args + 14, nullptr, 16)));
    if (!wcscmp(args, L"--ime-uninstall")) return imeUninstallElevated();
    // Dùng cho trình cài đặt: cài và chọn IME, hoặc gỡ IME. Windows sẽ hỏi quyền admin.
    const bool addIme = !wcscmp(args, L"--setup-ime");
    if (addIme || !wcscmp(args, L"--remove-ime")) {
        g_settings = loadSettings();
        setEnglishUi(g_settings.englishUi);
        const std::wstring error = addIme ? installIme(nullptr) : uninstallIme(nullptr);
        if (!error.empty()) MessageBoxW(nullptr, error.c_str(), L"LTAKey", MB_ICONWARNING);
        g_settings.mechanism = addIme && error.empty();
        saveSettings(g_settings);
        return !error.empty();
    }

    if (!wcscmp(args, L"--quit")) return quitRunning();

    const bool byWindows = !wcscmp(args, kStartupArg);
    const wchar_t* mutexName = L"LTAKey.SingleInstance";
    HANDLE mutex = CreateMutexW(nullptr, TRUE, mutexName);
    // ACCESS_DENIED: bản đang chạy có quyền admin còn bản này thì không
    if (GetLastError() == ERROR_ALREADY_EXISTS || (!mutex && GetLastError() == ERROR_ACCESS_DENIED)) {
        if (byWindows) return 0;
        // Mở lần nữa: hiện cửa sổ cài đặt của bản đang chạy
        HWND running = FindWindowW(L"LTAKeyWindow", nullptr);
        DWORD pid = 0;
        GetWindowThreadProcessId(running, &pid);
        AllowSetForegroundWindow(pid);
        PostMessageW(running, WM_SHOW_SETTINGS, 0, 0);
        return 0;
    }

    g_instance = instance;
    g_settings = loadSettings();
    if (g_settings.runAsAdmin && !packaged() && !isElevated()) {
        if (mutex) CloseHandle(mutex);   // nhường chỗ cho bản quyền admin
        if (relaunchElevated(args)) return 0;
        mutex = CreateMutexW(nullptr, TRUE, mutexName);
    }
    applyTheme();
    setUiZoom(kZooms[g_settings.zoom]);
    setEnglishUi(g_settings.englishUi);
    g_vietnamese = g_settings.startVietnamese;
    g_rules = AppRules::parse(readText(dataPath(L"apps.txt")));
    if (packaged()) CopyFileW(programPath(L"macro.txt").c_str(), dataPath(L"macro.txt").c_str(), TRUE);   // lần chạy đầu
    loadMacros();
    loadKeyMap();
    std::ifstream words(programPath(L"tudien.txt"), std::ios::binary);
    if (words) g_speller.loadDictionary({std::istreambuf_iterator<char>(words), {}});
    g_speller.setUserWords(to16(readText(dataPath(L"chinhta.txt"))));

    WNDCLASSW wc{};
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.lpszClassName = L"LTAKeyWindow";
    RegisterClassW(&wc);
    g_window = CreateWindowExW(0, wc.lpszClassName, L"LTAKey", 0, 0, 0, 0, 0,
                               nullptr, nullptr, instance, nullptr);
    // Cho bản mở sau (không có quyền admin) yêu cầu hiện cửa sổ cài đặt
    ChangeWindowMessageFilterEx(g_window, WM_SHOW_SETTINGS, MSGFLT_ALLOW, nullptr);
    // và cho trình cài đặt đóng LTAKey khi cài bản mới
    ChangeWindowMessageFilterEx(g_window, WM_CLOSE, MSGFLT_ALLOW, nullptr);
    g_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    ChangeWindowMessageFilterEx(g_window, g_taskbarCreated, MSGFLT_ALLOW, nullptr);

    // Bàn phím và chuột của cả máy phải chờ luồng này, nên nó được chạy trước khi máy bận
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    if (!installHooks()) {
        MessageBoxW(nullptr, T(L"Không cài được hook bàn phím.", L"Could not install the keyboard hook."), L"LTAKey",
                    MB_ICONERROR);
        return 1;
    }
    HWINEVENTHOOK focus = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND,
                                          nullptr, focusChanged, 0, 0, WINEVENT_OUTOFCONTEXT);
    g_tray.add(g_window, WM_TRAY);
    std::wstring imeError = applyMechanism();
    if (!imeError.empty()) {
        notify(imeError);
    } else if (g_settings.notify && imeOutdated()) {
        // Không dùng thông báo của Windows: chế độ Không làm phiền sẽ giấu mất
        showTextPopup(g_instance, T(L"IME đang cài là bản cũ. Bấm vào đây để cập nhật.", L"The installed IME is outdated. Click here to update."),
                      RGB(0xB0, 0x5A, 0x00), g_settings.popupPosition, g_window, kMenuUpdateIme);
    } else if (g_settings.notify && !byWindows && !g_settings.showSettingsOnStart) {
        // Người dùng vừa tự mở: báo là đã chạy, vì biểu tượng khay có thể bị Windows giấu trong mục ^
        showTextPopup(g_instance, T(L"LTAKey đang chạy ở khay hệ thống.", L"LTAKey is running in the system tray."),
                      RGB(0x20, 0x70, 0x40), g_settings.popupPosition);
    }
    upgradeAutostart();
    foregroundChanged(GetForegroundWindow());
    registerKey(kHotkeyToggle, g_settings.hotkey);
    registerKey(kHotkeyMechanism, g_settings.mechanismKey);
    registerKey(kHotkeySpell, g_settings.spellKey);
    registerKey(kHotkeyAi, g_settings.aiKey);
    registerFnKeys(g_settings);
    SetTimer(g_window, kHookTimer, 3000, nullptr);
    updateGameTimer();
    updateVersionTimer(byWindows ? 60 * 1000 : 1500);   // máy vừa bật có thể chưa có mạng
    if (g_settings.showSettingsOnStart && !byWindows) openSettings();

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (Dialog::handleMessage(&msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    UnhookWindowsHookEx(g_keyboard);
    if (g_mouse) UnhookWindowsHookEx(g_mouse);
    if (focus) UnhookWinEvent(focus);
    if (g_titleWatch) UnhookWinEvent(g_titleWatch);
    return 0;
}
