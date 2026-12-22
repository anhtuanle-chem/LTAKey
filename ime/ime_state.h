// Dữ liệu LTAKey.exe gửi cho DLL IME qua HKCU\Software\LTAKeyIme (ứng dụng Store cũng đọc được).
// LTAKey.exe tính sẵn cài đặt có hiệu lực cho ứng dụng đang dùng; DLL chỉ việc làm theo.
#pragma once
#include <windows.h>

constexpr wchar_t kImeKey[] = L"Software\\LTAKeyIme";
constexpr wchar_t kImeOldKey[] = L"Software\\LTAKey";   // DLL tới bản 1.0.2 đọc ở đây
constexpr wchar_t kImeStateValue[] = L"State";       // REG_BINARY, ImeState
constexpr wchar_t kImeMacrosValue[] = L"Macros";     // REG_SZ, nội dung macro.txt
constexpr wchar_t kImeKeyMapValue[] = L"KeyMap";     // REG_SZ, nội dung keymap.txt

// Đánh dấu phím do LTAKey tự gửi, để hook bỏ qua
constexpr ULONG_PTR kSelfTag = 0x564B4559;

struct ImeState {
    DWORD size = sizeof(ImeState);   // khác nhau nghĩa là DLL và exe khác phiên bản
    DWORD on = 0;                    // gõ tiếng Việt trong ứng dụng hiện tại
    DWORD tables = 0;                // tăng khi Macros hoặc KeyMap đổi
    DWORD method = 0, charset = 0;
    DWORD freeMarking = 1, modernTone = 0, spellCheck = 1, autoRestore = 1, foreignConsonants = 0;
    DWORD macros = 1, autoCapitalize = 0;
    DWORD restoreKey = 0;            // mã phím ảo, 0: không dùng
};

// {6E0B2C1F-3D5A-4B7E-9C64-51A8D2F0E7B3}
constexpr GUID kImeClsid = {0x6e0b2c1f, 0x3d5a, 0x4b7e, {0x9c, 0x64, 0x51, 0xa8, 0xd2, 0xf0, 0xe7, 0xb3}};
// {A3D94C70-82E6-4F1B-B0C5-7E2964D18FA6}
constexpr GUID kImeProfile = {0xa3d94c70, 0x82e6, 0x4f1b, {0xb0, 0xc5, 0x7e, 0x29, 0x64, 0xd1, 0x8f, 0xa6}};
constexpr wchar_t kImeClsidText[] = L"{6E0B2C1F-3D5A-4B7E-9C64-51A8D2F0E7B3}";
constexpr wchar_t kImeProfileText[] = L"{A3D94C70-82E6-4F1B-B0C5-7E2964D18FA6}";
