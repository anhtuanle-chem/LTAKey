#include "guide_window.h"

#include <windows.h>

#include <iterator>
#include <string>

#include "ui.h"

namespace {

struct Topic { wchar_t icon; const wchar_t *vi, *en, *textVi, *textEn; };

// Theo thứ tự của enum Guide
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
Mục Giao diện có nền sáng hoặc tối, màu nhấn, cỡ cửa sổ, màu chữ và viền của biểu tượng ở khay.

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
The Appearance page has light and dark mode, accent color, window size, and the colors of the tray icon.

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
- Tự định nghĩa: bấm "Sửa phím" để chọn phím nào ra dấu nào.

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
- Tự định nghĩa (custom): click "Edit keys" to choose your own keys.

TYPING WITHOUT MARKS
Type the mark key once more to undo it, for example tess gives tes. Or press Alt+Z to turn Vietnamese off.

CHARSET
Keep Unicode for almost everything. Use TCVN3 (.VnTime fonts) or VNI Windows (VNI-Times fonts) only for old documents.

TONE PLACEMENT
Old: hòa, thủy. New: hoà, thuỷ. Both are correct.)"},

{0xE945, L"Phím tắt", L"Shortcuts",
LR"(PHÍM CHÍNH
- Alt+Z: bật hoặc tắt tiếng Việt.
- Chuyển Hook/IME và Trả từ về phím gốc: chưa đặt sẵn, bạn tự chọn trong mục Phím tắt.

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
- Switch hook/IME and Restore typed keys have no default. Choose them on the Shortcuts page.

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
Đang ở ứng dụng nào, bấm chuột phải vào biểu tượng ở khay rồi chọn "Luôn tắt tiếng Việt trong..." hoặc "Luôn bật tiếng Việt trong...".

NHỚ CHẾ ĐỘ V/E THEO ỨNG DỤNG
Bật mục này thì LTAKey tự nhớ lần cuối bạn để V hay E ở từng ứng dụng.

DANH SÁCH RIÊNG
Mục Ứng dụng > Danh sách. Với mỗi ứng dụng có thể chọn:
- Luôn bật hoặc luôn tắt tiếng Việt
- Bảng mã, kiểu gõ, gõ tắt riêng
- Cách gửi phím, cách sửa lỗi gợi ý, luôn dùng Hook

THEO TIÊU ĐỀ CỬA SỔ
Điền thêm ô "Tiêu đề có chữ" để quy tắc chỉ áp dụng cho một trang hay một tài liệu. Ví dụ ứng dụng chrome.exe, tiêu đề Google Docs; Gmail. Các tiêu đề cách nhau bằng dấu chấm phẩy.

ALT+Z TRONG ỨNG DỤNG CÓ QUY TẮC
Vẫn dùng được, nhưng chỉ có tác dụng tới khi bạn chuyển sang ứng dụng khác.)",
LR"(THE QUICKEST WAY
While using an app, right-click the tray icon and choose "Always off in..." or "Always on in...".

REMEMBER V/E PER APP
When on, LTAKey remembers whether you last used V or E in each app.

YOUR OWN LIST
Apps page > Edit list. For each app you can choose:
- Vietnamese always on or always off
- Its own charset, input method and macros
- How keys are sent, the autocomplete fix, always use the hook

BY WINDOW TITLE
Fill in "Title contains" to limit a rule to one page or document. Example: app chrome.exe, title Google Docs; Gmail. Separate titles with semicolons.

ALT+Z IN AN APP WITH A RULE
It still works, but only until you switch to another app.)"},

