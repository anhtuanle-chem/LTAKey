#include "guide_window.h"

#include <windows.h>

#include <iterator>
#include <sstream>
#include <string>

#include "store_package.h"
#include "ui.h"

namespace {

struct Topic { wchar_t icon; const wchar_t *vi, *en, *textVi, *textEn; };

// Theo thứ tự của enum Guide
// Dòng bắt đầu bằng [exe] chỉ hiện ở bản thường, [store] chỉ hiện ở bản Microsoft Store
const Topic kTopics[] = {
{0xE80F, L"Bắt đầu", L"Getting started",
LR"(LTAKey chạy ngầm. Biểu tượng chữ V (đang gõ tiếng Việt) hoặc E (đang tắt) nằm ở khay hệ thống, cạnh đồng hồ. Nếu không thấy, hãy bấm dấu ^ rồi kéo biểu tượng ra ngoài.

BẬT, TẮT TIẾNG VIỆT
- Bấm Alt+Z, hoặc bấm chuột trái vào biểu tượng.
- Bấm chuột phải vào biểu tượng để mở menu: bảng mã, kiểu gõ, công cụ, cài đặt.

GÕ THỬ
Với kiểu Telex, gõ: tieengs Vieetj
Kết quả: tiếng Việt

XEM GIẢI THÍCH NHANH
Để chuột trên một mục trong cửa sổ Cài đặt khoảng nửa giây, lời giải thích của mục đó sẽ hiện ra. Bấm F1 để mở hướng dẫn của phần đang xem.

ĐỔI GIAO DIỆN
Mục Cài đặt chung có nền sáng hoặc tối, màu nhấn, cỡ cửa sổ, màu chữ và viền của biểu tượng ở khay.

LƯU Ý
Đừng chạy cùng lúc với EVKey hoặc UniKey: hai bộ gõ sẽ làm hỏng chữ của nhau.)",
LR"(LTAKey runs in the background. Its icon, V (Vietnamese on) or E (off), is in the system tray next to the clock. If you cannot see it, click ^ and drag the icon out.

TURN VIETNAMESE ON OR OFF
- Press Alt+Z, or left-click the icon.
- Right-click the icon for the menu: charset, input method, tools and settings.

TRY IT
With Telex, type: tieengs Vieetj
Result: tiếng Việt

QUICK EXPLANATIONS
Rest the mouse on any item in Settings for about half a second to see what it does. Press F1 to open the guide for the current page.

APPEARANCE
The General page has light and dark mode, accent color, window size, and the colors of the tray icon.

NOTE
Do not run EVKey or UniKey at the same time: two input methods will garble each other's text.)"},

{0xE765, L"Kiểu gõ và dấu", L"Typing and marks",
LR"(TELEX (dùng chữ cái)
s sắc, f huyền, r hỏi, x ngã, j nặng, z xoá dấu
aa ra â, ee ra ê, oo ra ô, dd ra đ
aw ra ă, ow ra ơ, uw hoặc w ra ư, uow ra ươ
Ví dụ: dduwowngf ra đường

VNI (dùng số)
1 sắc, 2 huyền, 3 hỏi, 4 ngã, 5 nặng, 0 xoá dấu
6 là mũ (a6 ra â), 7 là móc (o7 ra ơ), 8 là trăng (a8 ra ă), d9 ra đ
Ví dụ: d9u7o7ng2 ra đường

VIQR
' sắc, ` huyền, ? hỏi, ~ ngã, . nặng, ^ mũ, + móc, ( trăng, dd ra đ

CÁC KIỂU KHÁC
- Telex + [ ]: phím [ ra ơ, phím ] ra ư.
- Telex đơn giản: phím w đứng riêng vẫn là w.
- Telex + VNI: dùng được cả hai cách.
- Tự định nghĩa: bấm "Sửa" để chọn phím nào ra dấu nào.

GÕ CHỮ KHÔNG DẤU
Gõ phím dấu thêm một lần nữa để bỏ dấu, ví dụ tess ra tes. Hoặc bấm Alt+Z để tắt hẳn tiếng Việt.

BẢNG MÃ
Để Unicode cho hầu hết mọi việc. Chỉ chọn TCVN3 (font .VnTime) hoặc VNI Windows (font VNI-Times) khi phải sửa văn bản cũ dùng các font đó.

KIỂU ĐẶT DẤU
Kiểu cũ: hòa, thủy. Kiểu mới: hoà, thuỷ. Cả hai đều đúng.)",
LR"(TELEX (letters)
s acute, f grave, r hook, x tilde, j dot below, z removes the tone
aa gives â, ee gives ê, oo gives ô, dd gives đ
aw gives ă, ow gives ơ, uw or w gives ư, uow gives ươ
Example: dduwowngf gives đường

VNI (digits)
1 acute, 2 grave, 3 hook, 4 tilde, 5 dot below, 0 removes the tone
6 circumflex (a6 gives â), 7 horn (o7 gives ơ), 8 breve (a8 gives ă), d9 gives đ
Example: d9u7o7ng2 gives đường

VIQR
' acute, ` grave, ? hook, ~ tilde, . dot below, ^ circumflex, + horn, ( breve, dd gives đ

OTHER METHODS
- Telex + [ ]: [ gives ơ and ] gives ư.
- Telex đơn giản (simple): a lone w stays w.
- Telex + VNI: both work.
- Tự định nghĩa (custom): click "Edit" to choose your own keys.

TYPING WITHOUT MARKS
Type the mark key once more to undo it, for example tess gives tes. Or press Alt+Z to turn Vietnamese off.

CHARSET
Keep Unicode for almost everything. Use TCVN3 (.VnTime fonts) or VNI Windows (VNI-Times fonts) only for old documents.

TONE PLACEMENT
Old: hòa, thủy. New: hoà, thuỷ. Both are correct.)"},

{0xE945, L"Phím tắt", L"Shortcuts",
LR"(PHÍM CHÍNH
- Alt+Z: bật hoặc tắt tiếng Việt.
- Ctrl+Alt+A: bật hoặc tắt AI soát khi đang gõ. Ctrl+Alt+G: soát chữ đang chọn. Đổi ở mục Trợ lý AI.
[exe]- Chuyển Hook/IME và Trả từ về phím gốc: chưa đặt sẵn, bạn tự chọn trong mục Gõ phím > Phím tắt.

ĐỔI PHÍM
Bấm vào ô phím tắt rồi bấm tổ hợp phím mới. Bấm Delete để bỏ, Esc để giữ phím cũ.
Dùng được cả tổ hợp chỉ có phím giữ, như Ctrl+Shift.

TRẢ TỪ VỀ PHÍM GỐC
Khi một từ tiếng Anh bị bỏ dấu nhầm, bấm phím này trước khi gõ dấu cách để lấy lại đúng các phím đã bấm.

PHÍM CHỨC NĂNG
Mặc định bấm cùng Ctrl+Shift+Alt:
F1 bật tiếng Việt, F2 tắt tiếng Việt
F3 về bảng mã Unicode, F4 sang bảng mã bạn chọn
F5 cài đặt, F6 công cụ chuyển mã, F7 chuyển mã clipboard
F8 bảng gõ tắt, F9 bật/tắt gõ tắt
F10 bật/tắt gửi một lượt, F11 bật/tắt cài đặt riêng theo ứng dụng
F12 khởi động lại bộ gõ khi gõ bị lỗi)",
LR"(MAIN KEYS
- Alt+Z: turn Vietnamese on or off.
- Ctrl+Alt+A: turn AI checking as you type on or off. Ctrl+Alt+G: check the selected text. Change them on the AI assistant page.
[exe]- Switch hook/IME and Restore typed keys have no default. Choose them under Typing > Shortcuts.
[store]- Restore typed keys has no default. Choose it under Typing > Shortcuts.

CHANGING A SHORTCUT
Click the box, then press the new shortcut. Delete removes it, Esc keeps the old one.
Combinations of modifier keys only, such as Ctrl+Shift, also work.

RESTORE TYPED KEYS
When an English word gets marks by mistake, press this key before the space to get back exactly what you typed.

FUNCTION KEYS
Together with Ctrl+Shift+Alt by default:
F1 Vietnamese on, F2 Vietnamese off
F3 Unicode charset, F4 the charset you chose
F5 settings, F6 converter, F7 convert the clipboard
F8 macro table, F9 toggle macros
F10 toggle batch sending, F11 toggle per-app settings
F12 reset LTAKey when typing goes wrong)"},

