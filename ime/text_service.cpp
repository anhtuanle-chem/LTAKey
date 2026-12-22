// Bộ gõ dạng IME (Text Services Framework). Windows nạp DLL này vào từng ứng dụng.
// Không ghi lại phím đã gõ, không dùng mạng, chỉ đọc cài đặt do LTAKey.exe để trong registry.
#include <windows.h>
#include <msctf.h>
#include <olectl.h>

#include <iterator>
#include <mutex>
#include <new>
#include <sstream>
#include <string>
#include <utility>

#include "ime_state.h"
#include "inline_text.h"

namespace {

// {2F7B8E15-C94D-4A60-8D3B-E6015F9A72C8}
constexpr GUID kPlainAttribute = {0x2f7b8e15, 0xc94d, 0x4a60, {0x8d, 0x3b, 0xe6, 0x01, 0x5f, 0x9a, 0x72, 0xc8}};

long g_objects = 0;
std::mutex g_engineLock;   // ukengine có bảng toàn cục dùng chung giữa các luồng

template <class T>
class Ptr {   // con trỏ COM tối giản
public:
    Ptr() = default;
    explicit Ptr(T* p) : p_(p) { if (p_) p_->AddRef(); }
    Ptr(const Ptr& o) : Ptr(o.p_) {}
    ~Ptr() { reset(); }
    Ptr& operator=(const Ptr& o) { Ptr t(o); std::swap(p_, t.p_); return *this; }
    void reset() { if (T* p = std::exchange(p_, nullptr)) p->Release(); }
    T** put() { reset(); return &p_; }
    T* get() const { return p_; }
    T* operator->() const { return p_; }
    explicit operator bool() const { return p_ != nullptr; }
private:
    T* p_ = nullptr;
};

template <class T, class From>
Ptr<T> as(From* p) {
    Ptr<T> out;
    if (p) p->QueryInterface(__uuidof(T), reinterpret_cast<void**>(out.put()));
    return out;
}

// Chữ đang soạn trông như chữ thường, không gạch chân
class PlainAttribute : public ITfDisplayAttributeInfo {
public:
    PlainAttribute() { InterlockedIncrement(&g_objects); }
    STDMETHODIMP QueryInterface(REFIID id, void** out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (id != IID_IUnknown && id != IID_ITfDisplayAttributeInfo) return E_NOINTERFACE;
        *out = static_cast<ITfDisplayAttributeInfo*>(this);
        AddRef();
        return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&refs_); }
    STDMETHODIMP_(ULONG) Release() override {
        long n = InterlockedDecrement(&refs_);
        if (!n) delete this;
        return n;
    }
    STDMETHODIMP GetGUID(GUID* g) override { if (!g) return E_INVALIDARG; *g = kPlainAttribute; return S_OK; }
    STDMETHODIMP GetDescription(BSTR* s) override {
        if (!s) return E_INVALIDARG;
        *s = SysAllocString(L"LTAKey");
        return *s ? S_OK : E_OUTOFMEMORY;
    }
    STDMETHODIMP GetAttributeInfo(TF_DISPLAYATTRIBUTE* a) override {
        if (!a) return E_INVALIDARG;
        *a = {};
        a->crText.type = a->crBk.type = a->crLine.type = TF_CT_NONE;
        a->lsStyle = TF_LS_NONE;
        a->bAttr = TF_ATTR_INPUT;
        return S_OK;
    }
    STDMETHODIMP SetAttributeInfo(const TF_DISPLAYATTRIBUTE*) override { return E_NOTIMPL; }
    STDMETHODIMP Reset() override { return S_OK; }
private:
    ~PlainAttribute() { InterlockedDecrement(&g_objects); }
    long refs_ = 1;
};

