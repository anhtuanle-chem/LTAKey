#include "ai_check.h"

#include <dpapi.h>
#include <objbase.h>
#include <uiautomation.h>

#include <iterator>
#include <mutex>
#include <vector>

#include "http.h"
#include "settings.h"
#include "ui.h"

// Địa chỉ, tên model và gói miễn phí lấy từ tài liệu của từng hãng ngày 23/12/2026
const std::vector<AiProvider>& aiProviders() {
    using A = vk::AiApi;
    static const std::vector<AiProvider> all = {
        {L"gemini", L"Google Gemini", L"generativelanguage.googleapis.com", L"/v1beta/openai", L"https://aistudio.google.com/apikey", A::ChatSchema, true, L"Chỉ cần tài khoản Google. Nên bắt đầu ở đây.", L"Needs only a Google account. Start here.",
         L"Có gói miễn phí, chỉ cần tài khoản Google. Ở gói miễn phí, Google có thể dùng văn bản bạn gửi để cải thiện sản phẩm của họ.",
         L"Has a free tier; you only need a Google account. On the free tier, Google may use the text you send to improve its products.",
         {L"gemini-3.8-flash", L"gemini-3.6-flash", L"gemini-3.5-flash-lite"}, L"gemini-3.5-flash-lite"},
        {L"openai", L"ChatGPT (OpenAI)", L"api.openai.com", L"/v1", L"https://platform.openai.com/api-keys", A::ChatSchema, false, nullptr, nullptr,
         L"API của ChatGPT không có gói miễn phí. Phí tính theo lượng chữ, vào tài khoản OpenAI của bạn.",
         L"The ChatGPT API has no free tier. Usage is billed to your OpenAI account.",
         {L"gpt-6.2-sol", L"gpt-6.3-astra", L"gpt-6.1-terra", L"gpt-6-luna"}, nullptr, true},
        {L"claude", L"Claude (Anthropic)", L"api.anthropic.com", L"/v1", L"https://platform.claude.com/settings/keys", A::Claude, false, nullptr, nullptr,
         L"Phí tính theo lượng chữ, vào tài khoản API của bạn. Với Claude Opus 5.6, Anthropic lưu văn bản 30 ngày.",
         L"Usage is billed to your API account. With Claude Opus 5.6, Anthropic keeps the text for 30 days.",
         {L"claude-opus-5-6", L"claude-sonnet-5-6", L"claude-haiku-5-5"}},
        {L"groq", L"Groq", L"api.groq.com", L"/openai/v1", L"https://console.groq.com/keys", A::ChatSchema, true, L"Trả lời rất nhanh, chạy các model mở.", L"Very fast answers from open models.",
         L"Có gói miễn phí, giới hạn số lần và lượng chữ mỗi ngày. Chạy các model mở, trả lời rất nhanh.",
         L"Has a free plan with daily limits. Runs open models and answers very fast.",
         {L"openai/gpt-oss-120b", L"openai/gpt-oss-20b"}, nullptr, true},
        {L"openrouter", L"OpenRouter", L"openrouter.ai", L"/api/v1", L"https://openrouter.ai/settings/keys", A::ChatSchema, true, L"Nhiều model miễn phí, khoảng 50 lần mỗi ngày.", L"Many free models, about 50 requests a day.",
         L"Có nhiều model miễn phí, khoảng 50 lần mỗi ngày. Văn bản đi qua OpenRouter rồi tới hãng chạy model đó.",
         L"Has many free models, about 50 requests a day. Text goes through OpenRouter to whoever runs the model.",
         {L"openrouter/free", L"google/gemma-4-31b-it:free"}, nullptr, false, 4},
        {L"deepseek", L"DeepSeek", L"api.deepseek.com", L"", L"https://platform.deepseek.com/api_keys", A::ChatJson, false, nullptr, nullptr,
         L"Không có gói miễn phí, phí tính theo lượng chữ.", L"No free tier. Billed by usage.",
         {L"deepseek-flash", L"deepseek-v4-pro"}},
        {L"mistral", L"Mistral", L"api.mistral.ai", L"/v1", L"https://console.mistral.ai/api-keys", A::ChatJson, false, nullptr, nullptr,
         L"Phí tính theo lượng chữ. Xem giá và hạn mức trên trang của Mistral.", L"Billed by usage. See Mistral's site for prices and limits.",
         {L"mistral-large-latest", L"mistral-medium-latest"}},
        {L"grok", L"Grok (xAI)", L"api.x.ai", L"/v1", L"https://console.x.ai", A::ChatJson, false, nullptr, nullptr,
         L"Không có gói miễn phí, phí tính theo lượng chữ.", L"No free tier. Billed by usage.",
         {L"grok-4.7", L"grok-4.6", L"grok-4.5"}},
    };
    return all;
}

