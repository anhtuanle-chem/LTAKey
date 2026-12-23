# Hồ sơ gửi Microsoft Store

Mỗi khối dưới đây để chép vào đúng ô trong Partner Center. Giới hạn độ dài lấy từ tài liệu Microsoft ngày 23/12/2026.

## 1. Đóng gói

Giá trị lấy ở Partner Center > ứng dụng LTAKey > Product identity (Store ID `9PMGLMRKJCQ7`). Chạy sau khi build:

    powershell -ExecutionPolicy Bypass -File packaging\store\pack.ps1 -Name "LTAKey.LTAKey" -Publisher "CN=546275BC-4B05-427D-959A-091E98B441F5" -PublisherName "LTAKey" -Title "LTAKey" -Out "$PWD\build\store-chinh-thuc"

File cần tải lên: `build\store-chinh-thuc\LTAKey-<phiên bản>.msix`. Không cần ký, Microsoft ký lại. Quét virus file này trước khi gửi. Chạy không kèm tham số thì ra bản thử trong `build\store`.

## 2. Properties

- Category: **Utilities & tools**
- Privacy policy URL: `https://github.com/anhtuanle-chem/LTAKey/blob/main/docs/QUYEN-RIENG-TU.md`
- Website: `https://github.com/anhtuanle-chem/LTAKey`
- Support contact info: `https://github.com/anhtuanle-chem/LTAKey/issues`
- Khai có dùng AI tạo nội dung (live generative AI): **có**
- Giá: miễn phí, không có mua trong ứng dụng

## 3. Store listing, tiếng Việt

Product name: `LTAKey`

### Short description (vi)

```text
Bộ gõ tiếng Việt miễn phí, mã nguồn mở cho Windows. Gõ Telex, VNI, VIQR, có gõ tắt, cài đặt riêng cho từng ứng dụng, chuyển bảng mã và kiểm tra chính tả.
```

### Description (vi)

```text
LTAKey là bộ gõ tiếng Việt miễn phí, mã nguồn mở, không quảng cáo và không cần tài khoản.

Mở LTAKey là gõ được ngay. Biểu tượng ở khay hệ thống hiện chữ V khi đang gõ tiếng Việt, chữ E khi đang tắt. Bấm Alt+Z để chuyển.

GÕ TIẾNG VIỆT
• Telex, VNI, VIQR và các kiểu gõ khác, có cả kiểu gõ tự định nghĩa
• Chọn cách đặt dấu cũ (hòa) hoặc mới (hoà)
• Unicode, TCVN3, VNI Windows và nhiều bảng mã khác
• Tự trả lại phím gốc khi từ không phải tiếng Việt

TIỆN ÍCH
• Gõ tắt, chèn được ngày giờ và đặt sẵn vị trí con trỏ
• Cài đặt riêng cho từng ứng dụng, ví dụ tự tắt tiếng Việt trong phần mềm lập trình
• Chuyển bảng mã cho văn bản, clipboard và file .txt
• Giao diện sáng hoặc tối, tiếng Việt hoặc tiếng Anh, có hướng dẫn trong ứng dụng

KIỂM TRA CHÍNH TẢ
• Từ điển có sẵn trên máy, dùng không cần mạng
• Kiểm tra bằng AI (không bắt buộc): tính năng này dùng AI tạo sinh trực tiếp để gợi ý sửa lỗi. Bạn cần tự có API key của một hãng như Google Gemini, OpenAI hoặc Anthropic, và có thể phải trả phí cho hãng đó. AI có thể sai, hãy đọc lại từng gợi ý.

QUYỀN RIÊNG TƯ
LTAKey không ghi lại chữ bạn gõ và không có máy chủ riêng. Chữ chỉ được gửi tới hãng AI bạn chọn, khi bạn bấm kiểm tra hoặc bật AI soát lỗi khi đang gõ. Tính năng đó mặc định tắt.

LƯU Ý
• Bản này không gõ được trong ứng dụng chạy bằng quyền quản trị viên.
• Đừng chạy cùng lúc với bộ gõ tiếng Việt khác.

LTAKey dùng engine ukengine của tác giả Phạm Kim Long và danh sách từ của Hồ Ngọc Đức. Phần mềm tự do theo giấy phép GPL-2.0-or-later. Mã nguồn: https://github.com/anhtuanle-chem/LTAKey
```

### Product features (vi), mỗi dòng một ô

```text
Gõ Telex, VNI, VIQR và kiểu gõ tự định nghĩa
Nhiều bảng mã: Unicode, TCVN3, VNI Windows...
Gõ tắt, chèn ngày giờ
Cài đặt riêng cho từng ứng dụng
Chuyển bảng mã cho văn bản, clipboard và file .txt
Kiểm tra chính tả bằng từ điển, không cần mạng
Kiểm tra bằng AI tạo sinh, dùng API key của bạn (không bắt buộc)
Giao diện sáng, tối, tiếng Việt và tiếng Anh
```

### Search terms (vi), tối đa 7

```text
bộ gõ tiếng Việt
gõ tiếng Việt
Telex
VNI
gõ tắt
chuyển mã tiếng Việt
kiểm tra chính tả
```

## 4. Store listing, tiếng Anh

Product name: `LTAKey`

### Short description (en)

```text
A free, open-source Vietnamese input method for Windows. Type with Telex, VNI or VIQR, use text macros and per-app settings, convert charsets and check spelling.
```

