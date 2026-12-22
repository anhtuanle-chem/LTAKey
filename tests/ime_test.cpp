// Thử DLL IME trong một ô RichEdit thật mà không cần cài vào Windows.
// Registry được chuyển hướng nên không đụng tới cài đặt thật.
#include <windows.h>
#include <msctf.h>
#include <richedit.h>

#include <cstdio>
#include <string>

#include "ime_state.h"

static HWND g_edit;
static ITfThreadMgr* g_mgr;
static ITfKeyEventSink* g_keys;
static ITfThreadMgrEventSink* g_focus;
static int g_total, g_failed;
static HKEY g_root;

static void pump() {
    MSG m;
    while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
}

static std::wstring content() {
    std::wstring s(GetWindowTextLengthW(g_edit) + 1, L'\0');
    s.resize(GetWindowTextW(g_edit, s.data(), static_cast<int>(s.size())));
    return s;
}

static std::string utf8(const std::wstring& w) {
    std::string s(w.size() * 3, '\0');
    s.resize(WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), static_cast<int>(s.size()), nullptr, nullptr));
    return s;
}

static void press(WORD vk, bool shift, bool ctrl = false) {
    BYTE state[256] = {};
    if (shift) state[VK_SHIFT] = state[VK_LSHIFT] = 0x80;
    if (ctrl) state[VK_CONTROL] = state[VK_LCONTROL] = 0x80;
    SetKeyboardState(state);
    LPARAM info = 1 | (static_cast<LPARAM>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC)) << 16);
    ITfDocumentMgr* doc = nullptr;
    ITfContext* context = nullptr;
    g_mgr->GetFocus(&doc);
    if (doc) doc->GetTop(&context);
    BOOL eaten = FALSE;
    if (context) {
        g_keys->OnTestKeyDown(context, vk, info, &eaten);
        // Windows có thể hỏi nhiều lần, ở thời điểm message khác nhau, và OnKeyDown đến sau đó
        Sleep(16);
        PostMessageW(g_edit, WM_NULL, 0, 0);
        pump();
        g_keys->OnTestKeyDown(context, vk, info, &eaten);
        Sleep(16);
        PostMessageW(g_edit, WM_NULL, 0, 0);
        pump();
        if (eaten) g_keys->OnKeyDown(context, vk, info, &eaten);
        BOOL up = FALSE;
        g_keys->OnTestKeyUp(context, vk, info | 0xC0000000, &up);
        context->Release();
    }
    if (doc) doc->Release();
    if (!eaten) {   // ứng dụng tự xử lý
        wchar_t c[4];
        SendMessageW(g_edit, WM_KEYDOWN, vk, info);
        if (vk == VK_BACK || vk == VK_RETURN) SendMessageW(g_edit, WM_CHAR, vk == VK_BACK ? 8 : 13, info);
        else if (!ctrl && ToUnicode(vk, 0, state, c, 4, 4) == 1) SendMessageW(g_edit, WM_CHAR, c[0], info);
    }
    BYTE none[256] = {};
    SetKeyboardState(none);
    pump();
    Sleep(1);
}

// Báo đổi focus như Windows: tắt, (sang văn bản khác), rồi về văn bản cũ
static void refocus(bool viaOther) {
    ITfDocumentMgr *doc = nullptr, *other = nullptr;
    g_mgr->GetFocus(&doc);
    g_focus->OnSetFocus(nullptr, doc);
    if (viaOther && SUCCEEDED(g_mgr->CreateDocumentMgr(&other))) {
        g_focus->OnSetFocus(other, nullptr);
        g_focus->OnSetFocus(nullptr, other);
        other->Release();
    }
    g_focus->OnSetFocus(doc, nullptr);
    if (doc) doc->Release();
    pump();
}

// '<' Backspace, '\n' Enter, '{' mũi tên trái, '~' Esc,
// '^' focus tắt rồi bật lại (như Excel sau Enter), '|' sang ô khác rồi quay về
static void check(const char* keys, const wchar_t* want) {
    press(VK_ESCAPE, false);
    SetWindowTextW(g_edit, L"");
    pump();
    for (const char* k = keys; *k; ++k) {
        if (*k == '<') press(VK_BACK, false);
        else if (*k == '\n') press(VK_RETURN, false);
        else if (*k == '{') press(VK_LEFT, false);
        else if (*k == '~') press(VK_ESCAPE, false);
        else if (*k == '^' || *k == '|') refocus(*k == '|');
        else {
            SHORT v = VkKeyScanW(static_cast<wchar_t>(*k));
            press(LOBYTE(v), (HIBYTE(v) & 1) != 0);
        }
    }
    std::wstring got = content(), text;
    for (wchar_t c : got) if (c != L'\n') text += c;
    ++g_total;
    if (text != want) {
        ++g_failed;
        std::printf("FAIL [%s] -> [%s], can [%s]\n", keys, utf8(text).c_str(), utf8(want).c_str());
    }
}

static void publish(const ImeState& s, const wchar_t* macros = nullptr) {
    HKEY key;
    RegCreateKeyExW(HKEY_CURRENT_USER, kImeKey, 0, nullptr, REG_OPTION_VOLATILE, KEY_ALL_ACCESS, nullptr, &key, nullptr);
    if (macros) RegSetValueExW(key, kImeMacrosValue, 0, REG_SZ, reinterpret_cast<const BYTE*>(macros),
                               static_cast<DWORD>((wcslen(macros) + 1) * sizeof(wchar_t)));
    RegSetValueExW(key, kImeStateValue, 0, REG_BINARY, reinterpret_cast<const BYTE*>(&s), sizeof(s));
    RegCloseKey(key);
}