namespace {

constexpr wchar_t kFile[] = L"ai.ini", kSection[] = L"AI";   // bản 1.4.0 để key của Claude ngay trong [AI]

std::string narrow(const std::wstring& s) {   // chỉ dùng cho tên model, xem modelName()
    std::string out;
    for (const wchar_t c : s) out += static_cast<char>(c);
    return out;
}

std::wstring toHex(const BYTE* p, DWORD n) {
    std::wstring s;
    for (DWORD i = 0; i < n; ++i) {
        s += L"0123456789abcdef"[p[i] >> 4];
        s += L"0123456789abcdef"[p[i] & 15];
    }
    return s;
}

std::vector<BYTE> fromHex(const std::wstring& s) {
    std::vector<BYTE> out;
    auto digit = [](wchar_t c) { return c >= L'0' && c <= L'9' ? c - L'0' : c >= L'a' && c <= L'f' ? c - L'a' + 10 : -1; };
    for (size_t i = 0; i + 1 < s.size(); i += 2) {
        const int a = digit(s[i]), b = digit(s[i + 1]);
        if (a < 0 || b < 0) return {};
        out.push_back(static_cast<BYTE>(a << 4 | b));
    }
    return out;
}

// Chỉ tài khoản Windows này trên máy này mở lại được
std::wstring protect(const std::wstring& key) {
    DATA_BLOB in{static_cast<DWORD>(key.size() * sizeof(wchar_t)), reinterpret_cast<BYTE*>(const_cast<wchar_t*>(key.data()))}, out{};
    if (!CryptProtectData(&in, L"LTAKey", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return {};
    const std::wstring hex = toHex(out.pbData, out.cbData);
    LocalFree(out.pbData);
    return hex;
}

std::wstring unprotect(const std::wstring& hex) {
    std::vector<BYTE> bytes = fromHex(hex);
    if (bytes.empty()) return {};
    DATA_BLOB in{static_cast<DWORD>(bytes.size()), bytes.data()}, out{};
    if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return {};
    std::wstring key(reinterpret_cast<const wchar_t*>(out.pbData), out.cbData / sizeof(wchar_t));
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    return key;
}

struct Request {
    std::shared_ptr<AiJob> job;
    HWND window;
    UINT message;
    AiConfig config;
    std::string body, plainBody;   // plainBody: gửi lại khi máy chủ không nhận body, vd. không có model nhanh hay mẫu trả lời
    bool typing = false, test = false;   // test: thử key, body là câu mẫu
    unsigned field = 0;
};

// Con trỏ đang ở ô mật khẩu, hoặc không hỏi được ứng dụng: khi đó không gửi gì
bool secretField(const GUITHREADINFO& gui) {
    wchar_t cls[32] = L"";
    if (gui.hwndFocus) GetClassNameW(gui.hwndFocus, cls, static_cast<int>(std::size(cls)));
    if (!lstrcmpiW(cls, L"Edit") && (GetWindowLongPtrW(gui.hwndFocus, GWL_STYLE) & ES_PASSWORD)) return true;
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return true;
    BOOL secret = TRUE;
    IUIAutomation* automation = nullptr;
    IUIAutomationElement* focus = nullptr;
    if (SUCCEEDED(CoCreateInstance(__uuidof(CUIAutomation), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&automation))) &&
        SUCCEEDED(automation->GetFocusedElement(&focus)) && focus && FAILED(focus->get_CurrentIsPassword(&secret)))
        secret = TRUE;
    if (focus) focus->Release();
    if (automation) automation->Release();
    CoUninitialize();
    return secret != FALSE;
}

// Mỗi lần hỏi là ứng dụng đang gõ phải dừng tay trả lời, ứng dụng nặng thì khựng cả cửa sổ. Nên mỗi ô chỉ hỏi một lần,
// và hỏi lại sau nửa phút phòng khi trang tự chuyển ô.
bool mayRead(unsigned field) {
    static std::mutex lock;
    static HWND knownWindow;
    static unsigned knownField;
    static ULONGLONG knownAt;
    GUITHREADINFO gui{sizeof(gui)};
    if (!GetGUIThreadInfo(0, &gui)) return false;
    const std::lock_guard<std::mutex> guard(lock);
    if (field && field == knownField && gui.hwndFocus == knownWindow && GetTickCount64() - knownAt < 30000) return true;
    if (secretField(gui)) return false;
    knownWindow = gui.hwndFocus;
    knownField = field;
    knownAt = GetTickCount64();
    return true;
}

void work(const Request& r) {
    const ULONGLONG started = GetTickCount64();
    if (r.typing && !r.test && !mayRead(r.field)) {
        r.job->skipped = true;
        return;
    }
    const AiProvider& p = aiProviders()[r.config.provider];
    const std::wstring base = p.base;
    const bool claude = p.api == vk::AiApi::Claude;
    std::wstring headers = L"content-type: application/json\r\n";
    headers += claude ? L"anthropic-version: 2026-10-21\r\nx-api-key: " + r.config.key + L"\r\n" : L"Authorization: Bearer " + r.config.key + L"\r\n";
    if (r.test) {
        // Danh sách model của OpenRouter ai cũng xem được, nên phải hỏi riêng về key
        const bool router = !wcscmp(p.id, L"openrouter");
        HttpReply http = https(L"GET", p.host, base + (router ? L"/key" : claude ? L"/models?limit=100" : L"/models"), headers, {}, false, 20);
        if (http.status == 200) {
            r.job->reply.status = vk::AiStatus::Ok;
            if (router) http = https(L"GET", p.host, base + L"/models", {}, {}, false, 20);
            for (const std::string& m : vk::readAiModels(http.body))
                if (!router || m == "openrouter/free" || (m.size() > 5 && !m.compare(m.size() - 5, 5, ":free"))) r.job->models.emplace_back(m.begin(), m.end());
        } else {
            r.job->reply = vk::readAiReply(p.api, static_cast<int>(http.status), http.body);
        }
    }
    if (!r.test || r.job->reply.status == vk::AiStatus::Ok) {
        static std::atomic<int> refused{-1};   // hãng này không nhận body, lần sau gửi luôn plainBody
        const bool plainFirst = r.typing && !r.plainBody.empty() && refused == r.config.provider;
        const ULONGLONG began = r.test ? GetTickCount64() : started;
        if (claude && vk::aiUsesFallback(narrow(r.config.model))) headers += L"anthropic-beta: server-side-fallback-2026-07-01\r\n";
        const std::wstring path = base + (claude ? L"/messages" : L"/chat/completions");
        HttpReply http = https(L"POST", p.host, path, headers, plainFirst ? r.plainBody : r.body, false, r.typing && !r.test ? 8 : r.test ? 15 : 300);
        if (!plainFirst && !r.plainBody.empty() && vk::aiFormatRejected(static_cast<int>(http.status), http.body)) {
            http = https(L"POST", p.host, path, headers, r.plainBody, false, r.typing && !r.test ? 8 : r.test ? 15 : 300);
            if (r.typing && http.status == 200) refused = r.config.provider;
        }
        r.job->ms = static_cast<int>(GetTickCount64() - began);
        r.job->reply = vk::readAiReply(p.api, static_cast<int>(http.status), http.body);
    }
    SecureZeroMemory(headers.data(), headers.size() * sizeof(wchar_t));
}

DWORD WINAPI worker(void* p) {
    const std::unique_ptr<Request> r(static_cast<Request*>(p));
    work(*r);
    r->job->done = true;
    PostMessageW(r->window, r->message, 0, 0);   // cửa sổ có thể đã đóng
    return 0;
}

std::shared_ptr<AiJob> start(HWND window, UINT message, const AiConfig& c, std::string body, std::string plainBody, bool typing, bool test, unsigned field) {
    auto job = std::make_shared<AiJob>();
    auto r = std::make_unique<Request>(Request{job, window, message, c, std::move(body), std::move(plainBody), typing, test, field});
    HANDLE thread = CreateThread(nullptr, 0, worker, r.get(), 0, nullptr);
    if (!thread) return nullptr;
    r.release();
    CloseHandle(thread);
    return job;
}

bool modelName(const std::wstring& s) {
    for (const wchar_t c : s)
        if (c <= L' ' || c > L'~' || c == L'"' || c == L'\\') return false;
    return !s.empty() && s.size() <= 100;
}

std::wstring readIni(const wchar_t* section, const wchar_t* name) {
    wchar_t text[8192];
    GetPrivateProfileStringW(section, name, L"", text, static_cast<DWORD>(std::size(text)), dataPath(kFile).c_str());
    return text;
}

int indexOf(const std::wstring& id) {
    const auto& all = aiProviders();
    for (int i = 0; i < static_cast<int>(all.size()); ++i)
        if (id == all[i].id) return i;
    return -1;
}

}  // namespace

// Key nằm trong header nên không được có dấu cách, xuống dòng hay chữ có dấu
bool aiKeyLooksValid(const std::wstring& key) {
    for (const wchar_t c : key)
        if (c <= L' ' || c > L'~') return false;
    return key.size() >= 20 && key.size() <= 500;
}

AiConfig loadAiConfig(int provider) {
    AiConfig c;
    const std::wstring oldKey = readIni(kSection, L"Key");
    c.provider = provider >= 0 ? provider : indexOf(readIni(kSection, L"Provider"));
    if (c.provider < 0) c.provider = oldKey.empty() ? 0 : indexOf(L"claude");
    const AiProvider& p = aiProviders()[c.provider];
    std::wstring key = readIni(p.id, L"Key");
    c.model = readIni(p.id, L"Model");
    if (key.empty() && p.api == vk::AiApi::Claude) {
        key = oldKey;
        c.model = readIni(kSection, L"Model");
    }
    if (!modelName(c.model)) c.model = p.models[0];
    c.grammar = readIni(kSection, L"Grammar") == L"1";
    c.key = unprotect(key);
    if (!aiKeyLooksValid(c.key)) c.key.clear();
    return c;
}

bool saveAiConfig(const AiConfig& c) {
    const std::wstring file = dataPath(kFile), secret = c.key.empty() ? L"" : protect(c.key);
    if (!c.key.empty() && secret.empty()) return false;
    const AiProvider& p = aiProviders()[c.provider];
    if (p.api == vk::AiApi::Claude) {   // chỗ cũ của bản 1.4.0
        WritePrivateProfileStringW(kSection, L"Key", nullptr, file.c_str());
        WritePrivateProfileStringW(kSection, L"Model", nullptr, file.c_str());
    } else if (const std::wstring oldKey = readIni(kSection, L"Key"); !oldKey.empty()) {   // dọn sang mục riêng để không mất key Claude
        if (!WritePrivateProfileStringW(L"claude", L"Key", oldKey.c_str(), file.c_str()) ||
            !WritePrivateProfileStringW(L"claude", L"Model", readIni(kSection, L"Model").c_str(), file.c_str()))
            return false;
        WritePrivateProfileStringW(kSection, L"Key", nullptr, file.c_str());
        WritePrivateProfileStringW(kSection, L"Model", nullptr, file.c_str());
    }
    return WritePrivateProfileStringW(kSection, L"Provider", p.id, file.c_str()) &&
           WritePrivateProfileStringW(kSection, L"Grammar", c.grammar ? L"1" : L"0", file.c_str()) &&
           WritePrivateProfileStringW(p.id, L"Model", c.model.c_str(), file.c_str()) &&
           WritePrivateProfileStringW(p.id, L"Key", secret.empty() ? nullptr : secret.c_str(), file.c_str());
}

namespace {
std::shared_ptr<AiJob> ask(HWND window, UINT message, const AiConfig& c, const std::u16string& text, bool modernTone, bool typing, bool test, unsigned field) {
    const bool english = *T(L"v", L"e") == L'e';
    const AiProvider& p = aiProviders()[c.provider];
    const std::string chosen = narrow(c.model), model = typing && p.quick ? narrow(p.quick) : chosen;
    // Gemini nghĩ khá lâu ở mức mặc định. Model nhanh thì vốn đã nghĩ ít, không cần nhắc
    const bool lowEffort = typing ? p.effort : p.quick != nullptr;
    return start(window, message, c, vk::aiRequest(p.api, text, model, modernTone, english, typing, lowEffort, c.grammar),
                 p.api == vk::AiApi::Claude ? std::string() : vk::aiRequest(vk::AiApi::ChatPlain, text, chosen, modernTone, english, typing, false, c.grammar), typing, test, field);
}
}  // namespace

std::shared_ptr<AiJob> startAiSpelling(HWND window, UINT message, const AiConfig& c, const std::u16string& text, bool modernTone, bool typing, unsigned field) {
    return ask(window, message, c, text, modernTone, typing, false, field);
}

void warmAiConnection(int provider) {
    HANDLE thread = CreateThread(nullptr, 0, [](void* p) -> DWORD {
        https(L"HEAD", aiProviders()[reinterpret_cast<INT_PTR>(p)].host, L"/", {}, {}, false, 5);
        return 0;
    }, reinterpret_cast<void*>(static_cast<INT_PTR>(provider)), 0, nullptr);
    if (thread) CloseHandle(thread);
}

// Câu mẫu có đúng một chỗ sai, gửi y như lúc soát khi đang gõ, để biết cả đường đi có chạy không
std::shared_ptr<AiJob> startAiKeyTest(HWND window, UINT message, const AiConfig& c) {
    return ask(window, message, c, u"Đội bóng đã dành chiến thắng trong trận đấu tối qua.", false, true, true, 0);
}

std::wstring aiErrorShort(const vk::AiReply& r, int provider) {
    using S = vk::AiStatus;
    const wchar_t* text = T(L"báo lỗi", L"returned an error");
    switch (r.status) {
        case S::NoConnection: text = T(L"không nối được mạng", L"could not connect"); break;
        case S::BadKey: text = T(L"không nhận API key", L"rejected the API key"); break;
        case S::NoMoney: text = T(L"báo hết tiền hoặc hết hạn mức", L"is out of credit or quota"); break;
        case S::NotAllowed: text = T(L"không cho key này dùng model đã chọn", L"does not allow this model for your key"); break;
        case S::NoModel: text = T(L"không có model đã chọn", L"does not have the chosen model"); break;
        case S::TooMany: text = r.daily ? T(L"báo hết lượt của hôm nay", L"is out of requests for today") : T(L"báo hết lượt, đang nghỉ một lúc", L"is out of requests, pausing for a while"); break;
        case S::Busy: text = T(L"đang bận, đang nghỉ một lúc", L"is busy, pausing for a while"); break;
        case S::Refused: text = T(L"từ chối soát câu này", L"declined this sentence"); break;
        case S::Unreadable: text = T(L"trả lời không đọc được", L"gave an unreadable answer"); break;
        default: break;
    }
    return std::wstring(aiProviders()[provider].name) + L" " + text;
}

std::wstring aiErrorText(const vk::AiReply& r, int provider) {
    using S = vk::AiStatus;
    const wchar_t* text = L"";
    switch (r.status) {
        case S::Ok: return {};
        case S::NoConnection: text = T(L"không nối được tới máy chủ. Hãy kiểm tra mạng rồi thử lại.", L"could not connect. Check your connection and try again."); break;
        case S::BadKey: text = T(L"API key không đúng hoặc đã bị xoá. Hãy nhập lại trong mục Trợ lý AI.", L"the API key is wrong or was deleted. Enter it again on the AI page."); break;
        case S::NoMoney: text = T(L"tài khoản đã hết tiền hoặc hết hạn mức. Hãy xem phần thanh toán trên trang của hãng.", L"your account is out of credit or quota. See billing on the provider's site."); break;
        case S::NotAllowed: text = T(L"API key này không có quyền dùng model đã chọn.", L"this API key may not use the chosen model."); break;
        case S::NoModel: text = T(L"không có model này. Bấm \"Kiểm tra kết nối\" trong mục Trợ lý AI để lấy danh sách model mới rồi chọn lại.", L"this model is not available. Click \"Test connection\" on the AI page to get the current list, then choose again."); break;
        case S::TooLong: text = T(L"văn bản quá dài cho một lần. Hãy chia nhỏ rồi thử lại.", L"the text is too long for one check. Split it and try again."); break;
        case S::TooMany: text = T(L"đã gửi quá nhiều lần hoặc hết lượt miễn phí. Hãy đợi một lúc rồi thử lại, hoặc chọn hãng khác.", L"too many requests, or the free quota is used up. Wait and try again, or choose another provider."); break;
        case S::Busy: text = T(L"máy chủ đang bận. Hãy thử lại sau.", L"the servers are busy. Try again later."); break;
        case S::Refused: text = T(L"AI từ chối kiểm tra văn bản này.", L"the AI declined to check this text."); break;
        case S::Unreadable: text = T(L"AI trả lời không đúng dạng. Hãy thử lại hoặc chọn model khác.", L"the answer could not be read. Try again or choose another model."); break;
        case S::Other: text = T(L"máy chủ báo lỗi.", L"the server returned an error."); break;
    }
    std::wstring all = std::wstring(aiProviders()[provider].name) + L": " + text;
    if (!r.detail.empty()) all += L"\n\n" + std::wstring(r.detail.begin(), r.detail.end()).substr(0, 400);
    return all;
}
