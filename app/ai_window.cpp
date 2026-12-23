// Cửa sổ Cài đặt AI: chọn hãng, API key và model.
#include <algorithm>
#include <string>

#include "ai_check.h"
#include "guide_window.h"
#include "http.h"
#include "ui.h"

namespace {

class AiWindow : public Dialog {
public:
    AiWindow(std::function<void()> saved, int provider) : config_(loadAiConfig(provider)), saved_(std::move(saved)) { current = this; }
    ~AiWindow() override {
        current = nullptr;
        SecureZeroMemory(config_.key.data(), config_.key.size() * sizeof(wchar_t));
    }
    static AiWindow* current;
    void show(int provider) {   // đang mở mà được gọi lại
        front();
        if (provider < 0 || provider == config_.provider) return;
        select(kProvider, provider);
        changeProvider();
    }

private:
    enum { kKey = 100, kGetKey, kModel, kTest, kForget, kGuide, kStatus, kProvider, kNote };

    void build() override {
        card(12, 12, 476, 3, 42);
        auto name = [&](const wchar_t* text, int y) { add(L"STATIC", text, SS_NOPREFIX | SS_CENTERIMAGE, -1, 26, y, 80, 30); };
        name(T(L"Dịch vụ", L"Provider"), 18);
        combo(kProvider, 110, 18, 366, 30);
        for (const AiProvider& p : aiProviders())
            addItem(kProvider, (std::wstring(p.name) + (p.free ? T(L"  \u00B7  có gói miễn phí", L"  \u00B7  free tier") : L"")).c_str());
        select(kProvider, config_.provider);
        tip(kProvider, T(L"Mỗi dịch vụ giữ key riêng, nên bạn có thể nhập vài key rồi đổi qua lại.", L"Each provider keeps its own key, so you can enter several and switch between them."));

        name(L"API key", 60);
        HWND key = add(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL | ES_PASSWORD, kKey, 110, 60, 256, 30, WS_EX_CLIENTEDGE);
        SendMessageW(key, EM_SETLIMITTEXT, 500, 0);
        hint(key, L"");
        tip(key, T(L"Key được mã hoá theo tài khoản Windows của bạn rồi lưu trong ai.ini cạnh LTAKey.exe. Chép file này sang máy khác thì không đọc được.",
                   L"The key is encrypted for your Windows account and saved in ai.ini next to LTAKey.exe. The file cannot be read on another computer."));
        tip(button(L"", kGetKey, 374, 60, 102, false, 30),
            T(L"Mở trang của dịch vụ này trong trình duyệt. Bạn đăng nhập và tạo key ở đó, rồi chép về ô bên cạnh.",
              L"Opens this provider's page in your browser. Sign in, create a key there and paste it here."));

        name(T(L"Model", L"Model"), 102);
        tip(combo(kModel, 110, 102, 366, 30), T(L"Bấm \"Thử key\" để lấy danh sách model mới nhất của tài khoản bạn. Model lớn kỹ hơn nhưng chậm và tốn hơn.",
                                               L"Click \"Test key\" to get the models your account can use. Larger models are more thorough but slower and cost more."));

        add(L"STATIC", L"", SS_NOPREFIX, kNote, 16, 148, 468, 38);
        add(L"STATIC", L"", SS_NOPREFIX, kStatus, 16, 190, 468, 38);
        tip(button(T(L"Thử key", L"Test key"), kTest, 12, 236, 88),
            T(L"Lấy danh sách model rồi nhờ AI soát thử một câu mẫu có sẵn, để biết chắc key và model chạy được. Tốn một lượt dùng rất nhỏ.",
              L"Gets the model list, then asks the AI to check a built-in sample sentence, so you know the key and model really work. Uses one very small request."));
        tip(button(T(L"Xoá key", L"Forget key"), kForget, 108, 236, 88), T(L"Xoá key của dịch vụ này khỏi máy.", L"Deletes this provider's key from this computer."));
        button(T(L"Hướng dẫn", L"Guide"), kGuide, 204, 236, 92);
        button(T(L"Lưu", L"Save"), IDOK, 304, 236, 88, true);
        button(T(L"Huỷ", L"Cancel"), IDCANCEL, 400, 236, 88);
        showProvider();
    }

    const AiProvider& provider() const { return aiProviders()[config_.provider]; }
    void changeProvider() {
        stopTest();
        config_ = loadAiConfig(selected(kProvider));
        showProvider();
    }
    void showProvider() {
        const AiProvider& p = provider();
        SetWindowTextW(item(kKey), L"");
        hint_ = config_.key.empty() ? T(L"Dán key vào đây", L"Paste your key here") : T(L"Đã lưu một key. Dán key mới để thay", L"A key is saved. Paste a new one to replace it");
        hint(item(kKey), hint_);
        InvalidateRect(item(kKey), nullptr, TRUE);
        SetWindowTextW(item(kGetKey), p.free ? T(L"Lấy key miễn phí", L"Get a free key") : T(L"Lấy key...", L"Get a key..."));
        SetWindowTextW(item(kNote), T(p.noteVi, p.noteEn));
        EnableWindow(item(kForget), !config_.key.empty());
        models_.assign(p.models.begin(), p.models.end());
        showModels();
        status(L"");
    }
    void showModels() {
        SendMessageW(item(kModel), CB_RESETCONTENT, 0, 0);
        int chosen = -1;
        for (size_t i = 0; i < models_.size(); ++i)
            if (models_[i] == config_.model) chosen = static_cast<int>(i);
        if (chosen < 0) {
            models_.insert(models_.begin(), config_.model);
            chosen = 0;
        }
        for (const std::wstring& m : models_) addItem(kModel, m.c_str());
        select(kModel, chosen);
    }

