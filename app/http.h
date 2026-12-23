// Gọi HTTPS và mở trang web. Chỉ dùng khi người dùng bấm nút cần mạng, hoặc để kiểm tra bản mới (tắt được).
#pragma once
#include <windows.h>

#include <string>

struct HttpReply {
    DWORD status = 0;   // 0: không nối được
    std::string body;
};

// Chặn tới khi xong, nên gọi trong luồng riêng. headers: mỗi dòng kết thúc bằng \r\n.
// followRedirects = false khi headers có khoá, để khoá không bị chuyển tới máy chủ khác.
HttpReply https(const wchar_t* method, const wchar_t* host, const std::wstring& path, const std::wstring& headers,
                const std::string& body, bool followRedirects, int answerSeconds, size_t largest = 4 * 1024 * 1024);
void openWebPage(const std::wstring& url);