class AttributeList : public IEnumTfDisplayAttributeInfo {
public:
    explicit AttributeList(bool done = false) : done_(done) { InterlockedIncrement(&g_objects); }
    STDMETHODIMP QueryInterface(REFIID id, void** out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (id != IID_IUnknown && id != IID_IEnumTfDisplayAttributeInfo) return E_NOINTERFACE;
        *out = static_cast<IEnumTfDisplayAttributeInfo*>(this);
        AddRef();
        return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&refs_); }
    STDMETHODIMP_(ULONG) Release() override {
        long n = InterlockedDecrement(&refs_);
        if (!n) delete this;
        return n;
    }
    STDMETHODIMP Clone(IEnumTfDisplayAttributeInfo** out) override {
        if (!out) return E_INVALIDARG;
        *out = new (std::nothrow) AttributeList(done_);
        return *out ? S_OK : E_OUTOFMEMORY;
    }
    STDMETHODIMP Next(ULONG count, ITfDisplayAttributeInfo** out, ULONG* fetched) override {
        ULONG n = 0;
        if (count && out && !done_) {
            out[0] = new (std::nothrow) PlainAttribute;
            if (!out[0]) return E_OUTOFMEMORY;
            done_ = true;
            n = 1;
        }
        if (fetched) *fetched = n;
        return n == count ? S_OK : S_FALSE;
    }
    STDMETHODIMP Reset() override { done_ = false; return S_OK; }
    STDMETHODIMP Skip(ULONG count) override { if (count) done_ = true; return S_OK; }
private:
    ~AttributeList() { InterlockedDecrement(&g_objects); }
    long refs_ = 1;
    bool done_;
};