{0xE71D, L"Theo ứng dụng", L"Per app",
LR"(CÁCH NHANH NHẤT
Đang ở ứng dụng nào, bấm chuột phải vào biểu tượng ở khay rồi chọn "Trong <tên ứng dụng>" > luôn bật hoặc luôn tắt.

NHỚ CHẾ ĐỘ V/E THEO ỨNG DỤNG
Bật mục này thì LTAKey tự nhớ lần cuối bạn để V hay E ở từng ứng dụng.

DANH SÁCH RIÊNG
Mục Nâng cao > Danh sách. Với mỗi ứng dụng có thể chọn:
- Luôn bật hoặc luôn tắt tiếng Việt
- Bảng mã, kiểu gõ, gõ tắt riêng
[exe]- Cách gửi phím, cách sửa lỗi gợi ý, luôn dùng Hook
[store]- Cách gửi phím, cách sửa lỗi gợi ý

THEO TIÊU ĐỀ CỬA SỔ
Điền thêm ô "Tiêu đề có chữ" để quy tắc chỉ áp dụng cho một trang hay một tài liệu. Ví dụ ứng dụng chrome.exe, tiêu đề Google Docs; Gmail. Các tiêu đề cách nhau bằng dấu chấm phẩy.

ALT+Z TRONG ỨNG DỤNG CÓ QUY TẮC
Vẫn dùng được, nhưng chỉ có tác dụng tới khi bạn chuyển sang ứng dụng khác.)",
LR"(THE QUICKEST WAY
While using an app, right-click the tray icon and choose "In <app name>" > always on or always off.

REMEMBER V/E PER APP
When on, LTAKey remembers whether you last used V or E in each app.

