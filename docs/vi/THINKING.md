# Tư duy phân tích và giải quyết yêu cầu — qua project MiniWinrar

Chỉ có bản tiếng Việt · [Mục lục tài liệu](../README.md)

Tài liệu này để học cách đi từ một đề bài ngắn đến một chương trình chạy được: đọc yêu cầu, phát hiện chỗ mơ hồ, chọn giải pháp, kiểm chứng, và sửa khi hiểu sai.

> **Tài liệu này là gì:** phần giải thích được viết lại sau khi làm, dựa trên đề bài, tin nhắn của bạn, `TASK_ANALYSIS.md`, `docs/vi/VERIFICATION_LOG.md` và code. Nó không phải bản ghi nguyên vẹn suy nghĩ bên trong của AI. Nó trình bày lý do của các quyết định theo cách một kỹ sư có thể làm theo. Cả những chỗ làm sai cũng được ghi lại, vì đó là phần dễ học nhất.

## Mục lục

1. [Toàn bộ yêu cầu của Task](#1-toàn-bộ-yêu-cầu-của-task)
2. [Đọc đề: tách cái đã nói, cái ngầm hiểu, cái chưa rõ](#2-đọc-đề-tách-cái-đã-nói-cái-ngầm-hiểu-cái-chưa-rõ)
3. [Vòng suy luận dùng cho mọi yêu cầu](#3-vòng-suy-luận-dùng-cho-mọi-yêu-cầu)
4. [Chia bài toán lớn thành việc nhỏ](#4-chia-bài-toán-lớn-thành-việc-nhỏ)
5. [Các tình huống thật và cách suy luận](#5-các-tình-huống-thật-và-cách-suy-luận)
6. [Gỡ lỗi: ba lỗi thật](#6-gỡ-lỗi-ba-lỗi-thật)
7. [Những chỗ đã làm sai và bài học](#7-những-chỗ-đã-làm-sai-và-bài-học)
8. [Kiểm chứng: làm sao biết là đúng](#8-kiểm-chứng-làm-sao-biết-là-đúng)
9. [Khung câu hỏi để tự luyện](#9-khung-câu-hỏi-để-tự-luyện)

---

## 1. Toàn bộ yêu cầu của Task

### 1.1. Đề bài hiện hành

Đề bài gốc không được đưa vào repo. Tóm tắt: một công cụ C/C++ duy nhất nén, giải nén, mã hóa và giải mã file hoặc thư mục; quản lý nhiều cặp Public/Private Key theo Key ID; mỗi file dùng một Session Key riêng được mã hóa bằng Public Key; file kết quả gồm Header (Signature, File Size, Key ID, thông tin khôi phục Session Key) và Content (dữ liệu và metadata). Chi tiết định dạng: [FORMAT_SPEC.md](FORMAT_SPEC.md).

### 1.2. Yêu cầu bổ sung trong quá trình làm (tóm tắt, theo thứ tự thời gian)

Đề bài chỉ là điểm xuất phát. Phần lớn yêu cầu đến sau, và nhiều yêu cầu **thay thế** yêu cầu trước.

| # | Yêu cầu (tóm tắt) | Loại |
| --- | --- | --- |
| R01 | Lập tài liệu hướng dẫn thực hiện task (phân tích theo mẫu báo cáo có sẵn); không cần chương trình kiểm thử | Tài liệu, phạm vi |
| R02 | Dùng mbedTLS thay OpenSSL để nhẹ và dễ build | Công nghệ |
| R03 | Chốt phiên bản mbedTLS 3.5.x | Công nghệ |
| R04 | Cấu trúc thư mục theo kiểu Solution của Visual Studio | Cấu trúc |
| R05 | Thêm file chia công việc thành từng bước để làm và đánh dấu dần | Tài liệu |
| R06 | Tổ chức các bước theo module và function để có cái nhìn tổng quát | Phản hồi |
| R07 | Bắt đầu hiện thực dự án từ bản phân tích | Hiện thực |
| R08 | Code chỉ dùng tiếng Anh | Quy ước |
| R09 | Code C# không throw exception, chỉ trả giá trị lỗi | Quy ước |
| R10 | Mã hóa được cả thư mục; chương trình C# chạy được trên .NET 8 và .NET Framework, ưu tiên tương thích | Chức năng, tương thích |
| R11 | Tạo bộ skill dùng lâu dài, dựa trên các nguồn uy tín và kinh nghiệm từ project | Công cụ |
| R12 | Skill phải dùng chung cho nhiều project, không mang tên riêng của project này | Phản hồi |
| R13 | Không đưa thư mục skill vào từng dự án; người dùng tự chép khi cần | Phản hồi |
| R14 | Đưa dự án lên GitHub, không kèm skill | Phát hành |
| R15 | Commit không có dòng đồng tác giả Claude | Quy ước git |
| R16 | Làm README trên GitHub đẹp hơn | Tài liệu |
| R17 | Đặc tả rõ kích thước từng trường trong header `.mwr` | Tài liệu |
| R18 | Sửa khung bảng bị lệch khi hiển thị | Sửa lỗi hiển thị |
| R19 | Hỗ trợ thêm Windows x86 | Nền tảng |
| R20 | Chừa lại cách xác thực để push lên GitHub | Ràng buộc làm việc |
| R21 | Hỏi độ dài khóa RSA-OAEP và lý do chọn 3072 bit | Câu hỏi |
| R22 | Ghi lý do chọn thuật toán vào tài liệu | Tài liệu, phát hành |
| R23 | C++ cũng không dùng exception; thiết kế interface theo C++ Core Guidelines, Google C++ Style Guide, GSL; phần C++ dùng WinAPI | Quy ước, kiến trúc |
| R24 | Vì là project học tập: giải thích ngắn gọn các hàm, biến quan trọng theo chuẩn, kèm thuật ngữ chuyên ngành | Tài liệu |
| R25 | Đưa yêu cầu chú thích vào skill | Công cụ |
| R26 | Đẩy thay đổi lên GitHub | Phát hành |
| R27 | Không tự push khi chưa được yêu cầu | Quy ước git |
| R28 | Áp dụng chuẩn chú thích cho chương trình C# | Tài liệu |
| R29 | Đẩy thay đổi lên GitHub | Phát hành |
| R30 | Bỏ chương trình C#; mã hóa và giải mã chung một app; bỏ GSL; Session Key nằm trong header | Thay đổi lớn |
| R31 | Định dạng code dễ đọc, không gộp nhiều lệnh trên một dòng | Quy ước |
| R32 | Ngoặc nhọn rỗng để cùng dòng; có nội dung thì xuống dòng | Quy ước |
| R33 | Không dùng `assert`, không xử lý lỗi bằng `terminate` hay `abort` | Quy ước |
| R34 | Các module không phụ thuộc chặt vào nhau, lắp ráp được như lego | Kiến trúc |
| R35 | Bỏ `Status`/`Result` vì khó hiểu | Thiết kế |
| R36 | Một module riêng (.h/.cpp) để khai báo lỗi từ giá trị trả về của các module khác | Thiết kế |
| R37 | Thông báo lỗi có chuỗi mặc định và cho phép tùy chỉnh | Thiết kế |
| R38 | Thắc mắc: đổi sang `ErrorCode` + tham số out có buộc đổi prototype các API khác không | Thắc mắc |
| R39 | Đồng ý hiện thực, với cách không phải đổi prototype | Điều chỉnh |
| R40 | Chỉ ra chỗ còn sót `Result`, rồi xác nhận cách sửa | Phản hồi, xác nhận |
| R41 | Dùng C++14 | Chuẩn ngôn ngữ |
| R42 | Sơ đồ hóa code bằng UML | Tài liệu |
| R43 | Cập nhật tài liệu, xóa file thừa | Bảo trì |
| R44 | Viết tài liệu trình bày cách tư duy khi nhận yêu cầu, mở đầu bằng toàn bộ yêu cầu | Tài liệu |
| R45 | Bỏ phần giải mã bằng C# khỏi đề; task là nén, giải nén, mã hóa và giải mã trong một tool | Đổi đề bài |
| R46 | Cập nhật tài liệu | Bảo trì |

### 1.3. Yêu cầu đang có hiệu lực (sau khi gộp các thay đổi)

- Một chương trình C++14 `MiniWinrar`: quản lý nhiều cặp key có ID, mã hóa và giải mã file hoặc thư mục.
- Header có Signature, File Size, Key ID và Session Key đã mã hóa. Content có dữ liệu mã hóa và metadata; thời gian là Unix millisecond 8 byte.
- Mỗi file `.mwr` có một Session Key riêng.
- Chạy trên Windows x64 và x86.
- Không exception, `assert`, `abort`, GSL; không `Status`/`Result`; hàm trả `ErrorCode`.
- Các module lắp ráp được như lego.
- Code tiếng Anh, có chú thích Doxygen; một lệnh một dòng.
- Không tự commit hay push; không thêm dòng đồng tác giả.

Điểm cần chú ý: đề ban đầu yêu cầu hai công cụ viết bằng hai ngôn ngữ. R30 gộp code, R45 đổi luôn đề bài. Khi đề đổi, phải cập nhật đề bài, **ghi lại sự thay đổi** (CHG-30) và **chạy lại Checkpoint** trên sản phẩm hiện tại, vì bằng chứng của sản phẩm cũ không chứng minh được sản phẩm mới.

---

## 2. Đọc đề: tách cái đã nói, cái ngầm hiểu, cái chưa rõ

Đề dài chưa tới một trang. Cách đọc: gạch từng câu và hỏi "câu này buộc mình làm gì, và nó **không** nói gì?".

| Câu trong đề | Suy ra | Chỗ chưa rõ | Cách xử lý |
| --- | --- | --- | --- |
| "tương tự WinRAR" | Phải nén, không chỉ mã hóa | Một file hay cả thư mục? | Ban đầu giả định một file (ASM-01); giả định bị bác ở R10, thiết kế đổi sang nhiều entry |
| "Nén, giải nén, mã hóa, giải mã trong cùng một công cụ", "viết bằng C/C++" | Một chương trình, hai chiều xử lý dùng chung định dạng | Mã hóa cả thư mục? | Làm được cả file và thư mục |
| "Mã hóa chỉ cần Public Key" | Máy chỉ mã hóa không cần khả năng giải mã | — | Đây là dấu hiệu của **mã hóa lai** |
| "thuật toán đối xứng ... (tự lựa chọn)" | Phải chọn **và giải thích được** | Có cần chống sửa file không? | Có, chọn cách mã hóa có xác thực |
| "Mỗi file một Session Key ... mã hóa bằng Public Key" | Session Key ngẫu nhiên, bọc bằng RSA | RSA bao nhiêu bit, padding gì? | 3072 bit, OAEP-SHA256 |
| "File Size" | Một trường trong Header | Trước hay sau khi nén? | Ghi thành giả định (ASM-06): kích thước gốc |
| "atime, ctime, mtime ... ms, 8 byte" | Số nguyên 64 bit | `ctime` trên Windows nghĩa là gì? | Lấy "change time" thật, lưu thêm creation time |
| Không nhắc giao diện | — | GUI hay CLI? | Giả định CLI (ASM-02), đánh dấu chưa xác nhận |

**Nguyên tắc:** chỗ không rõ thì đừng đoán rồi quên. Viết thành giả định có ID, ghi "nếu sai thì phải sửa gì". Khi giả định bị bác (như ASM-01), bạn biết ngay phần nào bị ảnh hưởng.

---

## 3. Vòng suy luận dùng cho mọi yêu cầu

```text
1. Người ta thật sự muốn gì?        (câu chữ  ≠  mục đích)
2. Hiện trạng ra sao?               (đọc code, chạy thử, đừng nhớ theo trí nhớ)
3. Ràng buộc nào đang có hiệu lực?  (yêu cầu cũ chưa bị thay thế)
4. Có những phương án nào?           (ít nhất 2, kể cả "không cần sửa")
5. Cái giá của từng phương án?       (công sức, rủi ro, tương thích)
6. Chọn, làm theo bước nhỏ.
7. Kiểm chứng bằng bằng chứng thật.
8. Báo cáo trung thực: đã làm gì, chưa làm gì, chưa chắc gì.
```

Ví dụ áp dụng cho R30 "sessionkey được encrypt vào header":

- Bước 1: bạn muốn Session Key nằm trong Header ở dạng đã mã hóa.
- Bước 2: đọc lại định dạng thì Header **đã có** trường `EncSessionKey`.
- Kết luận: không đổi định dạng. Chỉ viết rõ trong tài liệu và `MiniWinrar info`, rồi thử sửa byte trường đó để chứng minh nó được dùng.

Bài học: không phải yêu cầu nào cũng cần viết code mới. Kiểm tra hiện trạng trước.

---

## 4. Chia bài toán lớn thành việc nhỏ

Đi từ ngoài vào trong:

```text
Đề bài → Đối tượng (cái gì cần có) → Hành động → Checklist → Checkpoint → Bằng chứng
```

- **Checklist** trả lời "đã làm chưa". **Checkpoint** trả lời "làm đúng chưa". Hai thứ khác nhau.
- Thứ tự làm theo **phụ thuộc**: đặc tả định dạng → sinh key → mã hóa → giải mã → kiểm tra toàn chuỗi.
- Đặc tả định dạng viết **trước** code, vì khi hai chương trình đọc ghi cùng một file, lệch một byte là hỏng.

Phản hồi R06 ("rối quá không có cái nhìn tổng quát") dạy một điều: đúng nội dung chưa đủ, người đọc cần **bản đồ trước, chi tiết sau**. `STEPS.md` vì thế có cây module, luồng dữ liệu, lộ trình, rồi mới tới từng hàm.

---

## 5. Các tình huống thật và cách suy luận

### 5.1. Vì sao mã hóa lai?

- Dữ liệu lớn: RSA chậm và mỗi lần chỉ mã hóa được rất ít byte.
- Máy mã hóa chỉ có Public Key: mã hóa đối xứng một mình thì máy đó giữ luôn khóa giải mã.
- Ghép lại: AES mã hóa dữ liệu bằng Session Key ngẫu nhiên; RSA chỉ mã hóa Session Key.

Cách nghĩ: lấy từng ràng buộc làm "bộ lọc" loại phương án, thay vì chọn theo thói quen.

### 5.2. Từ AES-GCM sang AES-CBC + HMAC

- Thiết kế đầu dùng AES-GCM, một lựa chọn tốt.
- R10 yêu cầu chạy trên .NET Framework. Ở đó không có sẵn `AesGcm`.
- Vẫn phải phát hiện file bị sửa, nên không thể bỏ xác thực. Chọn **AES-256-CBC + HMAC-SHA256, mã hóa trước rồi tính MAC**.
- Về sau C# bị bỏ, ràng buộc này mất, nhưng **không đổi lại**: đổi sẽ làm file cũ không mở được mà lợi ích nhỏ.

Bài học: một quyết định đúng gắn với ràng buộc tại thời điểm đó. Hãy ghi lý do, để sau này biết có nên xét lại.

### 5.3. "Tại sao chọn 3072 bit?"

Trả lời bằng tiêu chí đo được: RSA-3072 tương đương khoảng 128 bit an toàn, ngang cỡ với mức phổ biến của AES; 2048 thấp hơn; 4096 chậm hơn mà lợi thêm không nhiều. Chi tiết ở `docs/vi/DESIGN_RATIONALE.md`. Nếu không giải thích được một con số, nghĩa là mình chưa thật sự chọn nó.

### 5.4. mbedTLS rồi Windows CNG

- R02 muốn nhẹ hơn OpenSSL → mbedTLS.
- R23 hỏi "dùng winapi cho nhẹ được không?" → trả lời bằng cách kiểm tra từng thuật toán: CNG có RSA-OAEP, AES, HMAC, SHA-256, số ngẫu nhiên. Nén thì Windows không có raw DEFLATE dùng được ở đây → **giữ zlib**.
- Rủi ro: file và key cũ có còn dùng được? Điều kiện chấp nhận là Key ID tính ra giống nhau và file cũ giải mã đúng.

### 5.5. "Như lắp ráp lego"

Yêu cầu nói bằng hình ảnh. Việc đầu tiên là đổi nó thành tiêu chí kiểm được:

| Hình ảnh | Tiêu chí kỹ thuật |
| --- | --- |
| Viên gạch | Một thư mục trong `bricks/` hiện thực một interface |
| Chốt lắp | Interface trong `core/` |
| Thay gạch không đập nhà | Đổi thư viện chỉ sửa `app/main.cpp` và brick mới |
| Không dính nhau | `tools/check_dependencies.py` báo 0 vi phạm; `core/` build được không cần Windows SDK |

Có nhiều mức làm (tách file; interface + lắp ở `main`; plugin DLL). Đây là quyết định thuộc về bạn, nên đã hỏi, và bạn chọn "Interface + ghép ở main".

### 5.6. Thay cách báo lỗi

Chuỗi trao đổi R35 → R40 là ví dụ rõ nhất về hiểu yêu cầu:

1. "Status và Result khó hiểu quá": **vấn đề** là khó hiểu.
2. "Module khai báo lỗi, string mặc định + custom": **hình dạng giải pháp**.
3. "Phải đổi prototype API của project khác": **nỗi lo**. Cần trả lời đúng nỗi lo: API của Windows, CNG, zlib không đổi; chỉ hàm của `MiniWinrar` đổi, còn lỗi của thư viện ngoài được dịch ngay chỗ gọi.

Kết quả: hàm trả `ErrorCode`, kết quả qua tham số out, lời nhắn do `core/Error` giữ, giống `errno`/`GetLastError()`.

Cái giá phải nói thật: bỏ `[[nodiscard]]` (do C++14) nên compiler không còn nhắc khi quên kiểm mã lỗi. Đơn giản hơn nhưng cần kỷ luật hơn.

### 5.7. Hạ xuống C++14

Hai thay đổi lớn (cách báo lỗi và chuẩn ngôn ngữ) được tách thành **hai bước**, mỗi bước build và chạy kiểm tra riêng. Nếu làm gộp, khi hỏng sẽ không biết do bước nào.

---

## 6. Gỡ lỗi: ba lỗi thật

Cách làm chung: **đọc đúng thông báo → đặt giả thuyết → kiểm chứng giả thuyết → sửa nguyên nhân → chạy lại toàn bộ**.

| Lỗi | Triệu chứng | Suy luận | Nguyên nhân | Bài học |
| --- | --- | --- | --- | --- |
| ISS-01 | Link lỗi `LNK2019 mwr::EncryptFileW` | Mình đặt tên `EncryptFile`, sao linker tìm tên có `W`? Có thứ đổi tên trước khi biên dịch | Macro của `windows.h` | Tên "lạ" trong lỗi là manh mối |
| ISS-02 | `--overwrite` báo từ chối truy cập `readonly.txt` | Xóa thư mục cũ gặp file ReadOnly; nếu xóa dở thì mất dữ liệu | Xóa trực tiếp bản cũ | Đổi thứ tự: sao lưu → chuyển bản mới vào → xóa; lỗi thì hoàn tác |
| ISS-03 | File hợp lệ bị báo "Compressed data is truncated" | Chỉ xảy ra khi buffer output đầy vừa khít | zlib còn giữ dấu kết thúc bên trong, mà code ngừng gọi `inflate` vì hết input | Lỗi hay nằm ở **biên**: vừa đầy, rỗng, cái cuối cùng |

---

## 7. Những chỗ đã làm sai và bài học

| Chuyện gì | Vì sao sai | Nên làm |
| --- | --- | --- |
| `STEPS.md` đầu tiên là checklist dài, rối | Nghĩ về độ đầy đủ, quên người dùng nó | Hỏi: người đọc cần thấy gì đầu tiên? |
| Skill dùng chung mang tên và ví dụ của MiniWinrar | Không phân biệt "cho project này" và "dùng lâu dài" | Xác định phạm vi tái sử dụng trước |
| Commit có dòng đồng tác giả; sau đó bạn phải ra quy tắc không tự push | Việc ra ngoài máy bạn là việc khó rút lại | Hỏi trước khi làm điều hướng ra ngoài |
| Hiểu sai yêu cầu bỏ `Status`/`Result` (làm rồi quay lại, rồi lại giữ `Result`) | Viết code trước khi xác nhận mình hiểu gì | Tóm tắt lại bằng 3–4 gạch đầu dòng kèm ví dụ code, chờ "đúng" |
| Script đổi hàng loạt sang C++14 sửa nhầm cả kiểu trả về | Regex không hiểu cú pháp C++ | Sau khi sửa tự động phải xem diff và build |
| Sơ đồ UML chưa được dựng thử | Máy không có công cụ render | Nói rõ phần chưa kiểm chứng, đừng ghi "đã xong" trống không |

Mẫu câu xác nhận nên dùng khi yêu cầu còn mơ hồ:

> "Tôi hiểu bạn muốn: (1) ..., (2) ..., (3) **không** đổi .... Ví dụ code sau khi đổi trông như sau: ... Đúng không?"

---

## 8. Kiểm chứng: làm sao biết là đúng

"Chạy được một lần" chưa phải là đúng. Với project này có bốn lớp:

| Lớp | Câu hỏi | Cách thử |
| --- | --- | --- |
| Đường thành công | Mã hóa rồi giải mã có ra y hệt? | So nội dung, thời gian (mtime, atime); tên Unicode, file rỗng, file lớn, thư mục lồng nhau |
| Đường thất bại | File hỏng hoặc sai key có bị từ chối? | Sửa từng vùng byte, cắt cụt, nối thêm; kiểm mã thoát và thư mục đích phải trống |
| Tấn công | Đường dẫn độc hại có ghi ra ngoài? | Archive chứa `..`, đường dẫn tuyệt đối, `CON` |
| Không làm hỏng cái cũ | Đổi code xong file cũ còn mở được? | Giải mã file do bản trước tạo; chạy trên 4 bản build |

Hai thói quen quan trọng:

- Sau **mỗi** thay đổi lớn, chạy lại **cùng một bộ kiểm tra**. Con số như 57/57 × 4 chỉ có nghĩa vì bộ kiểm tra giữ ổn định.
- Thử cả chính công cụ kiểm tra: cố tình cài 3 `#include` sai để chắc công cụ kiểm phụ thuộc bắt được cả 3.

---

## 9. Khung câu hỏi để tự luyện

Chép khung này ra mỗi khi nhận một yêu cầu mới:

```text
YÊU CẦU (chép nguyên văn):

1. Mục đích thật:
2. Điều đã nói rõ:
3. Điều ngầm hiểu:
4. Điều chưa rõ → giả định (nếu sai thì sửa gì):
5. Yêu cầu cũ nào bị thay thế:
6. Hiện trạng (đã đọc file / chạy lệnh nào):
7. Phương án A / B / không làm — được gì, mất gì:
8. Chọn gì, vì sao:
9. Các bước nhỏ, mỗi bước kiểm bằng gì:
10. Việc nào khó rút lại (xóa, push, đổi định dạng) → hỏi trước:
11. Kết quả: đã xác minh / chưa xác minh / còn rủi ro:
```

Bài tập, dùng chính project này:

1. **Thêm mật khẩu bảo vệ Private Key** (UR-03 vẫn để ngỏ). Viết mục 1–7: brick nào đổi, interface có đổi không, keystore cũ ra sao?
2. **Thêm AES-GCM làm `SymAlgo` thứ hai.** Chứng minh file cũ vẫn mở được. Tầng `core/` có phải sửa không?
3. **Bạn của bạn nói "chương trình chậm quá".** Viết 5 câu hỏi cần hỏi trước khi sửa bất kỳ dòng code nào.
4. Đọc lại R35 → R40, che phần 5.6, tự viết câu xác nhận bạn sẽ gửi sau R36.

---

## Đọc thêm trong project

| Muốn xem | File |
| --- | --- |
| Phân tích task đầy đủ, giả định, rủi ro, lịch sử thay đổi | `TASK_ANALYSIS.md` |
| Vì sao chọn từng thuật toán | `docs/vi/DESIGN_RATIONALE.md` |
| Định dạng file từng byte | `docs/vi/FORMAT_SPEC.md` |
| Sơ đồ code | `docs/vi/UML.md` |
| Kế hoạch theo module / hàm | `STEPS.md` |
| Bằng chứng kiểm chứng | `docs/vi/VERIFICATION_LOG.md` |
| Thuật ngữ | `docs/vi/GLOSSARY.md` |
