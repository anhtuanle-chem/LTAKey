// Chuyển chữ Unicode qua lại với các bảng mã khác. Mỗi byte của bảng mã cũ thành một ký tự
// theo mã Windows-1252, đúng kiểu các font .VnTime / VNI-Times mong đợi.
#pragma once
#include <string>

namespace vk {

// Thứ tự được lưu trong settings.ini, chỉ thêm vào cuối
enum class Charset {
    Unicode, Tcvn3, VniWindows, Viqr, Utf8, Compound, Cp1258, NcrDecimal, NcrHex,
    Viscii, Vps, BkHcm2, BkHcm1, VietwareX, VietwareF, CString, XUtf8
};
constexpr int kCharsetTotal = 17;

// Chỉ đổi chữ cái tiếng Việt, ký tự khác (vd. ⇌) giữ nguyên
std::u16string encode(const std::u16string& text, Charset cs);
std::u16string decode(const std::u16string& text, Charset cs);

}  // namespace vk
