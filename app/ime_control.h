// Cài/gỡ DLL IME, chọn nó làm bộ gõ hiện tại và gửi cài đặt cho nó.
#pragma once
#include <windows.h>

#include <string>

#include "../ime/ime_state.h"

bool imeInstalled();
bool imeOutdated();   // IME đang cài khác bản đi kèm LTAKey.exe này

// Chạy trong tiến trình có quyền admin (tham số dòng lệnh "--ime-install 0409" / "--ime-uninstall").
// Trả về mã thoát, 0 là thành công.
int imeInstallElevated(LANGID language);
int imeUninstallElevated();

// Gọi từ giao diện: hỏi quyền admin rồi làm hai việc trên. Trả về câu báo lỗi, rỗng nếu xong.
std::wstring installIme(HWND owner);
std::wstring uninstallIme(HWND owner);

bool activateIme(bool on);   // on = false: trở về bàn phím Windows như trước

void publishImeTables(const std::wstring& macros, const std::wstring& keyMap);
void publishImeState(ImeState s);   // tables do hàm này tự điền
