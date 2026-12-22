#include "update_check.h"

#include <shellapi.h>
#include <winhttp.h>

#include <memory>
#include <string>

#include "version.h"

// Kho phát hành trên GitHub
#ifndef LTAKEY_REPO
#define LTAKEY_REPO L"anhtuanle-chem/LTAKey"
#endif
#ifndef LTAKEY_API_HOST
#define LTAKEY_API_HOST L"api.github.com"
#endif

namespace {

struct CloseHttp { void operator()(void* h) const { WinHttpCloseHandle(h); } };
using Http = std::unique_ptr<void, CloseHttp>;

struct Request { HWND window; UINT message; };

UpdateStatus ask(std::uint32_t& version) {
    const Http session(WinHttpOpen(L"LTAKey", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0));
    if (!session) return UpdateStatus::Failed;
    WinHttpSetTimeouts(session.get(), 8000, 8000, 8000, 8000);
    const Http connection(WinHttpConnect(session.get(), LTAKEY_API_HOST, INTERNET_DEFAULT_HTTPS_PORT, 0));
    if (!connection) return UpdateStatus::Failed;
    const Http request(WinHttpOpenRequest(connection.get(), L"GET", L"/repos/" LTAKEY_REPO L"/releases/latest", nullptr,
                                          nullptr, nullptr, WINHTTP_FLAG_SECURE));
    if (!request || !WinHttpSendRequest(request.get(), L"Accept: application/vnd.github+json", static_cast<DWORD>(-1), nullptr, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.get(), nullptr))
        return UpdateStatus::Failed;
    DWORD code = 0, size = sizeof(code);
    if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &size, nullptr))
        return UpdateStatus::Failed;
    if (code == 404) return UpdateStatus::NoRelease;   // chưa phát hành bản nào, hoặc kho không công khai
    if (code != 200) return UpdateStatus::Failed;
    std::string body;
    char part[8192];
    for (DWORD got = 0;;) {
        if (!WinHttpReadData(request.get(), part, sizeof(part), &got)) return UpdateStatus::Failed;
        if (!got) break;
        body.append(part, got);
        if (body.size() > 1024 * 1024) return UpdateStatus::Failed;
    }
    version = releaseVersion(body);
    return version ? UpdateStatus::Found : UpdateStatus::Failed;
}

DWORD WINAPI worker(void* p) {
    const std::unique_ptr<Request> r(static_cast<Request*>(p));
    std::uint32_t version = 0;
    const UpdateStatus status = ask(version);
    PostMessageW(r->window, r->message, static_cast<WPARAM>(status), static_cast<LPARAM>(version));   // cửa sổ có thể đã đóng
    return 0;
}

}  // namespace

bool startUpdateCheck(HWND window, UINT message) {
    auto r = std::make_unique<Request>(Request{window, message});
    HANDLE thread = CreateThread(nullptr, 0, worker, r.get(), 0, nullptr);
    if (!thread) return false;
    r.release();
    CloseHandle(thread);
    return true;
}

// Nhờ Explorer mở, để trình duyệt không chạy bằng quyền admin của LTAKey
void openReleasesPage() {
    wchar_t explorer[MAX_PATH];
    const UINT n = GetWindowsDirectoryW(explorer, MAX_PATH);
    if (!n || n > MAX_PATH - 20) return;
    wcscat_s(explorer, L"\\explorer.exe");
    ShellExecuteW(nullptr, L"open", explorer, L"\"https://github.com/" LTAKEY_REPO L"/releases/latest\"", nullptr, SW_SHOWNORMAL);
}