### Description (en)

```text
LTAKey is a free, open-source Vietnamese input method with no ads and no account.

Open it and start typing. The system tray icon shows V when Vietnamese is on and E when it is off. Press Alt+Z to switch.

TYPING
• Telex, VNI, VIQR and other input methods, including your own custom one
• Old (hòa) or new (hoà) tone placement
• Unicode, TCVN3, VNI Windows and many other charsets
• Restores what you typed when a word is not Vietnamese

TOOLS
• Text macros that can insert the date or time and place the cursor
• Per-app settings, for example Vietnamese always off in a code editor
• Charset conversion for text, the clipboard and .txt files
• Light and dark mode, Vietnamese and English interface, built-in guide

SPELLING CHECK (VIETNAMESE)
• Built-in dictionary that works offline
• AI check (optional): this feature uses live generative AI to suggest corrections. You need your own API key from a provider such as Google Gemini, OpenAI or Anthropic, which may charge you. The AI can be wrong, so review each suggestion.

PRIVACY
LTAKey does not record what you type and has no servers of its own. Text is sent only to the AI provider you choose, when you run a check or turn on AI checks as you type. That feature is off by default.

PLEASE NOTE
• This version cannot type in apps that run as administrator.
• Do not run it together with another Vietnamese input method.

LTAKey uses the ukengine typing engine by Pham Kim Long and the word list by Ho Ngoc Duc. Free software under GPL-2.0-or-later. Source code: https://github.com/anhtuanle-chem/LTAKey
```

### Product features (en)

```text
Telex, VNI, VIQR and custom input methods
Many charsets: Unicode, TCVN3, VNI Windows and more
Text macros with date and time
Per-app settings
Charset conversion for text, clipboard and .txt files
Offline spelling check with a built-in dictionary
Optional generative AI check with your own API key
Light and dark mode, Vietnamese and English interface
```

### Search terms (en)

```text
Vietnamese keyboard
Vietnamese input method
Vietnamese typing
Telex
VNI
charset converter
Vietnamese spelling check
```

## 5. Ảnh

`packaging\store\anh\vi` cho tiếng Việt, `packaging\store\anh\en` cho tiếng Anh. PNG 1920 x 1080, tải theo thứ tự tên file.

Copyright and trademark info: `© 2026 LTA`

Additional license terms:

```text
GPL-2.0-or-later. Full license text and source code: https://github.com/anhtuanle-chem/LTAKey
```

## 6. Submission options

### Vì sao cần runFullTrust

```text
LTAKey is a Vietnamese input method (Win32 desktop app). It must turn key presses into Vietnamese letters in any desktop app the user types in, using a low-level keyboard hook, a mouse hook that only detects clicks moving the text cursor, and SendInput. A sandboxed app cannot use these APIs. The hooks run only while LTAKey runs, with its icon in the system tray. The user can turn it off with Alt+Z or quit from the tray. Keystrokes are never logged or stored.
```

### Notes for certification

```text
WHAT IT IS
LTAKey is an open-source Vietnamese input method. Source code: https://github.com/anhtuanle-chem/LTAKey

HOW TO TEST (no account or key needed)
1. Start LTAKey. Its settings window opens and a V icon appears in the system tray (it may be under the ^ arrow).
2. Open Notepad and type: tieengs Vieetj
   Expected result: tiếng Việt
3. Press Alt+Z. The icon changes to E and keys are no longer converted. Press Alt+Z again to turn it back on.
4. To use English: Settings > "Cài đặt chung" > "Ngôn ngữ" > English, then "Lưu" (Save).
5. To quit: right-click the tray icon and choose "Thoát" (Quit).

KEYBOARD AND MOUSE HOOKS
An input method must see key presses to compose Vietnamese letters. LTAKey uses WH_KEYBOARD_LL and SendInput for this, and WH_MOUSE_LL only to notice clicks that move the text cursor. It does not log, store or transmit keystrokes, except for the optional AI feature below.

GENERATIVE AI (optional, inactive by default)
The user can enter their own API key from a third-party provider to check Vietnamese spelling. The app is fully functional without it.
- The app asks for consent before the first text is sent and names the provider that receives it.
- "AI checks as you type" is off by default and has a separate consent prompt. It skips password boxes.
- Consent is withdrawn by turning the feature off or choosing "Forget key".
- Users report inappropriate AI content from About > "Report a problem or AI content".

STARTUP
Starting with Windows is off by default and uses a StartupTask that the user turns on in Settings.

UPDATES
The Store version does not download or install any code. Updates come only from Microsoft Store.
```

## 7. Age ratings

Trả lời đúng theo thực tế: không bạo lực, tình dục, cờ bạc, mua bán; người dùng không trò chuyện hay chia sẻ với nhau trong ứng dụng.
Nếu hỏi ứng dụng có gửi dữ liệu người dùng cho bên thứ ba không: **có**, khi người dùng tự bật tính năng AI. Nếu hỏi về AI tạo sinh: **có**.

## 8. Trước khi bấm Submit

- [ ] Chính sách quyền riêng tư đã mở được ở địa chỉ trên
- [ ] Đã build, chạy test, quét virus đúng file .msix sẽ gửi
- [ ] Đã chạy Windows App Certification Kit
- [ ] Đã cài thử, gõ thử, lưu cài đặt và mở lại