class TextService : public ITfTextInputProcessorEx, public ITfKeyEventSink, public ITfThreadMgrEventSink,
                    public ITfTextEditSink, public ITfCompositionSink, public ITfDisplayAttributeProvider {
public:
    TextService() { InterlockedIncrement(&g_objects); }

    // ---- IUnknown ----
    STDMETHODIMP QueryInterface(REFIID id, void** out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (id == IID_IUnknown || id == IID_ITfTextInputProcessor || id == IID_ITfTextInputProcessorEx)
            *out = static_cast<ITfTextInputProcessorEx*>(this);
        else if (id == IID_ITfKeyEventSink) *out = static_cast<ITfKeyEventSink*>(this);
        else if (id == IID_ITfThreadMgrEventSink) *out = static_cast<ITfThreadMgrEventSink*>(this);
        else if (id == IID_ITfTextEditSink) *out = static_cast<ITfTextEditSink*>(this);
        else if (id == IID_ITfCompositionSink) *out = static_cast<ITfCompositionSink*>(this);
        else if (id == IID_ITfDisplayAttributeProvider) *out = static_cast<ITfDisplayAttributeProvider*>(this);
        else return E_NOINTERFACE;
        AddRef();
        return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&refs_); }
    STDMETHODIMP_(ULONG) Release() override {
        long n = InterlockedDecrement(&refs_);
        if (!n) delete this;
        return n;
    }

    // ---- Bật / tắt ----
    STDMETHODIMP Activate(ITfThreadMgr* mgr, TfClientId id) override { return ActivateEx(mgr, id, 0); }
    STDMETHODIMP ActivateEx(ITfThreadMgr* mgr, TfClientId id, DWORD) override {
        if (!mgr) return E_INVALIDARG;
        mgr_ = Ptr<ITfThreadMgr>(mgr);
        client_ = id;
        if (auto keys = as<ITfKeystrokeMgr>(mgr))
            keysAdvised_ = SUCCEEDED(keys->AdviseKeyEventSink(id, static_cast<ITfKeyEventSink*>(this), TRUE));
        if (auto source = as<ITfSource>(mgr))
            source->AdviseSink(IID_ITfThreadMgrEventSink, static_cast<ITfThreadMgrEventSink*>(this), &focusCookie_);
        Ptr<ITfCategoryMgr> categories;
        if (SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER, IID_ITfCategoryMgr,
                                       reinterpret_cast<void**>(categories.put()))))
            categories->RegisterGUID(kPlainAttribute, &attribute_);
        Ptr<ITfDocumentMgr> doc;
        if (SUCCEEDED(mgr->GetFocus(doc.put())) && doc) watch(doc.get());
        lastDoc_ = doc.get();
        return S_OK;
    }
    STDMETHODIMP Deactivate() override {
        finishNow();
        watch(nullptr);
        if (mgr_) {
            if (auto source = as<ITfSource>(mgr_.get()); source && focusCookie_ != TF_INVALID_COOKIE)
                source->UnadviseSink(focusCookie_);
            if (auto keys = as<ITfKeystrokeMgr>(mgr_.get()); keys && keysAdvised_) keys->UnadviseKeyEventSink(client_);
        }
        focusCookie_ = TF_INVALID_COOKIE;
        keysAdvised_ = false;
        composition_.reset();
        compositionContext_.reset();
        mgr_.reset();
        client_ = TF_CLIENTID_NULL;
        return S_OK;
    }

    // ---- Phím ----
    STDMETHODIMP OnSetFocus(BOOL) override { return S_OK; }

    // Quyết định ở đây, vì chỉ khi trả về FALSE thì ứng dụng mới nhận được phím gốc.
    // Một lần bấm có thể được hỏi nhiều lần rồi mới tới OnKeyDown, nên phím đã xử lý được nhớ lại
    // cho tới OnKeyDown hoặc khi nhả phím. Không so GetMessageTime(): Windows hỏi từ trong hook,
    // lúc đó thời điểm của message còn là của message trước.
    STDMETHODIMP OnTestKeyDown(ITfContext* context, WPARAM key, LPARAM info, BOOL* eaten) override {
        if (!eaten) return E_INVALIDARG;
        *eaten = FALSE;
        if (!context) return S_OK;
        if (!(tested_ && key == testedKey_ && pressBits(info) == testedBits_)) {
            if (tested_ && step_.eat) edit(context, step_, true);   // phím trước bị ứng dụng bỏ dở
            tested_ = false;
            step_ = process(context, key, info);
            resend_ = false;
            // Ô nhập kiểu cũ nhận chữ của IME qua WM_CHAR gửi sau, nên phím kết thúc từ sẽ vượt lên trước.
            // Dấu câu thì chèn luôn cùng từ; phím khác thì chốt từ xong mới gửi lại.
            // Chrome và ứng dụng dùng nhân Chrome giữ đúng thứ tự, nên phím tắt cứ để đi thẳng.
            const bool command = down(VK_CONTROL) || down(VK_MENU) || down(VK_LWIN) || down(VK_RWIN);
            if (!step_.eat && step_.end && key != VK_PACKET && transitory(context) && !(command && chromium(context))) {
                const char16_t ch = command || key == VK_RETURN || key == VK_TAB || key == VK_BACK ? 0 : toChar(key, info);
                step_.eat = true;
                if (ch) {
                    step_.text += ch;
                    step_.same = false;
                } else {
                    resend_ = true;
                    for (size_t i = 0; i < std::size(kModifiers); ++i) held_[i] = down(kModifiers[i]);
                }
            }
            testedKey_ = key;
            testedBits_ = pressBits(info);
            tested_ = true;
            if (!step_.eat && step_.end) edit(context, step_, true);
        }
        *eaten = step_.eat;
        return S_OK;
    }
    STDMETHODIMP OnKeyDown(ITfContext* context, WPARAM key, LPARAM info, BOOL* eaten) override {
        if (!eaten) return E_INVALIDARG;
        if (tested_ && key == testedKey_) {
            *eaten = step_.eat;
        } else {
            HRESULT hr = OnTestKeyDown(context, key, info, eaten);
            if (FAILED(hr)) return hr;
        }
        tested_ = false;
        if (*eaten && context) {
            edit(context, step_, false);
            if (std::exchange(resend_, false)) sendKey(key, info);
        }
        return S_OK;
    }
    STDMETHODIMP OnTestKeyUp(ITfContext* context, WPARAM key, LPARAM info, BOOL* eaten) override {
        return OnKeyUp(context, key, info, eaten);
    }
    STDMETHODIMP OnKeyUp(ITfContext*, WPARAM key, LPARAM, BOOL* eaten) override {
        if (!eaten) return E_INVALIDARG;
        *eaten = FALSE;
        if (key == testedKey_ && !step_.eat) tested_ = false;
        return S_OK;
    }
    STDMETHODIMP OnPreservedKey(ITfContext*, REFGUID, BOOL* eaten) override {
        if (!eaten) return E_INVALIDARG;
        *eaten = FALSE;
        return S_OK;
    }

    // ---- Đổi ô nhập ----
    STDMETHODIMP OnInitDocumentMgr(ITfDocumentMgr*) override { return S_OK; }
    STDMETHODIMP OnUninitDocumentMgr(ITfDocumentMgr*) override { return S_OK; }
    STDMETHODIMP OnSetFocus(ITfDocumentMgr* now, ITfDocumentMgr*) override {
        // Excel gặp chữ đầu tiên thì chuyển từ lưới sang ô sửa: focus tắt rồi bật lại trên cùng văn bản.
        // Chốt chữ lúc đó là mất chữ. Ứng dụng kiểu cũ rời ô nhập thật thì tự chốt (OnCompositionTerminated).
        if (composition_ && compositionContext_ && transitory(compositionContext_.get())) {
            Ptr<ITfDocumentMgr> doc;
            if (!now || (SUCCEEDED(compositionContext_->GetDocumentMgr(doc.put())) && doc.get() == now)) return S_OK;
        }
        // Tương tự, Enter trong Excel làm focus tắt rồi bật lại: vẫn nhớ là vừa xuống dòng để viết hoa
        const bool keep = !composition_ && composer_.newLine() && (!now || now == lastDoc_);
        if (now) lastDoc_ = now;
        if (keep) tested_ = false;
        else finishNow();
        watch(now);
        return S_OK;
    }
    STDMETHODIMP OnPushContext(ITfContext*) override { return S_OK; }
    STDMETHODIMP OnPopContext(ITfContext*) override { return S_OK; }

    // Con trỏ nhảy ra ngoài từ đang soạn, hoặc từ đó bị bôi đen: chốt lại
    STDMETHODIMP OnEndEdit(ITfContext* context, TfEditCookie ec, ITfEditRecord* record) override {
        BOOL changed = FALSE;
        if (!composition_ || !record || FAILED(record->GetSelectionStatus(&changed)) || !changed) return S_OK;
        TF_SELECTION selection{};
        ULONG count = 0;
        if (FAILED(context->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &selection, &count)) || !count) return S_OK;
        Ptr<ITfRange> word;
        LONG start = 0, end = 0;
        BOOL caret = TRUE;
        selection.range->IsEmpty(ec, &caret);
        if (SUCCEEDED(composition_->GetRange(word.put())) && word &&
            SUCCEEDED(selection.range->CompareStart(ec, word.get(), TF_ANCHOR_START, &start)) &&
            SUCCEEDED(selection.range->CompareEnd(ec, word.get(), TF_ANCHOR_END, &end)) && (start < 0 || end > 0 || !caret))
            finishNow();
        selection.range->Release();
        return S_OK;
    }
    STDMETHODIMP OnCompositionTerminated(TfEditCookie, ITfComposition* composition) override {
        if (composition == composition_.get()) {
            composition_.reset();
            compositionContext_.reset();
            std::lock_guard<std::mutex> lock(g_engineLock);
            text_.abandon();
        }
        return S_OK;
    }

    // ---- Kiểu hiển thị ----
    STDMETHODIMP EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo** out) override {
        if (!out) return E_INVALIDARG;
        *out = new (std::nothrow) AttributeList;
        return *out ? S_OK : E_OUTOFMEMORY;
    }
    STDMETHODIMP GetDisplayAttributeInfo(REFGUID id, ITfDisplayAttributeInfo** out) override {
        if (!out) return E_INVALIDARG;
        *out = nullptr;
        if (id != kPlainAttribute) return E_INVALIDARG;
        *out = new (std::nothrow) PlainAttribute;
        return *out ? S_OK : E_OUTOFMEMORY;
    }