{0xE8D2, L"Gõ tắt", L"Macros",
LR"(DÙNG THẾ NÀO
Mở Công cụ > Bảng gõ tắt, thêm một dòng: Thay thế "vn", Bằng "Việt Nam".
Từ đó gõ vn rồi bấm dấu cách, Enter hoặc Tab sẽ ra Việt Nam.

CHÈN NGÀY GIỜ
Trong nội dung, viết mẫu ngày giờ giữa hai dấu %:
%dd/MM/yyyy% ra ngày hôm nay
%HH:mm% ra giờ lúc gõ
%dddd% ra thứ trong tuần

ĐẶT SẴN CON TRỎ
Viết một dấu | ở chỗ muốn đặt con trỏ. Ví dụ \frac{|}{} sẽ đưa con trỏ vào giữa cặp ngoặc đầu. Muốn có một dấu | thật thì viết %|%.

CÁC MỤC LIÊN QUAN
- Vẫn gõ tắt khi tắt tiếng Việt: chỉ có ở cơ chế Hook.
- Dùng clipboard khi gõ tắt: bật nếu nội dung dài bị chậm hoặc thiếu chữ.

SAO LƯU
Bảng gõ tắt nằm trong macro.txt cạnh LTAKey.exe. Bấm "Tải từ file..." trong bảng gõ tắt để lấy từ một file khác.)",
LR"(HOW IT WORKS
Open Tools > Macro table and add a line: Replace "vn", With "Việt Nam".
Then type vn followed by Space, Enter or Tab to get Việt Nam.

DATE AND TIME
Write a date pattern between two % signs:
%dd/MM/yyyy% gives today's date
%HH:mm% gives the current time
%dddd% gives the day of the week

CURSOR POSITION
Put one | where the cursor should go. For example \frac{|}{} places it inside the first braces. For a real | write %|%.

RELATED OPTIONS
- Macros also when Vietnamese is off: keyboard hook only.
- Use clipboard for macros: turn on if long macros are slow or lose letters.

BACKUP
Macros are in macro.txt next to LTAKey.exe. "Load from file..." in the macro table reads another file.)"},

{0xE73E, L"Chính tả", L"Spelling",
LR"(LTAKey có ba mức kiểm tra.

1. TRONG LÚC GÕ
- Kiểm tra chính tả: chỉ bỏ dấu khi các chữ ghép được thành âm tiếng Việt.
- Tự khôi phục phím với từ sai: từ không phải tiếng Việt thì trả lại đúng phím đã bấm.
- Nhắc lỗi chính tả khi gõ: hiện ô nhỏ khi bạn viết một từ hay sai.

2. KIỂM TRA MỘT ĐOẠN VĂN, TRÊN MÁY
Mở Công cụ > Kiểm tra chính tả văn bản, dán văn bản rồi bấm "Kiểm tra". Phần này dùng từ điển có sẵn, không cần mạng, nhưng không hiểu nghĩa của câu.

3. KIỂM TRA BẰNG AI
Tìm được cả lỗi sai theo ngữ cảnh. Xem mục "AI".

SỬA LỖI
- Bấm một dòng để xem chỗ sai trong văn bản.
- "Sửa chỗ này" hoặc bấm đúp: thay rồi chuyển sang chỗ kế tiếp.
- "Sửa tất cả": thay mọi chỗ có gợi ý. Bấm Ctrl+Z trong ô văn bản để hoàn tác.
- "Bỏ qua từ này": không báo lỗi từ đó nữa.

TỪ CỦA TÔI
Mỗi dòng viết sai = đúng, ví dụ ko = không. Để không báo lỗi một từ, viết từ đó ở cả hai bên: Đăk = Đăk.)",
LR"(LTAKey checks spelling at three levels.

1. WHILE YOU TYPE
- Spell check: adds marks only when the letters can form a Vietnamese syllable.
- Restore keys for invalid words: puts back what you typed if the word is not Vietnamese.
- Warn about misspellings: shows a small hint for commonly misspelled words.

2. A WHOLE TEXT, ON YOUR COMPUTER
Open Tools > Check spelling of a text, paste the text and click "Check". This uses the built-in dictionary and works offline, but does not understand the sentence.

3. WITH AI
Also finds words that are wrong in context. See "AI".

FIXING
- Click a row to see the place in the text.
- "Fix this" or double-click: replaces it and moves to the next one.
- "Fix all": applies every suggestion. Press Ctrl+Z in the text box to undo.
- "Ignore word": stops reporting that word.

