# Chính sách quyền riêng tư của LTAKey

Có hiệu lực từ 23/12/2026. Áp dụng cho LTAKey trên Windows, cả bản Microsoft Store và bản tải từ GitHub. ([English below](#ltakey-privacy-policy))

**Tóm tắt:** LTAKey không có máy chủ, tài khoản, quảng cáo hay thống kê sử dụng. Tác giả không nhận được dữ liệu nào từ máy bạn.
Chữ bạn gõ chỉ rời khỏi máy khi bạn dùng tính năng AI, và chỉ tới hãng AI bạn chọn.

## Dữ liệu xử lý ngay trên máy

- **Phím bấm:** bộ gõ phải nhận phím để ghép dấu. Vài chữ vừa gõ được giữ tạm trong bộ nhớ, không ghi ra file.
- **Tên và tiêu đề cửa sổ của ứng dụng đang dùng:** để áp dụng cài đặt riêng cho từng ứng dụng.
- **Loại ô và vị trí con trỏ:** để đặt ô gợi ý đúng chỗ và để AI không soát ô mật khẩu.
- **Clipboard:** chỉ dùng khi bạn chuyển mã, soát chữ đang chọn, hoặc bật tính năng gửi chữ qua clipboard.
- **Dữ liệu được lưu:** cài đặt, bảng gõ tắt, quy tắc theo ứng dụng, từ của bạn, và API key đã mã hoá theo tài khoản Windows (DPAPI).

## Dữ liệu gửi tới hãng AI

Tính năng AI không bắt buộc và mặc định không hoạt động. Muốn dùng, bạn phải tự nhập API key của một hãng.

| Khi nào | Gửi gì |
|---|---|
| Bấm "Kiểm tra bằng AI" hoặc soát chữ đang chọn | Đoạn văn trong cửa sổ kiểm tra và API key |
| Bật "AI soát lỗi khi đang gõ" (mặc định tắt, có hỏi trước khi bật) | Câu đang gõ trong mọi ứng dụng, tối đa khoảng 300 ký tự mỗi lần, và API key |
| Bấm "Kiểm tra kết nối" | API key và một câu mẫu có sẵn |

Khi soát lúc đang gõ, LTAKey bỏ qua ô mật khẩu, chế độ E và đoạn không có chữ tiếng Việt. LTAKey **không** biết nội dung nào khác là riêng tư,
nên hãy tắt tính năng này trước khi viết nội dung cần giữ kín.

Dữ liệu đi thẳng từ máy bạn tới hãng đó qua kết nối mã hoá (HTTPS), không qua máy chủ nào của LTAKey. Hãng cũng thấy địa chỉ IP của bạn.
Họ xử lý và có thể lưu văn bản theo chính sách của họ:

- [Google Gemini](https://policies.google.com/privacy). Ở gói miễn phí, Google có thể dùng văn bản để cải thiện sản phẩm.
- [OpenAI](https://openai.com/policies/privacy-policy/)
- [Anthropic](https://www.anthropic.com/legal/privacy)
- [Groq](https://groq.com/privacy-policy)
- [OpenRouter](https://openrouter.ai/privacy). OpenRouter chuyển văn bản tới bên chạy model bạn chọn.
- [DeepSeek](https://cdn.deepseek.com/policies/en-US/deepseek-privacy-policy.html)
- [Mistral](https://legal.mistral.ai/terms/privacy-policy/)
- xAI: xem trên trang x.ai

## Các kết nối khác

- **Bản tải từ GitHub:** hỏi GitHub số phiên bản mới nhất mỗi lần mở và vài giờ một lần (tắt được trong mục Thông tin), và tải bộ cài khi bạn bấm
  "Cập nhật ngay". GitHub thấy địa chỉ IP của bạn, như khi mở một trang web.
- **Bản Microsoft Store:** không làm hai việc trên. Microsoft Store lo việc cập nhật theo chính sách của Microsoft.

## Bạn kiểm soát dữ liệu thế nào

- **Ngừng gửi tới AI:** tắt "AI soát lỗi khi đang gõ" (phím tắt mặc định Ctrl+Alt+A). Muốn chặn hẳn thì bấm **Xoá key** trong mục Trợ lý AI.
- **Xem, sửa hoặc xoá dữ liệu đã lưu:** Cài đặt chung > Mở thư mục.
- **Xoá hết:** gỡ bản Microsoft Store thì Windows xoá luôn dữ liệu của LTAKey. Với bản tải từ GitHub, hãy xoá thêm thư mục LTAKey nếu còn.
- **Văn bản đã gửi tới hãng AI:** LTAKey không xoá được, hãy yêu cầu trực tiếp hãng đó.

## Thay đổi và liên hệ

Nếu cách dùng dữ liệu thay đổi, trang này sẽ được cập nhật cùng ngày hiệu lực mới. Lịch sử sửa đổi xem được trên GitHub.
Câu hỏi hoặc báo nội dung AI không phù hợp: [trang phản hồi của LTAKey](https://github.com/anhtuanle-chem/LTAKey/issues). Trang này công khai,
đừng ghi thông tin riêng tư hay API key.

---

# LTAKey privacy policy

Effective 23 December 2026. Applies to LTAKey for Windows, both the Microsoft Store version and the version downloaded from GitHub.

**In short:** LTAKey has no servers, accounts, ads or usage analytics. The author receives no data from your computer.
What you type leaves your computer only when you use the AI features, and goes only to the AI provider you choose.

## Data processed on your computer

- **Key presses:** an input method has to receive keys to add Vietnamese marks. The last few words are kept in memory and are not written to a file.
- **Name and window title of the app in use:** to apply your per-app settings.
- **Type of text box and cursor position:** to place hints correctly and to keep the AI out of password boxes.
- **Clipboard:** used only when you convert text, check selected text, or turn on sending text through the clipboard.
- **Saved data:** your settings, macros, per-app rules, own words, and your API key, encrypted for your Windows account (DPAPI).

## Data sent to an AI provider

The AI features are optional and inactive by default. To use them you must enter your own API key from a provider.

| When | What is sent |
|---|---|
| You click "Check with AI" or check selected text | The text in the checking window and the API key |
| You turn on "AI checks as you type" (off by default, asks before it is turned on) | The sentence you are typing in any app, up to about 300 characters at a time, and the API key |
| You click "Test connection" | The API key and a built-in sample sentence |

While checking as you type, LTAKey skips password boxes, E mode and passages without Vietnamese. It **cannot** tell what else is private,
so turn this feature off before writing anything confidential.

Data goes directly from your computer to that provider over an encrypted connection (HTTPS), never through a server run by LTAKey.
The provider also sees your IP address. It handles, and may keep, the text under its own policy:

- [Google Gemini](https://policies.google.com/privacy). On the free tier, Google may use the text to improve its products.
- [OpenAI](https://openai.com/policies/privacy-policy/)
- [Anthropic](https://www.anthropic.com/legal/privacy)
- [Groq](https://groq.com/privacy-policy)
- [OpenRouter](https://openrouter.ai/privacy). OpenRouter passes the text to whoever runs the model you choose.
- [DeepSeek](https://cdn.deepseek.com/policies/en-US/deepseek-privacy-policy.html)
- [Mistral](https://legal.mistral.ai/terms/privacy-policy/)
- xAI: see x.ai

## Other connections

- **GitHub version:** asks GitHub for the latest version number each time it opens and every few hours (can be turned off on the About page), and
  downloads the installer when you click "Update now". GitHub sees your IP address, as with any web page.
- **Microsoft Store version:** does neither. Microsoft Store handles updates under Microsoft's policy.

## Your controls

- **Stop sending text to the AI:** turn off "AI checks as you type" (default shortcut Ctrl+Alt+A). To block it completely, click **Forget key** on the AI assistant page.
- **See, change or delete saved data:** General > Open folder.
- **Delete everything:** uninstalling the Microsoft Store version also deletes LTAKey's data. For the GitHub version, also delete the LTAKey folder if it remains.
- **Text already sent to an AI provider:** LTAKey cannot delete it. Ask that provider directly.

## Changes and contact

If the way data is used changes, this page is updated with a new effective date. Its history is on GitHub.
Questions, or to report inappropriate AI content: [LTAKey feedback page](https://github.com/anhtuanle-chem/LTAKey/issues). It is public,
so do not include private information or your API key.