    // Lấy từ các ô. Trả về false nếu key chưa dùng được, đã báo cho người dùng.
    bool collect(AiConfig& c, bool needKey) {
        c = config_;
        c.model = models_[selected(kModel)];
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
    void status(const std::wstring& text) { SetWindowTextW(item(kStatus), text.c_str()); }
    void stopTest() {
        job_.reset();
        EnableWindow(item(kTest), TRUE);
    }

    void posted(WPARAM, LPARAM) override {
        if (!job_ || !job_->done) return;
        const std::shared_ptr<AiJob> job = job_;
        stopTest();
        status(L"");
        config_.model = models_[selected(kModel)];
        bool known = job->models.empty();
        for (const std::wstring& m : job->models) known = known || m == config_.model;
        if (!job->models.empty()) {
            models_ = job->models;
            showModels();
        }
        if (job->reply.status != vk::AiStatus::Ok) {
            if (!job->models.empty()) status(T(L"Key đúng, nhưng AI chưa soát được câu thử. Hãy chọn model khác rồi thử lại.",
                                               L"The key is right, but the AI could not check the sample. Choose another model and test again."));
            return warn(aiErrorText(job->reply, config_.provider));
        }
        const std::wstring seconds = std::to_wstring(job->ms / 1000) + T(L",", L".") + std::to_wstring(job->ms / 100 % 10);
        const bool right = std::any_of(job->reply.fixes.begin(), job->reply.fixes.end(), [](const vk::AiFix& f) { return f.right.find(u"giành") != std::u16string::npos; });
        const std::wstring done = right ? T(L"Dùng được. AI đã sửa đúng câu thử sau ", L"It works. The AI fixed the sample in ") + seconds + T(L" giây. Bấm Lưu để giữ lại.", L" seconds. Click Save to keep it.")
                                        : T(L"Key dùng được, trả lời sau ", L"The key works and answered in ") + seconds + T(L" giây, nhưng AI bỏ sót lỗi trong câu thử. Model khác có thể tốt hơn.", L" seconds, but the AI missed the sample mistake. Another model may do better.");
        status(known ? done
                     : T(L"Key dùng được, nhưng model đang chọn không có trong danh sách của tài khoản. Hãy chọn model khác.",
                         L"The key works, but the chosen model is not in your account's list. Choose another model."));
    }
    void help() override { showGuide(Guide::Ai); }

    bool save(const AiConfig& c) {
        if (saveAiConfig(c)) return true;
        warn(T(L"Không lưu được file ai.ini.", L"Could not save ai.ini."));
        return false;
    }

    void command(int id, int code) override {
        AiConfig c;
        switch (id) {
            case IDCANCEL: return close();
            case IDOK: {
                if (!collect(c, false) || !save(c)) return;
                const std::function<void()> saved = saved_;
                close();
                if (saved) saved();
                return;
            }
            case kProvider:
                if (code == CBN_SELCHANGE && selected(kProvider) != config_.provider) changeProvider();
                return;
            case kGetKey: return openWebPage(provider().keyPage);
            case kGuide: return showGuide(Guide::Ai);
            case kForget:
                c = loadAiConfig(config_.provider);
                c.key.clear();
                if (!save(c)) return;
                config_.key.clear();
                SetFocus(item(kKey));
                showProvider();
                if (saved_) saved_();
                return status(T(L"Đã xoá key khỏi máy này. Muốn huỷ hẳn key, hãy xoá nó trên trang của dịch vụ.",
                                L"The key was deleted from this computer. To revoke it, delete it on the provider's site."));
            case kTest:
                if (!collect(c, true)) return;
                job_ = startAiKeyTest(hwnd_, kPosted, c);
                if (!job_) return warn(T(L"Không bắt đầu được, hãy thử lại.", L"Could not start, try again."));
                EnableWindow(item(kTest), FALSE);
                return status(T(L"Đang hỏi máy chủ...", L"Asking the server..."));
        }
    }

    AiConfig config_;   // key đã lưu của dịch vụ đang chọn
    std::function<void()> saved_;
    const wchar_t* hint_ = L"";
    std::vector<std::wstring> models_;
    std::shared_ptr<AiJob> job_;
};
AiWindow* AiWindow::current = nullptr;

}  // namespace

void showAiSettings(std::function<void()> saved, int provider) {
    if (AiWindow::current) return AiWindow::current->show(provider);
    (new AiWindow(std::move(saved), provider))->open(GetModuleHandleW(nullptr), T(L"Trợ lý AI", L"AI assistant"), 500, 276);
}
