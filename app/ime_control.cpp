#include "ime_control.h"

#include "store_package.h"

#include <msctf.h>
#include <shellapi.h>
#include <shlobj.h>

#include <fstream>
#include <iterator>

#include "ui.h"

namespace {

const wchar_t* const kDlls[] = {L"LTAKeyIme64.dll", L"LTAKeyIme32.dll"};
const REGSAM kViews[] = {KEY_WOW64_64KEY, KEY_WOW64_32KEY};
const GUID* const kCategories[] = {&GUID_TFCAT_TIP_KEYBOARD, &GUID_TFCAT_DISPLAYATTRIBUTEPROVIDER,
                                   &GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT, &GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT,
                                   &GUID_TFCAT_TIPCAP_UIELEMENTENABLED};

TF_INPUTPROCESSORPROFILE g_previous{};   // bộ gõ của Windows trước khi chuyển sang IME
bool g_active = false;
ImeState g_sent;
bool g_sentOnce = false;
DWORD g_tables = 0;

template <class T>
struct Com {
    T* p = nullptr;
    Com(REFCLSID clsid) { CoCreateInstance(clsid, nullptr, CLSCTX_INPROC_SERVER, __uuidof(T), reinterpret_cast<void**>(&p)); }
    ~Com() { if (p) p->Release(); }
    Com(const Com&) = delete;
    Com& operator=(const Com&) = delete;
};

std::wstring clsidKey() { return std::wstring(L"SOFTWARE\\Classes\\CLSID\\") + kImeClsidText; }

std::wstring installFolder() {
    PWSTR path = nullptr;
    std::wstring s;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_ProgramFiles, 0, nullptr, &path))) s = std::wstring(path) + L"\\LTAKey";
    CoTaskMemFree(path);
    return s;
}

std::wstring exeFolder() {
    wchar_t path[32768];
    std::wstring s(path, GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path))));
    return s.substr(0, s.find_last_of(L'\\') + 1);
}

