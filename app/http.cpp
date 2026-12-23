#include "http.h"

#include <shellapi.h>
#include <winhttp.h>

#include <memory>

namespace {
struct CloseHttp { void operator()(void* h) const { WinHttpCloseHandle(h); } };
using Http = std::unique_ptr<void, CloseHttp>;
}  // namespace

namespace {

// Một phiên dùng chung: WinHTTP giữ kết nối còn mở, nên lần gọi sau khỏi bắt tay lại (đỡ khoảng 0,2 giây)
HINTERNET sharedSession() {
    static const HINTERNET session = [] {
        const HINTERNET h = WinHttpOpen(L"LTAKey", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
        DWORD http2 = WINHTTP_PROTOCOL_FLAG_HTTP2;   // không có cũng được
        if (h) WinHttpSetOption(h, WINHTTP_OPTION_ENABLE_HTTP_PROTOCOL, &http2, sizeof(http2));
        return h;
    }();
    return session;
}

// error: mã lỗi của Windows khi không có trả lời
HttpReply once(const wchar_t* method, const wchar_t* host, const std::wstring& path, const std::wstring& headers,
               const std::string& body, bool followRedirects, int answerSeconds, size_t largest, DWORD& error) {
    HttpReply reply;
    const HINTERNET session = sharedSession();
    if (!session) return reply;
    const Http connection(WinHttpConnect(session, host, INTERNET_DEFAULT_HTTPS_PORT, 0));
    if (!connection) return reply;
    const Http request(WinHttpOpenRequest(connection.get(), method, path.c_str(), nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE));
    if (!request) return reply;
    WinHttpSetTimeouts(request.get(), 8000, 8000, 30000, answerSeconds * 1000);
    if (!followRedirects) {
        DWORD never = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
        if (!WinHttpSetOption(request.get(), WINHTTP_OPTION_REDIRECT_POLICY, &never, sizeof(never))) return reply;
    }
    const DWORD size = static_cast<DWORD>(body.size());
    if (!WinHttpSendRequest(request.get(), headers.c_str(), static_cast<DWORD>(-1), size ? const_cast<char*>(body.data()) : nullptr, size, size, 0) ||
        !WinHttpReceiveResponse(request.get(), nullptr)) {
        error = GetLastError();
        return reply;
    }
    DWORD status = 0, length = sizeof(status);
    if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &length, nullptr))
        return reply;
    char part[8192];
    for (DWORD got = 0;;) {
        if (!WinHttpReadData(request.get(), part, sizeof(part), &got)) return reply;
        if (!got) break;
        reply.body.append(part, got);
        if (reply.body.size() > largest) return reply;
    }
    reply.status = status;
    return reply;
}

}  // namespace

HttpReply https(const wchar_t* method, const wchar_t* host, const std::wstring& path, const std::wstring& headers,
                const std::string& body, bool followRedirects, int answerSeconds, size_t largest) {
    DWORD error = 0;
    HttpReply reply = once(method, host, path, headers, body, followRedirects, answerSeconds, largest, error);
    // Kết nối giữ sẵn đã bị phía kia đóng, hoặc máy vừa đổi mạng: thử lại đúng một lần
    if (!reply.status && error == ERROR_WINHTTP_CONNECTION_ERROR)
        reply = once(method, host, path, headers, body, followRedirects, answerSeconds, largest, error);
    return reply;
}

// Nhờ Explorer mở, để trình duyệt không chạy bằng quyền admin của LTAKey
void openWebPage(const std::wstring& url) {
    wchar_t explorer[MAX_PATH];
    const UINT n = GetWindowsDirectoryW(explorer, MAX_PATH);
    if (!n || n > MAX_PATH - 20) return;
    wcscat_s(explorer, L"\\explorer.exe");
    ShellExecuteW(nullptr, L"open", explorer, (L"\"" + url + L"\"").c_str(), nullptr, SW_SHOWNORMAL);
}
