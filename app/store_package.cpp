#include "store_package.h"

#include <windows.h>
#include <appmodel.h>
#include <shlobj.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.Foundation.h>

#include <thread>

using winrt::Windows::ApplicationModel::StartupTask;
using winrt::Windows::ApplicationModel::StartupTaskState;

namespace {

constexpr wchar_t kTask[] = L"LTAKeyStartup";   // trùng TaskId trong AppxManifest.xml

std::wstring family() {
    wchar_t name[PACKAGE_FAMILY_NAME_MAX_LENGTH + 1];
    UINT32 size = static_cast<UINT32>(std::size(name));
    return GetCurrentPackageFamilyName(&size, name) == ERROR_SUCCESS ? name : L"";
}

bool enabled(StartupTaskState s) { return s == StartupTaskState::Enabled || s == StartupTaskState::EnabledByPolicy; }

// Lệnh của WinRT không được chờ trên luồng giao diện
template <class F>
bool onWorker(F f) {
    bool result = false;
    std::thread([&] {
        try {
            winrt::init_apartment();
            result = f(StartupTask::GetAsync(kTask).get());
        } catch (const winrt::hresult_error&) {
        }
    }).join();
    return result;
}

}  // namespace

bool packaged() {
    static const bool yes = !family().empty();
    return yes;
}

const std::wstring& packageData() {
    static const std::wstring folder = [] {
        PWSTR local = nullptr;
        std::wstring s;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_NO_PACKAGE_REDIRECTION, nullptr, &local)))
            s = std::wstring(local) + L"\\Packages\\" + family() + L"\\LocalState\\";
        CoTaskMemFree(local);
        return s;
    }();
    return folder;
}

bool packageAutostart() {
    return onWorker([](const StartupTask& t) { return enabled(t.State()); });
}

bool setPackageAutostart(bool on) {
    return onWorker([on](const StartupTask& t) {
        if (on) return enabled(t.State()) || enabled(t.RequestEnableAsync().get());
        t.Disable();
        return !enabled(t.State());
    });
}