MY WORDS
One per line, wrong = right, for example ko = không. To accept a word, write it on both sides: Đăk = Đăk.)"},

{0xEA80, L"AI", L"AI",
LR"(AI LÀM ĐƯỢC GÌ
Claude của Anthropic đọc cả câu, nên thấy được những chữ viết đúng nhưng dùng sai chỗ. Ví dụ "dành chiến thắng" phải là "giành chiến thắng".

CHUẨN BỊ (LÀM MỘT LẦN)
1. Mở Công cụ > AI kiểm tra chính tả > Cài đặt.
2. Bấm "Lấy key...", đăng nhập Claude Console và tạo một API key.
3. Dán key vào ô, chọn model, bấm "Thử key" rồi "Lưu".

DÙNG
Mở Công cụ > Kiểm tra chính tả văn bản, dán văn bản rồi bấm "Kiểm tra bằng AI". Mỗi lần gửi được khoảng 20.000 ký tự. AI có thể sai hoặc bỏ sót, nên hãy đọc lại từng gợi ý.

CHI PHÍ
Anthropic tính phí theo lượng chữ gửi đi và nhận về, tính vào tài khoản API của bạn. LTAKey không thu gì. Số token đã dùng hiện sau mỗi lần kiểm tra. Nên đặt hạn mức chi tiêu trong Claude Console.
Opus kỹ nhất và đắt nhất, Haiku rẻ nhất.

RIÊNG TƯ
- Chỉ văn bản trong ô kiểm tra được gửi, và chỉ khi bạn bấm nút. Chữ bạn gõ ở nơi khác không bao giờ được gửi.
- Anthropic có thể lưu văn bản theo chính sách của họ (với Claude Opus 5.6 là 30 ngày). Đừng gửi mật khẩu hay tài liệu mật.
- Key được mã hoá theo tài khoản Windows của bạn. Ai dùng được tài khoản đó thì vẫn dùng được key.

KHI BỊ LỖI
- "API key không đúng": tạo key mới rồi dán lại.
- "Vấn đề về thanh toán": nạp thêm tiền trong mục Billing của Claude Console.
- "Quá nhiều lần": đợi một lúc rồi thử lại.)",
LR"(WHAT IT DOES
Anthropic's Claude reads the whole sentence, so it can spot words that are spelled correctly but wrong in context. For example "dành chiến thắng" should be "giành chiến thắng".

SET UP ONCE
1. Open Tools > AI spelling check > Set up.
2. Click "Get a key...", sign in to the Claude Console and create an API key.
3. Paste the key, choose a model, click "Test key", then "Save".

USE
Open Tools > Check spelling of a text, paste the text and click "Check with AI". About 20,000 characters can be sent at a time. The AI can be wrong or miss mistakes, so review each suggestion.

COST
Anthropic charges your API account for the text sent and received. LTAKey charges nothing. The tokens used are shown after each check. Consider setting a spending limit in the Claude Console.
Opus is the most thorough and most expensive, Haiku the cheapest.

PRIVACY
- Only the text in the check box is sent, and only when you click the button. What you type elsewhere is never sent.
- Anthropic may keep the text under its own policy (30 days for Claude Opus 5.6). Do not send passwords or confidential documents.
- The key is encrypted for your Windows account. Anyone who can use that account can use the key.

IF IT FAILS
- "The API key is wrong": create a new key and paste it.
- "Billing problem": add credit under Billing in the Claude Console.
- "Too many requests": wait a while and try again.)"},