std::string readFile(const std::wstring& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

LANGID defaultLanguage() {
    HKL layout = nullptr;
    SystemParametersInfoW(SPI_GETDEFAULTINPUTLANG, 0, &layout, 0);
    LANGID id = LOWORD(reinterpret_cast<ULONG_PTR>(layout));
    return id ? id : GetUserDefaultLangID();
}

// Ngôn ngữ mà IME được cài vào, 0 nếu không rõ
LANGID installedLanguage() {
    DWORD v = 0, size = sizeof(v);
    RegGetValueW(HKEY_LOCAL_MACHINE, clsidKey().c_str(), L"Language", RRF_RT_REG_DWORD | RRF_SUBKEY_WOW6464KEY, nullptr, &v, &size);
    return static_cast<LANGID>(v);
}

// DLL cũ có thể đang được ứng dụng khác dùng: đổi tên, xoá khi khởi động lại máy
bool moveAway(const std::wstring& file) {
    if (GetFileAttributesW(file.c_str()) == INVALID_FILE_ATTRIBUTES || DeleteFileW(file.c_str())) return true;
    std::wstring old = file + L"." + std::to_wstring(GetTickCount64()) + L".old";
    if (!MoveFileExW(file.c_str(), old.c_str(), 0)) return false;
    MoveFileExW(old.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT);
    return true;
}

bool setText(HKEY key, const wchar_t* name, const std::wstring& s) {
    return RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(s.c_str()),
                          static_cast<DWORD>((s.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

bool registerClass(const std::wstring& dll, REGSAM view, LANGID language) {
    HKEY key, server;
    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, clsidKey().c_str(), 0, nullptr, 0, KEY_ALL_ACCESS | view, nullptr, &key, nullptr))
        return false;
    DWORD lang = language;
    bool ok = setText(key, nullptr, L"LTAKey") &&
              RegSetValueExW(key, L"Language", 0, REG_DWORD, reinterpret_cast<BYTE*>(&lang), sizeof(lang)) == ERROR_SUCCESS;
    if (RegCreateKeyExW(key, L"InprocServer32", 0, nullptr, 0, KEY_ALL_ACCESS | view, nullptr, &server, nullptr) == ERROR_SUCCESS) {
        ok = setText(server, nullptr, dll) && setText(server, L"ThreadingModel", L"Apartment") && ok;
        RegCloseKey(server);
    } else {
        ok = false;
    }
    RegCloseKey(key);
    return ok;
}

// Bật/tắt IME trong danh sách bàn phím của người dùng hiện tại
bool enableForUser(LANGID language, bool on) {
    wchar_t tip[128];
    swprintf_s(tip, L"%04X:%s%s", language, kImeClsidText, kImeProfileText);
    HMODULE input = LoadLibraryExW(L"input.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!input) return false;
    auto f = reinterpret_cast<BOOL(WINAPI*)(LPCWSTR, DWORD)>(
        reinterpret_cast<void*>(GetProcAddress(input, "InstallLayoutOrTip")));
    bool ok = f && f(tip, on ? 0 : 1);   // 1: ILOT_UNINSTALL
    FreeLibrary(input);
    return ok;
}

// Chạy lại chính mình bằng quyền admin và chờ. Vẫn xử lý message để hook bàn phím không bị treo.
int runElevated(HWND owner, const std::wstring& args) {
    std::wstring exe(32768, L'\0');
    exe.resize(GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size())));
    SHELLEXECUTEINFOW info{sizeof(info)};
    info.fMask = SEE_MASK_NOCLOSEPROCESS;
    info.hwnd = owner;
    info.lpVerb = L"runas";
    info.lpFile = exe.c_str();
    info.lpParameters = args.c_str();
    info.nShow = SW_HIDE;
    if (!ShellExecuteExW(&info) || !info.hProcess) return -1;
    if (owner) EnableWindow(owner, FALSE);
    while (MsgWaitForMultipleObjects(1, &info.hProcess, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 + 1) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    if (owner) EnableWindow(owner, TRUE);
    DWORD code = 1;
    GetExitCodeProcess(info.hProcess, &code);
    CloseHandle(info.hProcess);
    return static_cast<int>(code);
}

std::wstring elevatedError(int code) {
    if (code < 0) return T(L"Bạn chưa cho phép quyền admin nên chưa thay đổi gì.", L"Administrator permission was not given. Nothing changed.");
    return T(L"Windows từ chối thao tác này. Mã bước lỗi: ", L"Windows refused this step. Step code: ") + std::to_wstring(code);
}

bool writeValue(const wchar_t* name, DWORD type, const void* data, DWORD size) {
    // Ứng dụng mở từ trước khi cập nhật vẫn giữ DLL cũ, nên ghi cả khoá cũ cho chúng
    RegSetKeyValueW(HKEY_CURRENT_USER, kImeOldKey, name, type, data, size);
    return RegSetKeyValueW(HKEY_CURRENT_USER, kImeKey, name, type, data, size) == ERROR_SUCCESS;
}

}  // namespace

bool imeInstalled() {
    // Trong gói MSIX, HKCU là bản riêng nên IME không đọc được trạng thái LTAKey ghi ra
    return !packaged() && installedLanguage() != 0;
}

bool imeOutdated() {
    if (!imeInstalled()) return false;
    for (const wchar_t* dll : kDlls) {
        const std::string mine = readFile(exeFolder() + dll);
        if (!mine.empty() && mine != readFile(installFolder() + L"\\" + dll)) return true;
    }
    return false;
}

int imeInstallElevated(LANGID language) {
    // DLL được nạp vào mọi ứng dụng, kể cả ứng dụng quyền admin, nên phải nằm ở nơi
    // chỉ admin sửa được. Ứng dụng Store cũng chỉ đọc được DLL trong Program Files.
    const std::wstring folder = installFolder();
    if (!language || folder.empty()) return 1;
    CreateDirectoryW(folder.c_str(), nullptr);
    for (int i = 0; i < 2; ++i) {
        const std::wstring from = exeFolder() + kDlls[i], to = folder + L"\\" + kDlls[i];
        if (GetFileAttributesW(from.c_str()) == INVALID_FILE_ATTRIBUTES) {
            if (i == 0) return 2;
            continue;   // không có bản 32-bit: chỉ thiếu ứng dụng 32-bit
        }
        if (!moveAway(to) || !CopyFileW(from.c_str(), to.c_str(), TRUE)) return 3;
        if (!registerClass(to, kViews[i], language)) return 4;
    }
    Com<ITfInputProcessorProfileMgr> profiles(CLSID_TF_InputProcessorProfiles);
    Com<ITfCategoryMgr> categories(CLSID_TF_CategoryMgr);
    if (!profiles.p || !categories.p) return 5;
    const wchar_t name[] = L"LTAKey";
    if (FAILED(profiles.p->RegisterProfile(kImeClsid, language, kImeProfile, name, static_cast<ULONG>(std::size(name) - 1),
                                           nullptr, 0, 0, nullptr, 0, FALSE, 0)))
        return 6;
    for (const GUID* c : kCategories)
        if (FAILED(categories.p->RegisterCategory(kImeClsid, *c, kImeClsid))) return 7;
    return 0;
}

int imeUninstallElevated() {
    LANGID language = installedLanguage();
    Com<ITfInputProcessorProfileMgr> profiles(CLSID_TF_InputProcessorProfiles);
    Com<ITfCategoryMgr> categories(CLSID_TF_CategoryMgr);
    if (!profiles.p || !categories.p) return 5;
    for (const GUID* c : kCategories) categories.p->UnregisterCategory(kImeClsid, *c, kImeClsid);
    if (language) profiles.p->UnregisterProfile(kImeClsid, language, kImeProfile, 0);
    for (REGSAM view : kViews) {
        HKEY classes;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Classes\\CLSID", 0, KEY_ALL_ACCESS | view, &classes)) return 4;
        RegDeleteTreeW(classes, kImeClsidText);
        RegCloseKey(classes);
    }
    const std::wstring folder = installFolder();
    bool ok = true;
    for (const wchar_t* dll : kDlls) ok = moveAway(folder + L"\\" + dll) && ok;
    RemoveDirectoryW(folder.c_str());   // chỉ xoá được khi thư mục đã trống
    return ok ? 0 : 3;
}

std::wstring installIme(HWND owner) {
    LANGID language = imeInstalled() ? installedLanguage() : defaultLanguage();
    wchar_t args[40];
    swprintf_s(args, L"--ime-install %04X", language);
    int code = runElevated(owner, args);
    if (code) return elevatedError(code);
    if (!enableForUser(language, true))
        return T(L"Đã cài IME nhưng chưa thêm được vào danh sách bàn phím của bạn.",
                 L"The IME is installed but could not be added to your keyboard list.");
    return {};
}

std::wstring uninstallIme(HWND owner) {
    LANGID language = installedLanguage();
    activateIme(false);
    int code = runElevated(owner, L"--ime-uninstall");
    if (code < 0) return elevatedError(code);
    // Chỉ bỏ khỏi danh sách bàn phím sau khi người dùng đã đồng ý
    enableForUser(language, false);
    return code ? elevatedError(code) : std::wstring();
}

bool activateIme(bool on) {
    if (on == g_active) return true;
    Com<ITfInputProcessorProfileMgr> profiles(CLSID_TF_InputProcessorProfiles);
    if (!profiles.p) return false;
    const DWORD flags = TF_IPPMF_FORSESSION | TF_IPPMF_DONTCARECURRENTINPUTLANGUAGE;
    if (on) {
        if (FAILED(profiles.p->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD, &g_previous))) g_previous = {};
        if (FAILED(profiles.p->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR, installedLanguage(), kImeClsid, kImeProfile,
                                               nullptr, flags)))
            return false;
        g_active = true;
        return true;
    }
    g_active = false;
    if (g_previous.dwProfileType == TF_PROFILETYPE_INPUTPROCESSOR && g_previous.clsid != kImeClsid)
        return SUCCEEDED(profiles.p->ActivateProfile(g_previous.dwProfileType, g_previous.langid, g_previous.clsid,
                                                     g_previous.guidProfile, nullptr, flags));
    HKL layout = g_previous.dwProfileType == TF_PROFILETYPE_KEYBOARDLAYOUT ? g_previous.hkl : nullptr;
    if (!layout) SystemParametersInfoW(SPI_GETDEFAULTINPUTLANG, 0, &layout, 0);
    return SUCCEEDED(profiles.p->ActivateProfile(TF_PROFILETYPE_KEYBOARDLAYOUT, LOWORD(reinterpret_cast<ULONG_PTR>(layout)),
                                                 CLSID_NULL, GUID_NULL, layout, flags));
}

void publishImeTables(const std::wstring& macros, const std::wstring& keyMap) {
    for (auto& [name, text] : {std::pair{kImeMacrosValue, &macros}, std::pair{kImeKeyMapValue, &keyMap}})
        writeValue(name, REG_SZ, text->c_str(), static_cast<DWORD>((text->size() + 1) * sizeof(wchar_t)));
    // Khác giá trị của lần chạy trước để DLL biết mà đọc lại
    g_tables = g_tables ? g_tables + 1 : GetTickCount() | 1;
    if (g_sentOnce) publishImeState(g_sent);
}

void publishImeState(ImeState s) {
    s.tables = g_tables;
    if (g_sentOnce && !memcmp(&s, &g_sent, sizeof(s))) return;
    g_sentOnce = writeValue(kImeStateValue, REG_BINARY, &s, sizeof(s));
    g_sent = s;
}