private:
    using Step = vk::InlineText::Step;
    static constexpr WORD kModifiers[] = {VK_CONTROL, VK_SHIFT, VK_MENU, VK_LWIN, VK_RWIN};
    static bool transitory(ITfContext* context) {
        TF_STATUS status{};
        return SUCCEEDED(context->GetStatus(&status)) && (status.dwStaticFlags & TF_SS_TRANSITORY);
    }

    static bool chromium(ITfContext* context) {
        Ptr<ITfContextView> view;
        HWND window = nullptr;
        wchar_t name[32] = L"";
        return SUCCEEDED(context->GetActiveView(view.put())) && view && SUCCEEDED(view->GetWnd(&window)) &&
               GetClassNameW(window, name, static_cast<int>(std::size(name))) && !wcsncmp(name, L"Chrome_", 7);
    }

    // Gửi lại phím đã giữ. Bấm nhanh thì Ctrl, Shift... có thể đã nhả trước lúc này: bấm kèm lại,
    // nếu không Ctrl+A thành chữ "a" và Shift+Enter thành Enter.
    void sendKey(WPARAM key, LPARAM info) const {
        INPUT in[2 + 2 * std::size(kModifiers)]{};
        UINT n = 0;
        auto add = [&](WORD vk, WORD scan, DWORD flags) {
            in[n].type = INPUT_KEYBOARD;
            in[n].ki.wVk = vk;
            in[n].ki.wScan = scan;
            in[n].ki.dwFlags = flags;
            in[n++].ki.dwExtraInfo = kSelfTag;
        };
        bool again[std::size(kModifiers)];
        auto modifier = [&](size_t i, DWORD flags) {
            const WORD vk = kModifiers[i];
            if (again[i]) add(vk, static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC)),
                              flags | (vk == VK_LWIN || vk == VK_RWIN ? KEYEVENTF_EXTENDEDKEY : 0));
        };
        for (size_t i = 0; i < std::size(kModifiers); ++i) {
            again[i] = held_[i] && GetAsyncKeyState(kModifiers[i]) >= 0;
            modifier(i, 0);
        }
        const WORD scan = static_cast<WORD>((info >> 16) & 0xFF);
        const DWORD extended = (info & 0x01000000) ? KEYEVENTF_EXTENDEDKEY : 0;
        add(static_cast<WORD>(key), scan, extended);
        add(static_cast<WORD>(key), scan, extended | KEYEVENTF_KEYUP);
        for (size_t i = std::size(kModifiers); i-- > 0;) modifier(i, KEYEVENTF_KEYUP);
        SendInput(n, in, sizeof(INPUT));
    }

    static LPARAM pressBits(LPARAM info) { return info & 0x41FF0000; }   // mã quét, phím giữ lặp lại

    // Việc sửa văn bản, chạy khi ứng dụng cho phép
    class EditSession : public ITfEditSession {
    public:
        EditSession(TextService* s, ITfContext* c, Step step) : service_(s), context_(c), step_(std::move(step)) {
            service_->AddRef();
        }
        STDMETHODIMP QueryInterface(REFIID id, void** out) override {
            if (!out) return E_POINTER;
            *out = nullptr;
            if (id != IID_IUnknown && id != IID_ITfEditSession) return E_NOINTERFACE;
            *out = static_cast<ITfEditSession*>(this);
            AddRef();
            return S_OK;
        }
        STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&refs_); }
        STDMETHODIMP_(ULONG) Release() override {
            long n = InterlockedDecrement(&refs_);
            if (!n) delete this;
            return n;
        }
        STDMETHODIMP DoEditSession(TfEditCookie ec) override { return service_->write(context_.get(), ec, step_); }
    private:
        ~EditSession() { service_->Release(); }
        long refs_ = 1;
        TextService* service_;
        Ptr<ITfContext> context_;
        Step step_;
    };

    ~TextService() {
        if (key_) RegCloseKey(key_);
        InterlockedDecrement(&g_objects);
    }

    HRESULT edit(ITfContext* context, const Step& step, bool beforeKey) {
        auto* session = new (std::nothrow) EditSession(this, context, step);
        if (!session) return E_OUTOFMEMORY;
        HRESULT result = E_FAIL;
        // Chốt chữ trước khi ứng dụng nhận phím thì phải xong ngay, nếu không sẽ sai thứ tự
        HRESULT hr = context->RequestEditSession(client_, session,
                                                 (beforeKey ? TF_ES_SYNC : TF_ES_ASYNCDONTCARE) | TF_ES_READWRITE, &result);
        if (beforeKey && (FAILED(hr) || FAILED(result)))
            hr = context->RequestEditSession(client_, session, TF_ES_ASYNCDONTCARE | TF_ES_READWRITE, &result);
        session->Release();
        return hr;
    }

    // Đặt con trỏ ở cuối range, hoặc trước left ký tự cuối (gõ tắt có dấu |)
    static void placeCaret(ITfContext* context, TfEditCookie ec, ITfRange* range, size_t left) {
        Ptr<ITfRange> caret;
        if (FAILED(range->Clone(caret.put()))) return;
        caret->Collapse(ec, TF_ANCHOR_END);
        LONG moved = 0;
        if (left && SUCCEEDED(caret->ShiftStart(ec, -static_cast<LONG>(left), &moved, nullptr))) caret->Collapse(ec, TF_ANCHOR_START);
        TF_SELECTION s{caret.get(), {TF_AE_NONE, FALSE}};
        context->SetSelection(ec, 1, &s);
    }

    HRESULT write(ITfContext* context, TfEditCookie ec, const Step& step) {
        if (!composition_ && !step.text.empty() && !step.same) {
            auto insert = as<ITfInsertAtSelection>(context);
            auto starter = as<ITfContextComposition>(context);
            Ptr<ITfRange> at;
            if (!insert || !starter ||
                FAILED(insert->InsertTextAtSelection(ec, TF_IAS_QUERYONLY, nullptr, 0, at.put())) || !at)
                return E_FAIL;
            Ptr<ITfComposition> started;
            starter->StartComposition(ec, at.get(), static_cast<ITfCompositionSink*>(this), started.put());
            if (!started) {   // ứng dụng không cho soạn: chèn thẳng, từ này không sửa tiếp được
                at.reset();
                insert->InsertTextAtSelection(ec, 0, wide(step.text), static_cast<LONG>(step.text.size()), at.put());
                if (step.left && at) placeCaret(context, ec, at.get(), step.left);
                std::lock_guard<std::mutex> lock(g_engineLock);
                text_.abandon();
                return S_OK;
            }
            composition_ = started;
            compositionContext_ = Ptr<ITfContext>(context);
        }
        if (!composition_) return S_OK;

        Ptr<ITfComposition> current = composition_;
        Ptr<ITfRange> range;
        HRESULT hr = current->GetRange(range.put());
        if (SUCCEEDED(hr) && range) {
            if (!step.same) hr = range->SetText(ec, 0, wide(step.text), static_cast<LONG>(step.text.size()));
            Ptr<ITfProperty> look;
            if (SUCCEEDED(context->GetProperty(GUID_PROP_ATTRIBUTE, look.put())) && look) {
                VARIANT v;
                VariantInit(&v);
                v.vt = VT_I4;
                v.lVal = static_cast<LONG>(attribute_);
                if (step.end) look->Clear(ec, range.get());
                else look->SetValue(ec, range.get(), &v);
            }
            // Chốt chữ mà không đổi gì thì giữ nguyên con trỏ và vùng bôi đen của người dùng
            if (!step.same && SUCCEEDED(hr)) placeCaret(context, ec, range.get(), step.left);
        }
        if (step.end) {
            composition_.reset();
            compositionContext_.reset();
            current->EndComposition(ec);
        }
        return hr;
    }

    // Chốt từ đang soạn, nội dung giữ nguyên
    void finishNow() {
        Step s;
        {
            std::lock_guard<std::mutex> lock(g_engineLock);
            s = text_.stop();
        }
        tested_ = false;
        Ptr<ITfContext> context = compositionContext_;
        if (context && s.end) edit(context.get(), s, false);
    }

    void watch(ITfDocumentMgr* doc) {
        if (watched_) {
            if (auto source = as<ITfSource>(watched_.get())) source->UnadviseSink(editCookie_);
            watched_.reset();
        }
        Ptr<ITfContext> context;
        if (!doc || FAILED(doc->GetTop(context.put())) || !context) return;
        auto source = as<ITfSource>(context.get());
        if (source && SUCCEEDED(source->AdviseSink(IID_ITfTextEditSink, static_cast<ITfTextEditSink*>(this), &editCookie_)))
            watched_ = context;
    }

    static const wchar_t* wide(const std::u16string& s) { return reinterpret_cast<const wchar_t*>(s.c_str()); }
    static bool down(int vk) { return (GetKeyState(vk) & 0x8000) != 0; }

    // Ứng dụng tắt bộ gõ cho ô này (vd. ô mật khẩu)
    bool disabled(ITfContext* context) const {
        auto on = [this](IUnknown* owner, REFGUID what) {
            auto all = as<ITfCompartmentMgr>(owner);
            Ptr<ITfCompartment> one;
            VARIANT v;
            VariantInit(&v);
            return all && SUCCEEDED(all->GetCompartment(what, one.put())) && one->GetValue(&v) == S_OK &&
                   v.vt == VT_I4 && v.lVal != 0;
        };
        return on(context, GUID_COMPARTMENT_KEYBOARD_DISABLED) || on(context, GUID_COMPARTMENT_EMPTYCONTEXT) ||
               on(mgr_.get(), GUID_COMPARTMENT_KEYBOARD_DISABLED);
    }

    static char16_t toChar(WPARAM key, LPARAM info) {
        BYTE keys[256];
        if (!GetKeyboardState(keys)) return 0;
        wchar_t buf[4];
        // Cờ 4: không làm hỏng trạng thái phím chết của ứng dụng
        int n = ToUnicodeEx(static_cast<UINT>(key), (info >> 16) & 0xFF, keys, buf, 4, 4, GetKeyboardLayout(0));
        return n == 1 && buf[0] >= 0x20 && buf[0] != 0x7F ? static_cast<char16_t>(buf[0]) : 0;
    }

    Step process(ITfContext* context, WPARAM key, LPARAM info) {
        switch (key) {
            case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT: case VK_CAPITAL: case VK_CONTROL: case VK_LCONTROL:
            case VK_RCONTROL: case VK_MENU: case VK_LMENU: case VK_RMENU: case VK_LWIN: case VK_RWIN:
                return {};
        }
        std::lock_guard<std::mutex> lock(g_engineLock);
        if (!text_.active()) readState();
        if (!state_.on || disabled(context) || down(VK_CONTROL) || down(VK_MENU) || down(VK_LWIN) || down(VK_RWIN))
            return text_.stop();
        if (state_.restoreKey && key == state_.restoreKey) return text_.restore();
        if (key == VK_BACK) return text_.backspace();
        if (key == VK_RETURN || key == VK_TAB) return text_.delimiter(key == VK_RETURN);
        char16_t ch = key == VK_PACKET ? 0 : toChar(key, info);
        return ch ? text_.key(ch) : text_.stop();
    }

    std::wstring readText(const wchar_t* name) const {
        DWORD bytes = 0;
        if (RegGetValueW(key_, nullptr, name, RRF_RT_REG_SZ, nullptr, nullptr, &bytes) != ERROR_SUCCESS) return {};
        std::wstring s(bytes / sizeof(wchar_t) + 1, L'\0');
        bytes = static_cast<DWORD>(s.size() * sizeof(wchar_t));
        if (RegGetValueW(key_, nullptr, name, RRF_RT_REG_SZ, nullptr, s.data(), &bytes) != ERROR_SUCCESS) return {};
        s.resize(wcslen(s.c_str()));
        return s;
    }

    void readState() {
        ImeState now;
        DWORD bytes = sizeof(now);
        if (!key_ && RegOpenKeyExW(HKEY_CURRENT_USER, kImeKey, 0, KEY_QUERY_VALUE, &key_) != ERROR_SUCCESS) key_ = nullptr;
        LSTATUS found = key_ ? RegQueryValueExW(key_, kImeStateValue, nullptr, nullptr, reinterpret_cast<BYTE*>(&now), &bytes)
                             : ERROR_FILE_NOT_FOUND;
        if (found != ERROR_SUCCESS || bytes != sizeof(now) || now.size != sizeof(now) ||
            now.method >= static_cast<DWORD>(vk::kInputMethodCount) || now.charset >= static_cast<DWORD>(vk::kCharsetTotal)) {
            if (key_) RegCloseKey(key_);
            key_ = nullptr;
            state_.on = 0;
            return;
        }
        if (loaded_ && !memcmp(&now, &state_, sizeof(now))) return;
        if (!loaded_ || now.tables != state_.tables) loadTables();
        state_ = now;
        loaded_ = true;

        vk::EngineOptions o;
        o.freeMarking = now.freeMarking != 0;
        o.modernTone = now.modernTone != 0;
        o.spellCheck = now.spellCheck != 0;
        o.autoRestore = now.autoRestore != 0;
        o.foreignConsonants = now.foreignConsonants != 0;
        composer_.engine.setOptions(o);
        composer_.engine.setMethod(static_cast<vk::InputMethod>(now.method));
        composer_.charset = static_cast<vk::Charset>(now.charset);
        composer_.macrosEnabled = now.macros != 0;
        composer_.autoCapitalize = now.autoCapitalize != 0;
        composer_.reset();
    }

    void loadTables() {
        std::wstring macros = readText(kImeMacrosValue);
        std::string utf8;
        if (!macros.empty()) {
            utf8.resize(macros.size() * 3);
            utf8.resize(WideCharToMultiByte(CP_UTF8, 0, macros.data(), static_cast<int>(macros.size()), utf8.data(),
                                            static_cast<int>(utf8.size()), nullptr, nullptr));
        }
        std::istringstream in(utf8);
        composer_.loadMacros(in);
        std::wstring keys = readText(kImeKeyMapValue);
        vk::KeyMap map;
        if (keys.empty() || vk::parseKeyMap({keys.begin(), keys.end()}, map)) vk::parseKeyMap(vk::defaultKeyMapText(), map);
        composer_.engine.setUserKeyMap(map);
    }

    long refs_ = 1;
    Ptr<ITfThreadMgr> mgr_;
    TfClientId client_ = TF_CLIENTID_NULL;
    bool keysAdvised_ = false;
    DWORD focusCookie_ = TF_INVALID_COOKIE, editCookie_ = TF_INVALID_COOKIE;
    TfGuidAtom attribute_ = TF_INVALID_GUIDATOM;
    Ptr<ITfContext> watched_, compositionContext_;
    Ptr<ITfComposition> composition_;
    ITfDocumentMgr* lastDoc_ = nullptr;   // chỉ để so sánh, không dùng tới đối tượng

    HKEY key_ = nullptr;
    ImeState state_;
    bool loaded_ = false;
    vk::Composer composer_;
    vk::InlineText text_{composer_};
    Step step_;
    WPARAM testedKey_ = 0;
    LPARAM testedBits_ = 0;
    bool tested_ = false, resend_ = false;
    bool held_[std::size(kModifiers)] = {};   // phím kèm lúc phím chờ gửi lại được bấm
};