YOUR OWN LIST
Advanced page > Edit list. For each app you can choose:
- Vietnamese always on or always off
- Its own charset, input method and macros
[exe]- How keys are sent, the autocomplete fix, always use the hook
[store]- How keys are sent, the autocomplete fix

BY WINDOW TITLE
Fill in "Title contains" to limit a rule to one page or document. Example: app chrome.exe, title Google Docs; Gmail. Separate titles with semicolons.

ALT+Z IN AN APP WITH A RULE
It still works, but only until you switch to another app.)"},

{0xE8D2, L"Gõ tắt", L"Macros",
LR"(DÙNG THẾ NÀO
Mở Gõ phím > Gõ tắt > Sửa bảng, thêm một dòng: Thay thế "vn", Bằng "Việt Nam".
Từ đó gõ vn rồi bấm dấu cách, Enter hoặc Tab sẽ ra Việt Nam.

CHÈN NGÀY GIỜ
Trong nội dung, viết mẫu ngày giờ giữa hai dấu %:
%dd/MM/yyyy% ra ngày hôm nay
%HH:mm% ra giờ lúc gõ
%dddd% ra thứ trong tuần

ĐẶT SẴN CON TRỎ
Viết một dấu | ở chỗ muốn đặt con trỏ. Ví dụ \frac{|}{} sẽ đưa con trỏ vào giữa cặp ngoặc đầu. Muốn có một dấu | thật thì viết %|%.

CÁC MỤC LIÊN QUAN
[exe]- Vẫn gõ tắt khi tắt tiếng Việt: chỉ có ở cơ chế Hook.
[store]- Vẫn gõ tắt khi tắt tiếng Việt: dùng được cả khi biểu tượng là chữ E.
- Dùng clipboard khi gõ tắt: bật nếu nội dung dài bị chậm hoặc thiếu chữ.

SAO LƯU
Bảng gõ tắt nằm trong macro.txt (mở bằng Cài đặt chung > Mở thư mục). Bấm "Tải từ file..." trong bảng gõ tắt để lấy từ một file khác.)",
LR"(HOW IT WORKS
Open Typing > Macros > Edit table and add a line: Replace "vn", With "Việt Nam".
Then type vn followed by Space, Enter or Tab to get Việt Nam.

DATE AND TIME
Write a date pattern between two % signs:
%dd/MM/yyyy% gives today's date
%HH:mm% gives the current time
%dddd% gives the day of the week

CURSOR POSITION
Put one | where the cursor should go. For example \frac{|}{} places it inside the first braces. For a real | write %|%.

RELATED OPTIONS
[exe]- Macros also when Vietnamese is off: keyboard hook only.
[store]- Macros also when Vietnamese is off: they work even when the icon shows E.
- Use clipboard for macros: turn on if long macros are slow or lose letters.

BACKUP
Macros are in macro.txt (use General > Open folder). "Load from file..." in the macro table reads another file.)"},

{0xE73E, L"Chính tả", L"Spelling",
LR"(LTAKey có ba mức kiểm tra.

1. TRONG LÚC GÕ
- Kiểm tra chính tả: chỉ bỏ dấu khi các chữ ghép được thành âm tiếng Việt.
- Trả lại phím gốc khi từ sai: từ không phải tiếng Việt thì trả lại đúng phím đã bấm.
- Nhắc lỗi chính tả khi gõ: hiện ô nhỏ ngay dưới chữ đang gõ (ứng dụng không cho biết chỗ con trỏ thì ô nằm ở góc màn hình). Bấm Ctrl+dấu cách, hoặc bấm vào ô, để sửa. Gõ tiếp là bỏ qua.
[exe]  Ở cơ chế IME thì chỉ nhắc, không sửa thay được.

2. KIỂM TRA MỘT ĐOẠN VĂN, TRÊN MÁY
Mở Trợ lý AI > Soát một đoạn văn, dán văn bản rồi bấm "Kiểm tra". Phần này dùng từ điển có sẵn, không cần mạng. Nó bắt tốt lỗi hỏi/ngã và gõ nhầm phím, nhưng không hiểu nghĩa của câu nên còn bỏ sót.

3. KIỂM TRA BẰNG AI (nên dùng)
Chính xác nhất, vì AI hiểu nghĩa của câu. Xem mục "AI".

SOÁT CHỮ ĐANG CHỌN
Bôi đen một đoạn ở bất kỳ ứng dụng nào rồi bấm Ctrl+Alt+G (đổi phím ở mục Trợ lý AI). LTAKey soát ngay bằng từ điển. Nếu bạn đã nhập API key thì đoạn đó cũng được gửi tới AI. Sửa xong, bấm "Thay chỗ cũ" để dán đè lên đoạn đang chọn.

SỬA LỖI
- Bấm một dòng để xem chỗ sai trong văn bản.
- "Sửa chỗ này" hoặc bấm đúp: thay rồi chuyển sang chỗ kế tiếp.
- "Sửa tất cả": thay mọi chỗ có gợi ý. Bấm Ctrl+Z trong ô văn bản để hoàn tác.
- "Bỏ qua từ này": không báo lỗi từ đó nữa.

TỪ CỦA TÔI
Mỗi dòng viết sai = đúng, ví dụ ko = không. Để không báo lỗi một từ, viết từ đó ở cả hai bên: Đăk = Đăk.

GẠCH SÓNG ĐỎ DƯỚI CHỮ
Đó là bộ soát lỗi của ứng dụng bạn đang gõ, không phải của LTAKey. Nó dùng từ điển tiếng Anh nên gạch cả chữ tiếng Việt đúng. Cách tắt:
- Ứng dụng Claude: bấm chuột phải vào ô nhập rồi tắt mục soát chính tả (spell check).
- Edge, Chrome: mở Cài đặt > Ngôn ngữ rồi tắt kiểm tra chính tả.
- Word: File > Options > Proofing, bỏ chọn "Check spelling as you type".
- Ứng dụng khác: Cài đặt Windows > Thời gian và ngôn ngữ > Nhập, tắt phần đánh dấu từ sai chính tả.)",
LR"(LTAKey checks spelling at three levels.

