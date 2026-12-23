#include "update_check.h"

#include <bcrypt.h>
#include <softpub.h>
#include <wintrust.h>

#include <memory>
#include <string>

#include "http.h"
#include "json.h"
#include "version.h"

// CMake đưa số phiên bản vào
#ifndef LTAKEY_VERSION
#define LTAKEY_VERSION "0.0.0"
#endif
// Kho phát hành trên GitHub
#ifndef LTAKEY_REPO
#define LTAKEY_REPO L"anhtuanle-chem/LTAKey"
#endif
#ifndef LTAKEY_API_HOST
#define LTAKEY_API_HOST L"api.github.com"
#endif
// SHA-256 của chứng chỉ CN=letuananh, xem create-cert.ps1. Đổi chứng chỉ thì phải đổi ở đây.
#ifndef LTAKEY_SIGNER
#define LTAKEY_SIGNER "4f7eab230dd8e6ff35f6365b3eefbfb1119580a9e705162bbc86b76a9a5eee6e"
#endif

namespace {

struct Release {
    std::wstring path;     // sau https://github.com
    std::string sha256;
    size_t size = 0;
};
struct Reply {
    UpdateState state;
    Release release;
};
struct Request { HWND window; UINT message; bool install; Reply reply; };

UpdateState g_state;
Release g_release;

constexpr size_t kLargest = 64 * 1024 * 1024;

std::wstring folderOfExe() {
    wchar_t path[32768];
    std::wstring s(path, GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path))));
    return s.substr(0, s.find_last_of(L'\\'));
}

std::wstring downloadFolder() {
    wchar_t temp[MAX_PATH + 1];
    const DWORD n = GetTempPathW(MAX_PATH + 1, temp);
    return n && n <= MAX_PATH ? std::wstring(temp, n) + L"LTAKey-update" : std::wstring();
}

// Trình cài đặt đã chạy xong ở lần cập nhật trước
void removeOldDownloads() {
    const std::wstring folder = downloadFolder();
    WIN32_FIND_DATAW found;
    const HANDLE search = folder.empty() ? INVALID_HANDLE_VALUE : FindFirstFileW((folder + L"\\LTAKey-*-setup.exe").c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) return;
    do DeleteFileW((folder + L"\\" + found.cFileName).c_str());
    while (FindNextFileW(search, &found));
    FindClose(search);
    RemoveDirectoryW(folder.c_str());
}

std::string sha256(const void* data, size_t size) {
    BYTE hash[32];
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, static_cast<PUCHAR>(const_cast<void*>(data)), static_cast<ULONG>(size), hash, sizeof(hash))) return {};
    std::string s;
    for (const BYTE b : hash) {
        s += "0123456789abcdef"[b >> 4];
        s += "0123456789abcdef"[b & 15];
    }
    return s;
}

// File còn nguyên vẹn từ lúc ký và do đúng chứng chỉ của LTAKey ký. Chứng chỉ tự cấp nên Windows báo
// không tin nơi cấp: chấp nhận riêng lỗi đó, vì ở đây đã so cả chứng chỉ.
bool signedByUs(HANDLE file, const std::wstring& path) {
    WINTRUST_FILE_INFO info{sizeof(info), path.c_str(), file, nullptr};
    WINTRUST_DATA data{};
    data.cbStruct = sizeof(data);
    data.dwUIChoice = WTD_UI_NONE;
    data.fdwRevocationChecks = WTD_REVOKE_NONE;
    data.dwUnionChoice = WTD_CHOICE_FILE;
    data.pFile = &info;
    data.dwStateAction = WTD_STATEACTION_VERIFY;
    data.dwProvFlags = WTD_CACHE_ONLY_URL_RETRIEVAL;
    GUID action = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    const HWND silent = static_cast<HWND>(INVALID_HANDLE_VALUE);
    const LONG result = WinVerifyTrust(silent, &action, &data);
    bool ours = false;
    if (result == ERROR_SUCCESS || result == CERT_E_UNTRUSTEDROOT || result == CERT_E_CHAINING || result == CERT_E_EXPIRED) {
        CRYPT_PROVIDER_DATA* provider = WTHelperProvDataFromStateData(data.hWVTStateData);
        CRYPT_PROVIDER_SGNR* signer = provider ? WTHelperGetProvSignerFromChain(provider, 0, FALSE, 0) : nullptr;
        if (signer && signer->csCertChain && signer->pasCertChain[0].pCert) {
            const CERT_CONTEXT& c = *signer->pasCertChain[0].pCert;
            ours = sha256(c.pbCertEncoded, c.cbCertEncoded) == LTAKEY_SIGNER;
        }
    }
    data.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust(silent, &action, &data);
    return ours;
}

bool writeFile(const std::wstring& path, const std::string& data) {
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD done = 0;
    const bool ok = WriteFile(file, data.data(), static_cast<DWORD>(data.size()), &done, nullptr) && done == data.size();
    CloseHandle(file);
    return ok;
}

bool sameContent(HANDLE file, const std::string& hash, size_t size) {
    std::string data(size + 1, '\0');
    DWORD done = 0;
    return ReadFile(file, data.data(), static_cast<DWORD>(data.size()), &done, nullptr) && done == size && sha256(data.data(), size) == hash;
}

