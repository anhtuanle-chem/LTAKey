// Kiểm tra chính tả bằng AI của nhiều hãng, dùng API key của người dùng. Chỉ gửi văn bản khi được gọi.
#pragma once
#include <windows.h>

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "ai_spelling.h"

struct AiProvider {
    const wchar_t *id, *name;         // id: tên mục trong ai.ini
    const wchar_t *host, *base;       // địa chỉ API
    const wchar_t* keyPage;           // trang tạo API key
    vk::AiApi api;
    bool free;                        // có gói miễn phí
    const wchar_t *shortVi, *shortEn; // một dòng cho hãng miễn phí
    const wchar_t *noteVi, *noteEn;   // giá và quyền riêng tư, hiện khi chọn
    std::vector<const wchar_t*> models;   // model đầu là mặc định. Thử key xong sẽ có danh sách đầy đủ
    const wchar_t* quick = nullptr;   // model nhanh nhất, dùng khi soát lúc đang gõ. nullptr: dùng model đã chọn
    bool effort = false;              // hiểu reasoning_effort, để model nghĩ ít hơn khi soát lúc đang gõ
    int pace = 14;                    // số lần tối đa mỗi phút khi soát lúc đang gõ. Dưới 8: chỉ gửi khi ngừng tay
};
const std::vector<AiProvider>& aiProviders();

struct AiConfig {
    int provider = 0;     // chỉ số trong aiProviders()
    std::wstring key;     // lưu trong ai.ini, đã mã hoá theo tài khoản Windows
    std::wstring model;
    bool grammar = false; // tìm cả lỗi ngữ pháp, chung cho mọi hãng
};
constexpr size_t kAiTextLimit = 20000;   // số chữ cái tối đa một lần gửi

AiConfig loadAiConfig(int provider = -1);   // -1: hãng đang dùng. Mỗi hãng giữ key riêng
bool saveAiConfig(const AiConfig& c);        // và chọn hãng này để dùng. key rỗng: xoá key
bool aiKeyLooksValid(const std::wstring& key);

struct AiJob {
    std::atomic<bool> done{false};
    // Chỉ đọc khi done
    vk::AiReply reply;
    bool skipped = false;               // đang ở ô mật khẩu nên không gửi gì
    int ms = 0;                         // từ lúc bắt đầu tới lúc có câu trả lời
    std::vector<std::wstring> models;   // khi thử key
};
// Làm trong luồng riêng, xong thì gửi message tới window. Bỏ con trỏ là bỏ kết quả. nullptr: không bắt đầu được.
std::shared_ptr<AiJob> startAiSpelling(HWND window, UINT message, const AiConfig& c, const std::u16string& text, bool modernTone,
                                       bool typing = false, unsigned field = 0);   // typing: soát khi đang gõ, bỏ qua ô mật khẩu
// field: số của ô đang gõ, đổi mỗi khi có thể đã sang ô khác. Cùng số thì khỏi hỏi lại ứng dụng xem có phải ô mật khẩu.
void warmAiConnection(int provider);   // mở sẵn kết nối, không gửi chữ hay key nào
std::shared_ptr<AiJob> startAiKeyTest(HWND window, UINT message, const AiConfig& c);   // lấy danh sách model rồi soát thử một câu mẫu
std::wstring aiErrorText(const vk::AiReply& reply, int provider);
std::wstring aiErrorShort(const vk::AiReply& reply, int provider);   // vài chữ, cho ô trạng thái