1. WHILE YOU TYPE
- Spell check: adds marks only when the letters can form a Vietnamese syllable.
- Restore keys for invalid words: puts back what you typed if the word is not Vietnamese.
- Warn about misspellings: shows a hint with the right word just below what you are typing (or in the screen corner if the app does not say where the cursor is). Press Ctrl+Space or click it to fix the word, or keep typing to ignore it.
[exe]  With the IME mechanism it only warns.

2. A WHOLE TEXT, ON YOUR COMPUTER
Open AI assistant > Check a text, paste the text and click "Check". This uses the built-in dictionary and works offline. It is good at mixed-up tones and typing slips, but does not understand the sentence and misses some mistakes.

3. WITH AI (recommended)
The most accurate, because the AI understands the sentence. See "AI".

CHECKING SELECTED TEXT
Select text in any app and press Ctrl+Alt+G (change the shortcut on the AI assistant page). LTAKey checks it with the dictionary at once. If you entered an API key, the text is also sent to the AI. When done, click "Replace" to paste over the selection.

FIXING
- Click a row to see the place in the text.
- "Fix this" or double-click: replaces it and moves to the next one.
- "Fix all": applies every suggestion. Press Ctrl+Z in the text box to undo.
- "Ignore word": stops reporting that word.

MY WORDS
One per line, wrong = right, for example ko = không. To accept a word, write it on both sides: Đăk = Đăk.

RED WAVY LINES UNDER WORDS
Those come from the app you are typing in, not from LTAKey. Its spelling check uses an English dictionary, so it marks correct Vietnamese too. To turn it off:
- Claude app: right-click the message box and turn off spell check.
- Edge, Chrome: open Settings > Languages and turn off spell check.
- Word: File > Options > Proofing, clear "Check spelling as you type".
- Other apps: Windows Settings > Time & language > Typing, turn off highlighting of misspelled words.)"},

