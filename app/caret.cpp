#include "caret.h"

#include <oleacc.h>
#include <uiautomation.h>

#include <algorithm>
#include <iterator>

namespace {

// Con trỏ phải có chiều cao hợp lý và nằm trong cửa sổ đang gõ
bool sane(const RECT& r, HWND front) {
    RECT w, both;
    if (r.bottom - r.top < 4 || r.bottom - r.top > 300 || !GetWindowRect(front, &w)) return false;
    const RECT wide{r.left, r.top, r.right > r.left ? r.right : r.left + 1, r.bottom};
    return IntersectRect(&both, &wide, &w) != FALSE;
}

bool classic(const GUITHREADINFO& gui, RECT& out) {
    if (!gui.hwndCaret) return false;
    POINT a{gui.rcCaret.left, gui.rcCaret.top}, b{gui.rcCaret.right, gui.rcCaret.bottom};
    if (!ClientToScreen(gui.hwndCaret, &a) || !ClientToScreen(gui.hwndCaret, &b)) return false;
    out = {a.x, a.y, b.x, b.y};
    return true;
}

// Trình duyệt và ứng dụng Electron báo con trỏ qua đây
bool accessible(HWND focus, RECT& out) {
    IAccessible* caret = nullptr;
    if (!focus || FAILED(AccessibleObjectFromWindow(focus, static_cast<DWORD>(OBJID_CARET), IID_PPV_ARGS(&caret))) || !caret) return false;
    VARIANT self{};
    self.vt = VT_I4;
    self.lVal = CHILDID_SELF;
    long x = 0, y = 0, w = 0, h = 0;
    const bool ok = caret->accLocation(&x, &y, &w, &h, self) == S_OK;
    caret->Release();
    out = {x, y, x + w, y + h};
    return ok && h > 0;
}

bool rangeRect(IUIAutomationTextRange* range, RECT& out) {
    SAFEARRAY* all = nullptr;
    if (FAILED(range->GetBoundingRectangles(&all)) || !all) return false;
    double* v = nullptr;
    long last = -1;
    bool ok = false;
    if (SUCCEEDED(SafeArrayGetUBound(all, 1, &last)) && last >= 3 && SUCCEEDED(SafeArrayAccessData(all, reinterpret_cast<void**>(&v)))) {
        const double* r = v + (last + 1) / 4 * 4 - 4;   // x, y, rộng, cao của dòng cuối
        out = {static_cast<LONG>(r[0]), static_cast<LONG>(r[1]), static_cast<LONG>(r[0] + r[2]), static_cast<LONG>(r[1] + r[3])};
        ok = true;
        SafeArrayUnaccessData(all);
    }
    SafeArrayDestroy(all);
    return ok;
}

bool automation(RECT& out) {
    IUIAutomation* root = nullptr;
    IUIAutomationElement* focus = nullptr;
    IUIAutomationTextPattern* text = nullptr;
    IUIAutomationTextRangeArray* all = nullptr;
    IUIAutomationTextRange* range = nullptr;
    bool ok = false;
    if (SUCCEEDED(CoCreateInstance(__uuidof(CUIAutomation), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&root))) &&
        SUCCEEDED(root->GetFocusedElement(&focus)) && focus &&
        SUCCEEDED(focus->GetCurrentPatternAs(UIA_TextPatternId, IID_PPV_ARGS(&text))) && text && SUCCEEDED(text->GetSelection(&all)) && all &&
        SUCCEEDED(all->GetElement(0, &range)) && range) {
        ok = rangeRect(range, out);
        if (!ok) {   // vùng chọn rỗng không có khung: lấy chữ đứng ngay trước
            int moved = 0;
            range->MoveEndpointByUnit(TextPatternRangeEndpoint_Start, TextUnit_Character, -1, &moved);
            ok = moved && rangeRect(range, out);
        }
    }
    if (range) range->Release();
    if (all) all->Release();
    if (text) text->Release();
    if (focus) focus->Release();
    if (root) root->Release();
    return ok;
}

constexpr ULONGLONG kPatience = 100;   // ms

struct Request { std::shared_ptr<CaretJob> job; HWND window; UINT message; };

DWORD WINAPI worker(void* p) {
    const std::unique_ptr<Request> r(static_cast<Request*>(p));
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    GUITHREADINFO gui{sizeof(gui)};
    const HWND front = GetForegroundWindow();
    // Ứng dụng trả lời chậm hai lần: hỏi là nó khựng, nên thôi hỏi, ô nhắc nằm ở góc. Một lần thì chưa tính, có thể nó vừa mở
    static std::atomic<DWORD> slow[8];
    static std::atomic<unsigned> count{0};
    DWORD pid = 0;
    GetWindowThreadProcessId(front, &pid);
    const bool leaveAlone = std::count_if(std::begin(slow), std::end(slow), [&](const std::atomic<DWORD>& p) { return p == pid; }) > 1;
    if (front && GetGUIThreadInfo(0, &gui)) {
        CaretJob& job = *r->job;
        job.found = classic(gui, job.rect) && sane(job.rect, front);
        if (!job.found && !leaveAlone && SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {
            const ULONGLONG began = GetTickCount64();
            job.found = accessible(gui.hwndFocus, job.rect) && sane(job.rect, front);
            if (!job.found && GetTickCount64() - began <= kPatience) job.found = automation(job.rect) && sane(job.rect, front);
            CoUninitialize();
            if (GetTickCount64() - began > kPatience) slow[count++ % std::size(slow)] = pid;
        }
    }
    r->job->done = true;
    PostMessageW(r->window, r->message, 0, 0);
    return 0;
}

}  // namespace

std::shared_ptr<CaretJob> findCaret(HWND window, UINT message) {
    auto job = std::make_shared<CaretJob>();
    auto r = std::make_unique<Request>(Request{job, window, message});
    HANDLE thread = CreateThread(nullptr, 0, worker, r.get(), 0, nullptr);
    if (!thread) return nullptr;
    r.release();
    CloseHandle(thread);
    return job;
}