{0xE8AB, L"Chuyển mã", L"Converter",
LR"(KHI NÀO CẦN
Văn bản cũ mở ra thành những ký hiệu lạ như "TiÕng ViÖt" thường là do dùng bảng mã TCVN3 hoặc VNI.

CÁCH LÀM
1. Mở Công cụ > Chuyển mã tiếng Việt.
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
1. Open Tools > Vietnamese converter.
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
LR"(LTAKey có hai cách nhận phím. Chọn ở ô "Cơ chế" trong mục Gõ phím.

HOOK BÀN PHÍM (mặc định)
- Dùng ngay, không cần cài.
- Chạy được ở hầu hết ứng dụng.
- Muốn gõ trong ứng dụng chạy quyền admin thì LTAKey cũng phải chạy quyền admin (mục Hệ thống).

IME CỦA WINDOWS
- Windows đưa phím thẳng cho bộ gõ, nên ít bị lỗi gợi ý tự điền trong trình duyệt và Excel.
- Phải cài một lần: Hệ thống > Cài..., đồng ý khi Windows hỏi quyền admin, rồi chọn cơ chế IME và bấm Lưu. Mở lại các ứng dụng đang chạy.
- LTAKey.exe vẫn phải chạy.
- Windows có thể hiện thêm mục ngôn ngữ (ENG/VIE) cạnh đồng hồ.

NÊN DÙNG CÁI NÀO
Cứ dùng Hook. Nếu một ứng dụng hay bị lặp chữ hoặc mất chữ, hãy thử IME.

Ứng dụng nào không hợp với IME thì vào Ứng dụng > Danh sách, đặt Cơ chế là "Luôn dùng hook" cho riêng ứng dụng đó.)",
LR"(LTAKey can receive keys in two ways. Choose under "Mechanism" on the Typing page.

KEYBOARD HOOK (default)
- Works at once, nothing to install.
- Works in most apps.
- To type in an app that runs as administrator, LTAKey must also run as administrator (System page).

WINDOWS IME
- Windows passes keys directly to LTAKey, which avoids most autocomplete problems in browsers and Excel.
- Install it once: System > Install..., accept the administrator prompt, then choose the IME mechanism and click Save. Restart open apps.
- LTAKey.exe must still be running.
- Windows may show a language item (ENG/VIE) next to the clock.

WHICH ONE
Start with the hook. If an app doubles or drops letters, try the IME.

If an app does not work well with the IME, open Apps > Edit list and set its Mechanism to "Always hook".)"},

{0xE9CE, L"Khi gặp lỗi", L"Problems",
LR"(KHÔNG GÕ ĐƯỢC TIẾNG VIỆT
- Xem biểu tượng ở khay: chữ E là đang tắt, bấm Alt+Z.
- Chỉ bị ở một ứng dụng: ứng dụng đó có thể chạy quyền admin. Bật Hệ thống > Chạy với quyền admin rồi mở lại LTAKey.
- Xem ứng dụng đó có bị đặt "Luôn tắt" trong danh sách riêng không.
- Tắt EVKey, UniKey nếu đang chạy.

CHỮ BỊ LẶP, NHƯ "đđ" HOẶC "tiêế"
Thường do gợi ý tự điền của trình duyệt hay Excel. Vào mục Ứng dụng:
1. Bật "Sửa lỗi gợi ý, cách 1".
2. Chưa hết thì bật cách 2.
3. Vẫn chưa hết thì thử cơ chế IME.

MẤT CHỮ HOẶC NHẢY CHỮ
Tắt "Gửi cả cụm phím một lượt". Nếu chỉ bị ở một ứng dụng, hãy đặt riêng cho ứng dụng đó trong danh sách.

RA KÝ HIỆU LẠ
Bảng mã đang không phải Unicode. Bấm Ctrl+Shift+Alt+F3 để về Unicode.

ĐANG GÕ THÌ BỊ LỖI BẤT THƯỜNG
Bấm Ctrl+Shift+Alt+F12 để khởi động lại bộ gõ.

PHÍM TẮT KHÔNG CHẠY
Ứng dụng khác có thể đang giữ tổ hợp phím đó. Hãy chọn tổ hợp khác trong mục Phím tắt.

WINDOWS CẢNH BÁO KHI CÀI
File của LTAKey dùng chữ ký tự cấp nên Windows chưa nhận ra nhà phát hành. Chỉ tải từ trang phát hành chính thức trên GitHub.)",
LR"(VIETNAMESE DOES NOT WORK
- Look at the tray icon: E means off, so press Alt+Z.
- Only in one app: it may run as administrator. Turn on System > Run as administrator and restart LTAKey.
- Check whether the app is set to "Always off" in your list.
- Close EVKey or UniKey if they are running.