{0xEA80, L"AI", L"AI",
LR"(AI LÀM ĐƯỢC GÌ
AI đọc cả câu, nên thấy được những chữ viết đúng nhưng dùng sai chỗ. Ví dụ "dành chiến thắng" phải là "giành chiến thắng". Đây là cách soát chính xác nhất.

CHỌN HÃNG NÀO
Miễn phí, chỉ giới hạn số lần dùng:
- Google Gemini: chỉ cần tài khoản Google. Nên bắt đầu ở đây.
- Groq: trả lời rất nhanh.
- OpenRouter: nhiều model miễn phí, khoảng 50 lần mỗi ngày.
Tính phí theo lượng chữ: ChatGPT, Claude, DeepSeek, Grok. Mistral cũng dùng được, hãy xem giá trên trang của hãng.
Gói ChatGPT Plus hay Claude Pro không gồm API, API được tính tiền riêng.

CHUẨN BỊ (LÀM MỘT LẦN)
1. Mở mục Trợ lý AI và chọn dịch vụ.
2. Bấm nút lấy key, đăng nhập trang của hãng và tạo một API key.
3. Dán key vào ô rồi bấm "Kiểm tra kết nối". LTAKey nhờ AI sửa một câu mẫu, nên báo "Kết nối tốt" nghĩa là cả key và model đều chạy, và key được lưu luôn. Mỗi hãng giữ key riêng, đổi qua lại không phải nhập lại.

SOÁT MỘT ĐOẠN VĂN
Mở Trợ lý AI > Soát một đoạn văn, dán văn bản rồi bấm "Kiểm tra bằng AI". Mỗi lần gửi được khoảng 20.000 ký tự. AI có thể sai hoặc bỏ sót, nên hãy đọc lại từng gợi ý.

SOÁT NGAY KHI ĐANG GÕ
Bật "AI soát lỗi khi đang gõ" (mặc định tắt), hoặc bấm Ctrl+Alt+A ở bất kỳ đâu để bật và tắt nhanh. Câu đang gõ được gửi tới AI ngay trong lúc gõ: cứ khoảng 4 chữ, khi hết câu, hoặc ngay khi bạn ngừng tay. Bạn cứ gõ tiếp, gợi ý vẫn đúng chỗ.
- Có lỗi thì hiện ô gợi ý: bấm Ctrl+dấu cách hoặc bấm vào ô để sửa, gõ tiếp để bỏ qua.
- Nếu bạn đã gửi tin trước khi AI trả lời thì ô chỉ cho biết lỗi, không sửa được nữa.
- Khi ngừng gõ, ô nhỏ cho biết AI đang soát, không thấy lỗi, hay vì sao không soát được.
- Mục Trợ lý AI cho biết các lần soát gần đây mất bao lâu. Nếu chậm, hãy thử hãng khác, ví dụ Groq.
- "Tìm lỗi": chỉ chính tả, hoặc thêm cả ngữ pháp.
- Với Gemini, phần này luôn dùng model gemini-3.5-flash-lite vì trả lời nhanh nhất.
Mỗi lần gửi tính vào lượt dùng của key, tối đa 14 lần mỗi phút. OpenRouter ít lượt nên chỉ gửi khi bạn ngừng tay.

RIÊNG TƯ
- Soát một đoạn văn: chỉ văn bản trong ô được gửi, khi bạn bấm nút hoặc bấm phím soát chữ đang chọn.
- Soát khi đang gõ: câu đang gõ trong mọi ứng dụng được gửi đi. LTAKey bỏ qua ô mật khẩu, chế độ E và đoạn không có chữ tiếng Việt. Hãy tắt khi viết nội dung cần giữ kín, hoặc đặt "Luôn tắt" cho ứng dụng đó.
- Văn bản được xử lý theo chính sách của hãng bạn chọn. Ở gói miễn phí, Google có thể dùng nó để cải thiện sản phẩm. Đừng gửi mật khẩu hay tài liệu mật.
- Key được mã hoá theo tài khoản Windows của bạn. Ai dùng được tài khoản đó thì vẫn dùng được key.

KHI BỊ LỖI
- "API key không đúng": tạo key mới rồi dán lại.
- "Hết tiền hoặc hết hạn mức": xem phần thanh toán trên trang của hãng, hoặc đổi sang hãng miễn phí.
- "Quá nhiều lần": đợi một lúc rồi thử lại.
- "Không có model này": bấm "Kiểm tra kết nối" để lấy danh sách model mới.)",
LR"(WHAT IT DOES
The AI reads the whole sentence, so it can spot words that are spelled correctly but wrong in context. For example "dành chiến thắng" should be "giành chiến thắng". It is the most accurate way to check.

WHICH ONE
Free, with a limited number of requests:
- Google Gemini: needs only a Google account. Start here.
- Groq: very fast answers.
- OpenRouter: many free models, about 50 requests a day.
Paid by usage: ChatGPT, Claude, DeepSeek, Grok. Mistral also works; see its site for prices.
ChatGPT Plus and Claude Pro do not include the API, which is billed separately.

SET UP ONCE
1. Open the AI assistant page and choose a provider.
2. Click the get-key button, sign in on the provider's site and create an API key.
3. Paste the key and click "Test connection". The AI fixes a sample sentence, so "Connected" means both the key and the model work. The key is saved at once. Each provider keeps its own key, so you can switch freely.

CHECK A TEXT
Open AI assistant > Check a text, paste the text and click "Check with AI". About 20,000 characters can be sent at a time. The AI can be wrong or miss mistakes, so review each suggestion.

CHECK AS YOU TYPE
Turn on "AI checks as you type" (off by default), or press Ctrl+Alt+A anywhere to switch it on and off. The sentence goes to the AI while you type: about every 4 words, at the end of a sentence, or as soon as you pause. Keep typing; the suggestion still lands in the right place.
- If there is a mistake, a hint appears: press Ctrl+Space or click it to fix the word, or keep typing to ignore it.
- If you already sent the message, the box only tells you about the mistake.
- When you pause, a small box says whether the AI is checking, found nothing, or why it could not check.
- The AI assistant page shows how long recent checks took. If they are slow, try another provider, such as Groq.
- "Look for": spelling only, or grammar too.
- With Gemini this always uses gemini-3.5-flash-lite, the fastest model.
Each check counts toward your key's usage, at most 14 a minute. OpenRouter allows few requests, so it is asked only when you pause.

PRIVACY
- Checking a text: only the text in the box is sent, when you click the button or use the shortcut for selected text.
- Checking as you type: the sentence you are typing in any app is sent. LTAKey skips password boxes, E mode and passages without Vietnamese. Turn it off for confidential writing, or set that app to "Always off".
- The provider you chose handles the text under its own policy. On the free tier, Google may use it to improve its products. Do not send passwords or confidential documents.
- The key is encrypted for your Windows account. Anyone who can use that account can use the key.

IF IT FAILS
- "The API key is wrong": create a new key and paste it.
- "Out of credit or quota": see billing on the provider's site, or switch to a free provider.
- "Too many requests": wait a while and try again.
- "Model not available": click "Test connection" to get the current list of models.)"},

