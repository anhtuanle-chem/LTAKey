// Cửa sổ Cài đặt AI: API key và model.
#include <string>

#include "ai_check.h"
#include "guide_window.h"
#include "http.h"
#include "ui.h"

namespace {

class AiWindow : public Dialog {
public:
    AiWindow() : config_(loadAiConfig()) { current = this; }
    ~AiWindow() override {
        current = nullptr;
        SecureZeroMemory(config_.key.data(), config_.key.size() * sizeof(wchar_t));
    }
    static AiWindow* current;

private:
    enum { kKey = 100, kGetKey, kModel, kTest, kForget, kGuide, kStatus };

    void build() override {
        label(T(L"Dùng Claude của Anthropic để kiểm tra chính tả theo ngữ cảnh. Bạn cần API key riêng; phí tính vào tài khoản API đó. "
                L"Văn bản chỉ được gửi đi khi bạn bấm \"Kiểm tra bằng AI\".",
                L"Uses Anthropic's Claude to check spelling in context. You need your own API key, and usage is billed to that API account. "
                L"Text is sent only when you click \"Check with AI\"."), 16, 12, 448, 54);

        label(T(L"API key", L"API key"), 16, 79, 60);
        HWND key = add(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL | ES_PASSWORD, kKey, 80, 74, 280, 30, WS_EX_CLIENTEDGE);
        SendMessageW(key, EM_SETLIMITTEXT, 500, 0);
        hint(key, config_.key.empty() ? T(L"Dán key vào đây", L"Paste your key here")
                                      : T(L"Đã lưu một key. Dán key mới để thay", L"A key is saved. Paste a new one to replace it"));
        tip(key, T(L"Key được mã hoá theo tài khoản Windows của bạn rồi lưu trong ai.ini cạnh LTAKey.exe. Chép file này sang máy khác thì không đọc được.",
                   L"The key is encrypted for your Windows account and saved in ai.ini next to LTAKey.exe. The file cannot be read on another computer."));
        tip(button(T(L"Lấy key...", L"Get a key..."), kGetKey, 368, 74, 96, false, 30),
            T(L"Mở Claude Console trong trình duyệt để tạo API key. Bạn đăng nhập và tạo key ở đó.",
              L"Opens the Claude Console in your browser, where you sign in and create an API key."));

        label(T(L"Model", L"Model"), 16, 119, 60);
        tip(combo(kModel, 80, 115, 280), T(L"Opus kỹ nhất. Sonnet và Haiku rẻ hơn, trả lời nhanh hơn nhưng có thể bỏ sót lỗi.",
                                           L"Opus is the most thorough. Sonnet and Haiku cost less and may miss some mistakes."));
        int chosen = 0;
        for (int i = 0; i < kAiModelCount; ++i) {
            addItem(kModel, T(kAiModels[i].vi, kAiModels[i].en));
            if (config_.model == kAiModels[i].id) chosen = i;
        }
        select(kModel, chosen);

        add(L"STATIC", L"", SS_NOPREFIX, kStatus, 16, 156, 448, 40);
        tip(button(T(L"Thử key", L"Test key"), kTest, 16, 204, 80),
            T(L"Hỏi Anthropic xem key và model có dùng được không. Không tốn phí.", L"Asks Anthropic whether the key and model work. Free of charge."));
        tip(button(T(L"Xoá key", L"Forget key"), kForget, 104, 204, 84), T(L"Xoá key đã lưu khỏi máy này.", L"Deletes the saved key from this computer."));
        button(T(L"Hướng dẫn", L"Guide"), kGuide, 196, 204, 88);
        button(T(L"Lưu", L"Save"), IDOK, 292, 204, 82, true);
        button(T(L"Huỷ", L"Cancel"), IDCANCEL, 382, 204, 82);
        EnableWindow(item(kForget), !config_.key.empty());
    }

    // Lấy từ các ô. Trả về false nếu key chưa dùng được, đã báo cho người dùng.
    bool collect(AiConfig& c, bool needKey) {
        c = config_;
        c.model = kAiModels[selected(kModel)].id;
        std::wstring typed = text(kKey);
        while (!typed.empty() && typed.back() <= L' ') typed.pop_back();
        while (!typed.empty() && typed.front() <= L' ') typed.erase(0, 1);
        if (!typed.empty()) c.key = typed;
        if (typed.empty() ? !needKey || !c.key.empty() : aiKeyLooksValid(typed)) return true;
        warn(typed.empty() ? T(L"Hãy dán API key trước.", L"Paste an API key first.")
                           : T(L"Đây không giống một API key. Hãy chép lại cả key, không có dấu cách.",
                               L"This does not look like an API key. Copy the whole key again, without spaces."));
        SetFocus(item(kKey));
        return false;
    }
    void status(const wchar_t* text) { SetWindowTextW(item(kStatus), text); }

    void posted(WPARAM, LPARAM) override {
        if (!job_ || !job_->done) return;
        const vk::AiReply reply = job_->reply;
        job_.reset();
        EnableWindow(item(kTest), TRUE);
        status(reply.status == vk::AiStatus::Ok ? T(L"Key và model này dùng được. Bấm Lưu để giữ lại.", L"The key and model work. Click Save to keep them.") : L"");
        if (reply.status != vk::AiStatus::Ok) warn(aiErrorText(reply));
    }
    void help() override { showGuide(Guide::Ai); }

    void command(int id, int) override {
        AiConfig c;
        switch (id) {
            case IDCANCEL: return close();
            case IDOK:
                if (!collect(c, false)) return;
                if (!saveAiConfig(c)) return warn(T(L"Không lưu được file ai.ini.", L"Could not save ai.ini."));
                return close();
            case kGetKey: return openWebPage(L"https://platform.claude.com/settings/keys");
            case kGuide: return showGuide(Guide::Ai);
            case kForget:
                config_.key.clear();
                if (!saveAiConfig(config_)) return warn(T(L"Không lưu được file ai.ini.", L"Could not save ai.ini."));
                SetFocus(item(kKey));
                EnableWindow(item(kForget), FALSE);
                return status(T(L"Đã xoá key khỏi máy này. Muốn huỷ hẳn key, hãy xoá nó trong Claude Console.",
                                L"The key was deleted from this computer. To revoke it, delete it in the Claude Console."));
            case kTest:
                if (!collect(c, true)) return;
                job_ = startAiKeyTest(hwnd_, kPosted, c);
                if (!job_) return warn(T(L"Không bắt đầu được, hãy thử lại.", L"Could not start, try again."));
                EnableWindow(item(kTest), FALSE);
                return status(T(L"Đang hỏi Anthropic...", L"Asking Anthropic..."));
        }
    }

    AiConfig config_;
    std::shared_ptr<AiJob> job_;
};
AiWindow* AiWindow::current = nullptr;

}  // namespace

void showAiSettings() {
    if (AiWindow::current) return AiWindow::current->front();
    (new AiWindow)->open(GetModuleHandleW(nullptr), T(L"Cài đặt AI", L"AI settings"), 480, 248);
}