DOUBLED LETTERS, SUCH AS "đđ" OR "tiêế"
Usually caused by autocomplete in browsers or Excel. On the Apps page:
1. Turn on "Autocomplete fix 1".
2. If that is not enough, turn on fix 2.
3. If it still happens, try the IME mechanism.

MISSING OR REORDERED LETTERS
Turn off "Send keys in one batch". If only one app is affected, set it for that app in the list.

ODD SYMBOLS
The charset is not Unicode. Press Ctrl+Shift+Alt+F3 to go back to Unicode.

TYPING SUDDENLY GOES WRONG
Press Ctrl+Shift+Alt+F12 to reset LTAKey.

A SHORTCUT DOES NOTHING
Another app may be using it. Choose a different one on the Shortcuts page.

WINDOWS WARNS WHEN INSTALLING
LTAKey uses a self-signed certificate, so Windows does not recognize the publisher. Download only from the official GitHub releases page.)"},

{0xE72E, L"Riêng tư, cập nhật", L"Privacy, updates",
LR"(CHỮ BẠN GÕ
Bộ gõ phải nhận phím để ghép dấu. Chữ đang gõ chỉ nằm trong bộ nhớ, không ghi ra file và không gửi đi đâu.

KHI NÀO LTAKEY NỐI MẠNG
Chỉ trong các trường hợp sau:
1. Bạn bấm "Kiểm tra cập nhật", hoặc đã bật "Tự kiểm tra bản mới" (mặc định tắt). LTAKey hỏi GitHub số phiên bản mới nhất, không gửi thông tin nào về bạn.
2. Bạn bấm "Kiểm tra bằng AI". Văn bản trong ô kiểm tra được gửi tới Anthropic.
3. Bạn bấm "Thử key" trong Cài đặt AI. Chỉ key và tên model được gửi tới Anthropic.

CẬP NHẬT
LTAKey không tự tải và không tự cài. Khi có bản mới, bạn mở trang phát hành, tải file cài và chạy. Cài đè lên bản cũ được, cài đặt và bảng gõ tắt vẫn giữ nguyên.

SAO LƯU, CHUYỂN MÁY
Vào Thông tin > Mở thư mục rồi chép các file:
settings.ini (cài đặt), macro.txt (gõ tắt), apps.txt (theo ứng dụng), keymap.txt (kiểu gõ tự định nghĩa), chinhta.txt (từ của tôi).
ai.ini chứa key đã mã hoá, chép sang máy khác không dùng được. Hãy nhập lại key ở máy mới.)",
LR"(WHAT YOU TYPE
An input method has to receive keys to add marks. Your text stays in memory. It is not written to a file or sent anywhere.

WHEN LTAKEY USES THE NETWORK
Only when:
1. You click "Check for updates", or have turned on "Check for new versions automatically" (off by default). LTAKey asks GitHub for the latest version number and sends nothing about you.
2. You click "Check with AI". The text in the check box is sent to Anthropic.
3. You click "Test key" in AI settings. Only the key and model name are sent to Anthropic.

UPDATES
LTAKey never downloads or installs anything by itself. When there is a new version, open the releases page, download the installer and run it. It installs over the old version and keeps your settings and macros.

BACKUP AND MOVING
Open About > Open folder and copy these files:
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
        for (const wchar_t* p = T(kTopics[topic].textVi, kTopics[topic].textEn); *p; ++p) {
            if (*p == L'\n') s += L'\r';
            s += *p;
        }
        SetWindowTextW(item(kBody), s.c_str());
    }

private:
    enum { kBody = 100, kNav = 200 };

    void build() override {
        for (int i = 0; i < kTopicCount; ++i) {
            HWND h = navItem(T(kTopics[i].vi, kTopics[i].en), kTopics[i].icon, kNav + i, 8, 8 + i * 37, 168);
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