{0xE8AB, L"Chuyển mã", L"Converter",
LR"(KHI NÀO CẦN
Văn bản cũ mở ra thành những ký hiệu lạ như "TiÕng ViÖt" thường là do dùng bảng mã TCVN3 hoặc VNI.

CÁCH LÀM
1. Mở Trợ lý AI > Chuyển mã tiếng Việt.
2. Chọn bảng mã của văn bản gốc, thường là TCVN3 (font .VnTime) hoặc VNI Windows (font VNI-Times), và bảng mã muốn đổi sang, thường là Unicode.
3. Dán văn bản rồi bấm "Chuyển", hoặc bấm "Chuyển clipboard" để đổi ngay chữ vừa chép.

LÀM THÊM ĐƯỢC
- Đổi chữ hoa, chữ thường, hoa đầu câu, hoa đầu mỗi từ
- Bỏ dấu tiếng Việt
- Đổi kiểu đặt dấu cũ và mới
- Chuyển cả file văn bản .txt

PHÍM NHANH
Ctrl+Shift+Alt+F7 đổi ngay chữ trong clipboard theo hai bảng mã chọn lần cuối.

GIỚI HẠN
Chưa chuyển được file Word hay RTF. Hãy chép chữ sang đây, đổi xong thì dán lại và chọn font Unicode như Times New Roman.)",
LR"(WHEN YOU NEED IT
Old documents that show odd symbols such as "TiÕng ViÖt" usually use the TCVN3 or VNI charset.

HOW TO
1. Open AI assistant > Vietnamese converter.
2. Choose the charset of the source, usually TCVN3 (.VnTime fonts) or VNI Windows (VNI-Times fonts), and the target, usually Unicode.
3. Paste the text and click "Convert", or click "Convert clipboard" to convert what you just copied.

IT CAN ALSO
- Change to upper, lower, sentence or title case
- Remove Vietnamese marks
- Switch between old and new tone placement
- Convert a whole .txt file

SHORTCUT
Ctrl+Shift+Alt+F7 converts the clipboard with the two charsets you used last.

LIMITS
Word and RTF files are not supported. Copy the text here, convert it, paste it back and choose a Unicode font such as Times New Roman.)"},

{0xE964, L"Hook và IME", L"Hook and IME",
LR"(LTAKey có hai cách nhận phím. Chọn ở dòng "Cơ chế" trong mục Gõ phím.

HOOK BÀN PHÍM (mặc định)
- Dùng ngay, không cần cài.
- Chạy được ở hầu hết ứng dụng.
- Muốn gõ trong ứng dụng chạy quyền admin thì LTAKey cũng phải chạy quyền admin (mục Cài đặt chung).

IME CỦA WINDOWS
- Windows đưa phím thẳng cho bộ gõ, nên ít bị lỗi gợi ý tự điền trong trình duyệt và Excel.
- Phải cài một lần: chọn IME ở dòng "Cơ chế", nút "Cài IME" hiện ngay bên dưới. Đồng ý khi Windows hỏi quyền admin rồi bấm Lưu. Mở lại các ứng dụng đang chạy.
- Sau khi cập nhật LTAKey, nếu IME là bản cũ thì nút đó đổi thành "Cập nhật IME".
- LTAKey.exe vẫn phải chạy.
- Windows có thể hiện thêm mục ngôn ngữ (ENG/VIE) cạnh đồng hồ.

NÊN DÙNG CÁI NÀO
Cứ dùng Hook. Nếu một ứng dụng hay bị lặp chữ hoặc mất chữ, hãy thử IME.

Ứng dụng nào không hợp với IME thì vào Nâng cao > Danh sách, đặt Cơ chế là "Luôn dùng hook" cho riêng ứng dụng đó.)",
LR"(LTAKey can receive keys in two ways. Choose under "Mechanism" on the Typing page.

KEYBOARD HOOK (default)
- Works at once, nothing to install.
- Works in most apps.
- To type in an app that runs as administrator, LTAKey must also run as administrator (General page).

WINDOWS IME
- Windows passes keys directly to LTAKey, which avoids most autocomplete problems in browsers and Excel.
- Install it once: choose IME next to "Mechanism" and the "Install IME" button appears right below. Accept the administrator prompt, then click Save. Restart open apps.
- After LTAKey is updated, the button changes to "Update IME" if the IME is outdated.
- LTAKey.exe must still be running.
- Windows may show a language item (ENG/VIE) next to the clock.

WHICH ONE
Start with the hook. If an app doubles or drops letters, try the IME.

If an app does not work well with the IME, open Advanced > Edit list and set its Mechanism to "Always hook".)"},