bool run(const std::wstring& setup) {
    // Hiện thanh tiến độ, cài đè đúng thư mục này rồi mở lại LTAKey (xem LTAKey.iss)
    std::wstring line = L"\"" + setup + L"\" /SILENT /NORESTART /RELAUNCH /DIR=\"" + folderOfExe() + L"\"";
    STARTUPINFOW start{sizeof(start)};
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(setup.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &start, &process)) return false;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}

UpdateState::Kind install(const Release& r, std::uint32_t version) {
    const HttpReply reply = https(L"GET", L"github.com", r.path, {}, {}, true, 30, kLargest);
    if (reply.status != 200) return UpdateState::DownloadFailed;
    if (reply.body.size() != r.size || sha256(reply.body.data(), reply.body.size()) != r.sha256) return UpdateState::Rejected;
    removeOldDownloads();
    const std::wstring folder = downloadFolder(), path = folder + L"\\LTAKey-" + versionText(version) + L"-setup.exe";
    if (folder.empty() || (!CreateDirectoryW(folder.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) || !writeFile(path, reply.body))
        return UpdateState::DownloadFailed;
    // Giữ file mở từ lúc kiểm tra tới lúc chạy để không ai thay được nó
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return UpdateState::DownloadFailed;
    const bool good = sameContent(file, r.sha256, r.size) && signedByUs(file, path);
    const UpdateState::Kind result = !good ? UpdateState::Rejected : run(path) ? UpdateState::Installing : UpdateState::DownloadFailed;
    CloseHandle(file);
    if (result != UpdateState::Installing) removeOldDownloads();
    return result;
}

Reply ask() {
    Reply r;
    removeOldDownloads();
    const HttpReply reply = https(L"GET", LTAKEY_API_HOST, L"/repos/" LTAKEY_REPO L"/releases/latest",
                                  L"Accept: application/vnd.github+json\r\n", {}, true, 10);
    // 404: chưa phát hành bản nào, hoặc kho không công khai
    r.state.kind = reply.status == 404 ? UpdateState::NoRelease : UpdateState::CheckFailed;
    const std::uint32_t version = reply.status == 200 ? releaseVersion(reply.body) : 0;
    if (!version) return r;
    r.state.kind = UpdateState::Latest;
    if (version <= parseVersion(LTAKEY_VERSION)) return r;
    r.state = {UpdateState::Available, version};

    json::Value root;
    if (!json::parse(reply.body, root)) return r;
    const std::wstring number = versionText(version), want = L"LTAKey-" + number + L"-setup.exe";
    for (const json::Value& a : root["assets"].items) {
        const std::string &name = a["name"].text, &digest = a["digest"].text;
        const double size = a["size"].number;
        if (std::wstring(name.begin(), name.end()) != want || digest.size() != 71 || digest.compare(0, 7, "sha256:") || size < 1 || size > kLargest) continue;
        // Tự ghép địa chỉ để chỉ tải từ đúng kho này
        r.release = {L"/" LTAKEY_REPO L"/releases/download/v" + number + L"/" + want, digest.substr(7), static_cast<size_t>(size)};
    }
    return r;
}

DWORD WINAPI worker(void* p) {
    const std::unique_ptr<Request> r(static_cast<Request*>(p));
    auto reply = std::make_unique<Reply>(r->reply);
    if (r->install) reply->state.kind = install(reply->release, reply->state.version);
    else *reply = ask();
    if (PostMessageW(r->window, r->message, 0, reinterpret_cast<LPARAM>(reply.get()))) reply.release();
    return 0;
}

void start(HWND window, UINT message, bool install, UpdateState::Kind busy, UpdateState::Kind failed) {
    if (g_state.kind == UpdateState::Checking || g_state.kind == UpdateState::Downloading || g_state.kind == UpdateState::Installing) return;
    auto r = std::make_unique<Request>(Request{window, message, install, {g_state, g_release}});
    const HANDLE thread = CreateThread(nullptr, 0, worker, r.get(), 0, nullptr);
    g_state.kind = thread ? busy : failed;
    if (!thread) return;
    r.release();
    CloseHandle(thread);
}

}  // namespace

const UpdateState& updateState() { return g_state; }
void checkForUpdate(HWND window, UINT message) { start(window, message, false, UpdateState::Checking, UpdateState::CheckFailed); }
void installUpdate(HWND window, UINT message) { start(window, message, true, UpdateState::Downloading, UpdateState::DownloadFailed); }

void takeUpdateReply(LPARAM p) {
    const std::unique_ptr<Reply> reply(reinterpret_cast<Reply*>(p));
    // Đã biết có bản mới mà lần hỏi sau mất mạng thì vẫn nhắc như cũ
    if (reply->state.kind == UpdateState::CheckFailed && g_state.version) g_state.kind = UpdateState::Available;
    else {
        g_state = reply->state;
        g_release = reply->release;
    }
}

bool canInstallUpdate() {
    return !g_release.path.empty() && GetFileAttributesW((folderOfExe() + L"\\unins000.exe").c_str()) != INVALID_FILE_ATTRIBUTES;
}

void openProjectPage(const std::wstring& path) { openWebPage(L"https://github.com/" LTAKEY_REPO + path); }
void openReleasesPage() { openProjectPage(L"/releases/latest"); }