class Factory : public IClassFactory {   // chỉ có một, không cần đếm
public:
    STDMETHODIMP QueryInterface(REFIID id, void** out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (id != IID_IUnknown && id != IID_IClassFactory) return E_NOINTERFACE;
        *out = static_cast<IClassFactory*>(this);
        return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return 2; }
    STDMETHODIMP_(ULONG) Release() override { return 1; }
    STDMETHODIMP CreateInstance(IUnknown* outer, REFIID id, void** out) override {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (outer) return CLASS_E_NOAGGREGATION;
        TextService* s;
        {
            std::lock_guard<std::mutex> lock(g_engineLock);
            s = new (std::nothrow) TextService;
        }
        if (!s) return E_OUTOFMEMORY;
        HRESULT hr = s->QueryInterface(id, out);
        s->Release();
        return hr;
    }
    STDMETHODIMP LockServer(BOOL lock) override {
        lock ? InterlockedIncrement(&g_objects) : InterlockedDecrement(&g_objects);
        return S_OK;
    }
};

}  // namespace

STDAPI DllGetClassObject(REFCLSID clsid, REFIID id, void** out) {
    static Factory factory;
    if (!out) return E_POINTER;
    *out = nullptr;
    return clsid == kImeClsid ? factory.QueryInterface(id, out) : CLASS_E_CLASSNOTAVAILABLE;
}

STDAPI DllCanUnloadNow() { return g_objects ? S_FALSE : S_OK; }

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(instance);
    return TRUE;
}
