#include "ai_check.h"

#include <dpapi.h>

#include <iterator>
#include <vector>

#include "http.h"
#include "settings.h"
#include "ui.h"

const AiModel kAiModels[] = {
    {L"claude-opus-5-6", L"Claude Opus 5.6 (kỹ nhất)", L"Claude Opus 5.6 (most thorough)"},
    {L"claude-sonnet-5-6", L"Claude Sonnet 5.6 (rẻ hơn)", L"Claude Sonnet 5.6 (cheaper)"},
    {L"claude-haiku-5-5", L"Claude Haiku 5.5 (rẻ nhất)", L"Claude Haiku 5.5 (cheapest)"},
};
const int kAiModelCount = static_cast<int>(std::size(kAiModels));

namespace {

constexpr wchar_t kFile[] = L"ai.ini", kSection[] = L"AI", kHost[] = L"api.anthropic.com";

std::string narrow(const std::wstring& s) {   // tên model chỉ có chữ thường, số, dấu - và .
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
    std::string body;   // rỗng: chỉ thử key
};

DWORD WINAPI worker(void* p) {
    const std::unique_ptr<Request> r(static_cast<Request*>(p));
    std::wstring headers = L"content-type: application/json\r\nanthropic-version: 2026-10-21\r\nx-api-key: " + r->config.key + L"\r\n";
    if (!r->body.empty() && vk::aiUsesFallback(narrow(r->config.model))) headers += L"anthropic-beta: server-side-fallback-2026-07-01\r\n";
    const HttpReply http = r->body.empty()
        ? https(L"GET", kHost, L"/v1/models/" + r->config.model, headers, {}, false, 20)
        : https(L"POST", kHost, L"/v1/messages", headers, r->body, false, 300);
    SecureZeroMemory(headers.data(), headers.size() * sizeof(wchar_t));
    if (r->body.empty() && http.status == 200) r->job->reply.status = vk::AiStatus::Ok;
    else r->job->reply = vk::readAiReply(static_cast<int>(http.status), http.body);
    r->job->done = true;
    PostMessageW(r->window, r->message, 0, 0);   // cửa sổ có thể đã đóng
    return 0;
}

std::shared_ptr<AiJob> start(HWND window, UINT message, const AiConfig& c, std::string body) {
    auto job = std::make_shared<AiJob>();
    auto r = std::make_unique<Request>(Request{job, window, message, c, std::move(body)});
    HANDLE thread = CreateThread(nullptr, 0, worker, r.get(), 0, nullptr);
    if (!thread) return nullptr;
    r.release();
    CloseHandle(thread);
    return job;
}

bool plainName(const std::wstring& s) {   // tên model được ghép vào địa chỉ
    for (const wchar_t c : s)
        if (!((c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c == L'-' || c == L'.')) return false;
    return !s.empty();
}

}  // namespace

// Key nằm trong header nên không được có dấu cách, xuống dòng hay chữ có dấu
bool aiKeyLooksValid(const std::wstring& key) {
    for (const wchar_t c : key)
        if (c <= L' ' || c > L'~') return false;
    return key.size() >= 20 && key.size() <= 500;
}

AiConfig loadAiConfig() {
    const std::wstring file = dataPath(kFile);
    wchar_t text[8192];
    AiConfig c;
    GetPrivateProfileStringW(kSection, L"Model", kAiModels[0].id, text, static_cast<DWORD>(std::size(text)), file.c_str());
    c.model = plainName(text) ? text : kAiModels[0].id;
    GetPrivateProfileStringW(kSection, L"Key", L"", text, static_cast<DWORD>(std::size(text)), file.c_str());
    c.key = unprotect(text);
    if (!aiKeyLooksValid(c.key)) c.key.clear();
    return c;
}

bool saveAiConfig(const AiConfig& c) {
    const std::wstring file = dataPath(kFile), secret = c.key.empty() ? L"" : protect(c.key);
    if (!c.key.empty() && secret.empty()) return false;
    return WritePrivateProfileStringW(kSection, L"Model", c.model.c_str(), file.c_str()) &&
           WritePrivateProfileStringW(kSection, L"Key", secret.empty() ? nullptr : secret.c_str(), file.c_str());
}

std::shared_ptr<AiJob> startAiSpelling(HWND window, UINT message, const AiConfig& c, const std::u16string& text, bool modernTone) {
    const bool english = *T(L"v", L"e") == L'e';
    return start(window, message, c, vk::aiRequest(text, narrow(c.model), modernTone, english));
}

std::shared_ptr<AiJob> startAiKeyTest(HWND window, UINT message, const AiConfig& c) { return start(window, message, c, {}); }

std::wstring aiErrorText(const vk::AiReply& r) {
    using S = vk::AiStatus;
    const wchar_t* text = L"";
    switch (r.status) {
        case S::Ok: return {};
        case S::NoConnection: text = T(L"Không nối được tới máy chủ của Anthropic. Hãy kiểm tra mạng rồi thử lại.", L"Could not reach Anthropic. Check your connection and try again."); break;
        case S::BadKey: text = T(L"API key không đúng hoặc đã bị xoá. Hãy nhập lại trong Cài đặt AI.", L"The API key is wrong or was deleted. Enter it again in AI settings."); break;
        case S::NoMoney: text = T(L"Tài khoản API có vấn đề về thanh toán. Hãy xem mục Billing trong Claude Console.", L"Your API account has a billing problem. See Billing in the Claude Console."); break;
        case S::NotAllowed: text = T(L"API key này không có quyền dùng model đã chọn.", L"This API key may not use the chosen model."); break;
        case S::NoModel: text = T(L"Tài khoản của bạn không có model này. Hãy chọn model khác trong Cài đặt AI.", L"This model is not available to your account. Choose another in AI settings."); break;
        case S::TooLong: text = T(L"Văn bản quá dài cho một lần. Hãy chia nhỏ rồi thử lại.", L"The text is too long for one check. Split it and try again."); break;
        case S::TooMany: text = T(L"Đã gửi quá nhiều lần hoặc hết hạn mức. Hãy đợi một lúc rồi thử lại.", L"Too many requests, or the spending limit was reached. Wait and try again."); break;
        case S::Busy: text = T(L"Máy chủ của Anthropic đang bận. Hãy thử lại sau.", L"Anthropic's servers are busy. Try again later."); break;
        case S::Refused: text = T(L"AI từ chối kiểm tra văn bản này.", L"The AI declined to check this text."); break;
        case S::Unreadable: text = T(L"AI trả lời không đúng dạng. Hãy thử lại.", L"The AI's answer could not be read. Try again."); break;
        case S::Other: text = T(L"Máy chủ của Anthropic báo lỗi.", L"Anthropic returned an error."); break;
    }
    std::wstring all = text;
    if (!r.detail.empty()) all += L"\n\n" + std::wstring(r.detail.begin(), r.detail.end()).substr(0, 400);
    return all;
}
