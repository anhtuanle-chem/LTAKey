#include "update_check.h"

#include <memory>
#include <string>

#include "http.h"
#include "version.h"

// Kho phát hành trên GitHub
#ifndef LTAKEY_REPO
#define LTAKEY_REPO L"anhtuanle-chem/LTAKey"
#endif
#ifndef LTAKEY_API_HOST
#define LTAKEY_API_HOST L"api.github.com"
#endif

namespace {

struct Request { HWND window; UINT message; };

UpdateStatus ask(std::uint32_t& version) {
    const HttpReply reply = https(L"GET", LTAKEY_API_HOST, L"/repos/" LTAKEY_REPO L"/releases/latest",
                                  L"Accept: application/vnd.github+json\r\n", {}, true, 10);
    if (reply.status == 404) return UpdateStatus::NoRelease;   // chưa phát hành bản nào, hoặc kho không công khai
    if (reply.status == 200) version = releaseVersion(reply.body);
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

void openReleasesPage() { openWebPage(L"https://github.com/" LTAKEY_REPO L"/releases/latest"); }