{0xE9CE, L"Khi gặp lỗi", L"Problems",
LR"(KHÔNG GÕ ĐƯỢC TIẾNG VIỆT
- Xem biểu tượng ở khay: chữ E là đang tắt, bấm Alt+Z.
[store]- Chỉ bị ở một ứng dụng: ứng dụng đó có thể chạy quyền admin. Windows không cho LTAKey gõ vào đó. Hãy mở ứng dụng theo cách thường.
[exe]- Chỉ bị ở một ứng dụng: ứng dụng đó có thể chạy quyền admin. Bật Cài đặt chung > Chạy với quyền admin rồi mở lại LTAKey.
- Xem ứng dụng đó có bị đặt "Luôn tắt" trong danh sách riêng không.
- Tắt EVKey, UniKey nếu đang chạy.

CHỮ BỊ LẶP, NHƯ "đđ" HOẶC "tiêế"
Thường do gợi ý tự điền của trình duyệt hay Excel. Vào mục Nâng cao:
1. Bật "Sửa lỗi gợi ý, cách 1".
2. Chưa hết thì bật cách 2.
[exe]3. Vẫn chưa hết thì thử cơ chế IME.

MẤT CHỮ HOẶC NHẢY CHỮ
Tắt "Gửi cả cụm phím một lượt". Nếu chỉ bị ở một ứng dụng, hãy đặt riêng cho ứng dụng đó trong danh sách.

RA KÝ HIỆU LẠ
Bảng mã đang không phải Unicode. Bấm Ctrl+Shift+Alt+F3 để về Unicode.

ĐANG GÕ THÌ BỊ LỖI BẤT THƯỜNG
Bấm Ctrl+Shift+Alt+F12 để khởi động lại bộ gõ.

PHÍM TẮT KHÔNG CHẠY
Ứng dụng khác có thể đang giữ tổ hợp phím đó. Hãy chọn tổ hợp khác trong mục Gõ phím > Phím tắt.
[exe]
[exe]WINDOWS CẢNH BÁO KHI CÀI
[exe]File của LTAKey dùng chữ ký tự cấp nên Windows chưa nhận ra nhà phát hành. Chỉ tải từ trang phát hành chính thức trên GitHub.)",
LR"(VIETNAMESE DOES NOT WORK
- Look at the tray icon: E means off, so press Alt+Z.
[store]- Only in one app: it may run as administrator. Windows does not let LTAKey type there. Open that app normally instead.
[exe]- Only in one app: it may run as administrator. Turn on General > Run as administrator and restart LTAKey.
- Check whether the app is set to "Always off" in your list.
- Close EVKey or UniKey if they are running.

DOUBLED LETTERS, SUCH AS "đđ" OR "tiêế"
Usually caused by autocomplete in browsers or Excel. On the Advanced page:
1. Turn on "Autocomplete fix 1".
2. If that is not enough, turn on fix 2.
[exe]3. If it still happens, try the IME mechanism.

MISSING OR REORDERED LETTERS
Turn off "Send keys in one batch". If only one app is affected, set it for that app in the list.

ODD SYMBOLS
The charset is not Unicode. Press Ctrl+Shift+Alt+F3 to go back to Unicode.

TYPING SUDDENLY GOES WRONG
Press Ctrl+Shift+Alt+F12 to reset LTAKey.

A SHORTCUT DOES NOTHING
Another app may be using it. Choose a different one under Typing > Shortcuts.
[exe]
[exe]WINDOWS WARNS WHEN INSTALLING
[exe]LTAKey uses a self-signed certificate, so Windows does not recognize the publisher. Download only from the official GitHub releases page.)"},

{0xE72E, L"Riêng tư, cập nhật", L"Privacy, updates",
LR"(CHỮ BẠN GÕ
Bộ gõ phải nhận phím để ghép dấu. Chữ đang gõ chỉ nằm trong bộ nhớ, không ghi ra file. LTAKey chỉ gửi chữ đi khi bạn dùng AI, như dưới đây.

KHI NÀO LTAKEY NỐI MẠNG
Chỉ trong các trường hợp sau:
[exe]- Kiểm tra bản mới: mỗi lần mở và vài giờ một lần, LTAKey hỏi GitHub số phiên bản mới nhất, không gửi thông tin nào về bạn. Tắt được trong mục Thông tin.
[exe]- Bạn bấm "Cập nhật ngay": tải bộ cài từ GitHub.
- Bạn bấm "Kiểm tra bằng AI", soát chữ đang chọn khi đã nhập key, hoặc đã bật "AI soát lỗi khi đang gõ" (mặc định tắt). Văn bản được gửi tới hãng AI bạn chọn.
- Bạn bấm "Kiểm tra kết nối" trong mục Trợ lý AI. Key và một câu mẫu có sẵn được gửi tới hãng đó.

CẬP NHẬT
[store]Microsoft Store tự cập nhật LTAKey. Cài đặt và bảng gõ tắt vẫn giữ nguyên.
[store]
[store]BÁO LỖI, BÁO NỘI DUNG AI KHÔNG PHÙ HỢP
[store]Vào Thông tin > Báo lỗi, nội dung AI. Trang mở ra là trang công khai, đừng dán nội dung riêng tư hay API key.
[store]
[store]GỠ CÀI ĐẶT
[store]Settings > Apps > Installed apps > LTAKey > Uninstall. Windows xoá luôn cài đặt, bảng gõ tắt và API key đã lưu.
[exe]Khi có bản mới, nút "Cập nhật ngay" hiện ở góc dưới bên trái cửa sổ chính. Bấm vào thì LTAKey tải bộ cài, kiểm tra chữ ký, cài đè rồi tự mở lại. Cài đặt và bảng gõ tắt vẫn giữ nguyên. LTAKey không cài gì khi bạn chưa bấm.
[exe]Bản portable không tự cài được: nút sẽ mở trang tải về.

SAO LƯU, CHUYỂN MÁY
Vào Cài đặt chung > Mở thư mục rồi chép các file:
settings.ini (cài đặt), macro.txt (gõ tắt), apps.txt (theo ứng dụng), keymap.txt (kiểu gõ tự định nghĩa), chinhta.txt (từ của tôi).
ai.ini chứa key đã mã hoá, chép sang máy khác không dùng được. Hãy nhập lại key ở máy mới.)",
LR"(WHAT YOU TYPE
An input method has to receive keys to add marks. Your text stays in memory and is not written to a file. LTAKey sends text only when you use the AI, as described below.

