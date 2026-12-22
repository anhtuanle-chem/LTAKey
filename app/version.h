// Số phiên bản dạng 1.3.5 gói vào một số nguyên để so sánh. 0 là không đọc được.
#pragma once
#include <cstdint>
#include <string>

inline std::uint32_t parseVersion(const char* p) {
    constexpr unsigned limit[] = {255, 4095, 4095};
    unsigned part[3] = {};
    if (*p == 'v' || *p == 'V') ++p;
    for (int i = 0; i < 3; ++i) {
        if (*p < '0' || *p > '9') return 0;
        for (; *p >= '0' && *p <= '9'; ++p)
            if ((part[i] = part[i] * 10 + (*p - '0')) > limit[i]) return 0;
        if (i < 2 && *p++ != '.') return 0;
    }
    return *p ? 0 : part[0] << 24 | part[1] << 12 | part[2];
}

inline std::wstring versionText(std::uint32_t v) {
    return std::to_wstring(v >> 24) + L"." + std::to_wstring(v >> 12 & 4095) + L"." + std::to_wstring(v & 4095);
}

// Phiên bản trong câu trả lời của GitHub (tag_name của bản phát hành mới nhất)
inline std::uint32_t releaseVersion(const std::string& json) {
    const std::string key = "\"tag_name\"";
    size_t p = json.find(key);
    if (p == std::string::npos) return 0;
    p = json.find_first_not_of(" \t\r\n", p + key.size());
    if (p == std::string::npos || json[p] != ':') return 0;
    p = json.find_first_not_of(" \t\r\n", p + 1);
    if (p == std::string::npos || json[p] != '"') return 0;
    const size_t end = json.find('"', ++p);
    return end == std::string::npos ? 0 : parseVersion(json.substr(p, end - p).c_str());
}
