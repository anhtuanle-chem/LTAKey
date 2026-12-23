// Bản đóng gói MSIX cho Microsoft Store. Windows chạy nó trong gói chỉ đọc, nên có vài chỗ khác bản thường.
#pragma once
#include <string>

bool packaged();                    // đang chạy từ gói MSIX
const std::wstring& packageData();  // thư mục dữ liệu của gói, có dấu \ ở cuối

bool packageAutostart();            // StartupTask trong AppxManifest.xml
bool setPackageAutostart(bool on);  // false: người dùng đã tắt trong Settings hoặc Task Manager, chỉ họ bật lại được