int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
    if (argc < 2) return 2;
    const std::wstring name = L"Software\\LTAKeyImeTest" + std::to_wstring(GetCurrentProcessId());
    const wchar_t* sandbox = name.c_str();
    RegCreateKeyExW(HKEY_CURRENT_USER, sandbox, 0, nullptr, REG_OPTION_VOLATILE, KEY_ALL_ACCESS, nullptr, &g_root, nullptr);

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    LoadLibraryW(L"Msftedit.dll");
    HMODULE dll = LoadLibraryW(argv[1]);
    auto get = dll ? reinterpret_cast<HRESULT(WINAPI*)(REFCLSID, REFIID, void**)>(GetProcAddress(dll, "DllGetClassObject")) : nullptr;
    IClassFactory* factory = nullptr;
    ITfTextInputProcessorEx* service = nullptr;
    if (!get || FAILED(get(kImeClsid, IID_IClassFactory, reinterpret_cast<void**>(&factory))) ||
        FAILED(factory->CreateInstance(nullptr, IID_ITfTextInputProcessorEx, reinterpret_cast<void**>(&service)))) {
        std::printf("Khong nap duoc DLL (loi %lu)\n", GetLastError());
        return 1;
    }
    service->QueryInterface(IID_ITfKeyEventSink, reinterpret_cast<void**>(&g_keys));
    service->QueryInterface(IID_ITfThreadMgrEventSink, reinterpret_cast<void**>(&g_focus));

    TfClientId id = 0;
    CoCreateInstance(CLSID_TF_ThreadMgr, nullptr, CLSCTX_INPROC_SERVER, IID_ITfThreadMgr, reinterpret_cast<void**>(&g_mgr));
    HRESULT hr = g_mgr->Activate(&id);
    HWND frame = CreateWindowExW(WS_EX_NOACTIVATE, L"STATIC", L"LTAKey IME test", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 50, 50, 500, 200,
                                 nullptr, nullptr, nullptr, nullptr);
    g_edit = CreateWindowExW(0, L"RICHEDIT50W", L"", WS_CHILD | WS_VISIBLE | ES_MULTILINE, 0, 0, 480, 160, frame, nullptr, nullptr, nullptr);
    SendMessageW(g_edit, EM_SETEDITSTYLE, SES_USECTF, SES_USECTF);
    SetFocus(g_edit);
    pump();
    ITfDocumentMgr* doc = nullptr;
    g_mgr->GetFocus(&doc);
    std::printf("tsf %08lX, o nhap co TSF: %s\n", hr, doc ? "co" : "KHONG");
    if (!doc) return 1;
    doc->Release();

    RegOverridePredefKey(HKEY_CURRENT_USER, g_root);
    ImeState s;
    s.on = 1;
    s.tables = 1;
    s.restoreKey = VK_ESCAPE;
    publish(s, L"vn||Việt Nam\r\n\\=||⇌\r\nfr||fr(|)é\r\n");
    service->ActivateEx(g_mgr, id, 0);

    check("tieengs Vieetj dduwowngf", L"tiếng Việt đường");
    check("xin chaof. (ddepj)", L"xin chào. (đẹp)");
    check("windows ddaay", L"windows đây");
    check("vn \\= vn\nas", L"Việt Nam ⇌ Việt Nam\rá");
    check("tieengs<<", L"tiế");
    check("as<<<bf", L"bf");
    check("tieengs~ as", L"tieengs á");
    check("ab{as", L"aáb");
    check("fr as", L"fr(á)é");      // con trỏ ở chỗ dấu |, dấu cách bị bỏ
    check("fr\nx fr b", L"fr(x fr(b)é)é");
    check("a1 12 as2", L"a1 12 á2");
    SendMessageW(g_edit, EM_SETSEL, 0, -1);
    check("ddi", L"đi");
    // Bôi đen rồi gõ đè
    press('A', false); pump();
    // RichEdit bỏ qua EM_SETSEL khi còn từ đang soạn, nên chốt từ bằng phím mũi tên trước
    press(VK_RIGHT, false);
    SendMessageW(g_edit, EM_SETSEL, 0, -1);
    pump();
    press('O', false); press('S', false); press(VK_SPACE, false);
    ++g_total;
    if (content() != L"ó ") { ++g_failed; std::printf("FAIL go de -> [%s]\n", utf8(content()).c_str()); }
    // Ctrl+... giữa từ: chốt chữ và không ăn phím
    check("aas", L"ấ");
    press('B', false, true);
    ++g_total;
    if (content() != L"ấ") { ++g_failed; std::printf("FAIL ctrl\n"); }

    s.method = 3; s.charset = 1; publish(s);
    check("tie6ng1 ", L"tiÕng ");
    s.method = 0; s.charset = 0; s.autoCapitalize = 1; publish(s);
    check("xong. ddi\nas", L"xong. Đi\rÁ");
    check("as\n^ddi^as", L"á\rĐiá");
    check("as\n|ddi", L"á\rđi");
    s.autoCapitalize = 0; publish(s);
    check("hoaf thuyr", L"hòa thủy");
    s.modernTone = 1; publish(s);
    check("hoaf thuyr", L"hoà thuỷ");
    s.on = 0; publish(s);
    check("as vn ", L"as vn ");

    service->Deactivate();
    g_keys->Release();
    g_focus->Release();
    service->Release();
    g_mgr->Deactivate();
    DestroyWindow(frame);
    RegOverridePredefKey(HKEY_CURRENT_USER, nullptr);
    RegCloseKey(g_root);
    RegDeleteTreeW(HKEY_CURRENT_USER, sandbox);
    std::printf("%d/%d dat\n", g_total - g_failed, g_total);
    return g_failed != 0;
}