WHEN LTAKEY USES THE NETWORK
Only when:
[exe]- Checking for updates: each time it opens and every few hours, LTAKey asks GitHub for the latest version number and sends nothing about you. You can turn this off on the About page.
[exe]- You click "Update now": it downloads the installer from GitHub.
- You click "Check with AI", check selected text with a key entered, or have turned on "AI checks as you type" (off by default). The text goes to the AI provider you chose.
- You click "Test connection" on the AI assistant page. The key and a built-in sample sentence are sent to that provider.

UPDATES
[store]Microsoft Store keeps LTAKey up to date. Your settings and macros are kept.
[store]
[store]REPORTING A PROBLEM OR INAPPROPRIATE AI CONTENT
[store]Open About > Report a problem or AI content. The page that opens is public, so do not paste private text or your API key.
[store]
[store]UNINSTALLING
[store]Settings > Apps > Installed apps > LTAKey > Uninstall. Windows also deletes your settings, macros and saved API key.
[exe]When there is a new version, an "Update now" button appears at the lower left of the main window. Click it and LTAKey downloads the installer, checks its signature, installs over the old version and reopens. Your settings and macros are kept. Nothing is installed until you click.
[exe]The portable version cannot update itself: the button opens the download page.

BACKUP AND MOVING
Open General > Open folder and copy these files:
settings.ini (settings), macro.txt (macros), apps.txt (per-app rules), keymap.txt (custom input method), chinhta.txt (my words).
ai.ini holds the encrypted key and does not work on another computer. Enter the key again there.)"},
};
constexpr int kTopicCount = static_cast<int>(std::size(kTopics));
static_assert(kTopicCount == static_cast<int>(Guide::Privacy) + 1, "Mỗi mục trong enum Guide cần một bài");

class GuideWindow : public Dialog {
public:
    explicit GuideWindow(int topic) : topic_(topic) { current = this; }
    ~GuideWindow() override { current = nullptr; }
    static GuideWindow* current;

    void show(int topic) {
        topic_ = topic;
        for (int i = 0; i < kTopicCount; ++i) setCheck(kNav + i, i == topic);
        std::wstring s;
        std::wistringstream lines(T(kTopics[topic].textVi, kTopics[topic].textEn));
        const std::wstring mine = packaged() ? L"[store]" : L"[exe]", other = packaged() ? L"[exe]" : L"[store]";
        for (std::wstring line; std::getline(lines, line);) {
            if (line.rfind(other, 0) == 0) continue;
            if (line.rfind(mine, 0) == 0) line.erase(0, mine.size());
            if (!s.empty()) s += L"\r\n";
            s += line;
        }
        SetWindowTextW(item(kBody), s.c_str());
    }

private:
    enum { kBody = 100, kNav = 200 };

    void build() override {
        int y = 8;
        for (int i = 0; i < kTopicCount; ++i) {
            if (packaged() && i == static_cast<int>(Guide::Mechanism)) continue;   // bản Store chỉ có Hook
            HWND h = navItem(T(kTopics[i].vi, kTopics[i].en), kTopics[i].icon, kNav + i, 8, y, 168);
            y += 37;
            if (!i) SetWindowLongPtrW(h, GWL_STYLE, GetWindowLongPtrW(h, GWL_STYLE) | WS_GROUP | WS_TABSTOP);
        }
        HWND body = add(L"EDIT", L"", WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, kBody, 188, 8, 480, 406,
                        WS_EX_CLIENTEDGE);
        SendMessageW(body, EM_SETLIMITTEXT, 0, 0);
        button(T(L"Đóng", L"Close"), IDCANCEL, 576, 424, 92, true);
        show(topic_);
    }
    void command(int id, int code) override {
        if (id == IDCANCEL || id == IDOK) return close();
        if (id >= kNav && id < kNav + kTopicCount && code == BN_CLICKED && id - kNav != topic_) show(id - kNav);
    }

    int topic_;
};
GuideWindow* GuideWindow::current = nullptr;

}  // namespace

void showGuide(Guide topic) {
    if (GuideWindow::current) {
        GuideWindow::current->show(static_cast<int>(topic));
        return GuideWindow::current->front();
    }
    (new GuideWindow(static_cast<int>(topic)))->open(GetModuleHandleW(nullptr), T(L"Hướng dẫn dùng LTAKey", L"LTAKey guide"), 676, 464);
}
