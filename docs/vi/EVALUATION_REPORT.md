# MiniWinrar (`MiniWinrar`) — Báo cáo đánh giá công cụ nén và mã hóa

[English](../en/EVALUATION_REPORT.md) · Tiếng Việt · [Mục lục tài liệu](../README.md)

- **Ngày đánh giá:** 2026-12-08
- **Phiên bản:** commit `82f2c8c`, build lại từ source cùng ngày, cả 4 cấu hình (x64/x86 × Release/Debug), `/W4`: 0 warning, 0 error.
- **Máy chạy:** một máy tính để bàn chạy Windows (x64), Python 3.
- **Công cụ:** `tools/test_mwr.py` (test tự động), `tools/mwrref.py` (hiện thực tham chiếu định dạng `.mwr` bằng Python, viết độc lập từ `docs/vi/FORMAT_SPEC.md`).
- **Ghi chú (2026-12-08):** hai script trên đã được gỡ khỏi dự án theo yêu cầu. Báo cáo này giữ nguyên làm kết quả của lần đánh giá đó; các lệnh ở §6 không còn chạy được.
- **Cập nhật sau báo cáo (2026-12-08):** theo yêu cầu, metadata không còn lưu `birthtime` và `Attributes` (EntryVersion 2; file cũ vẫn mở được). Các mục dưới đây nói "thuộc tính, birthtime khớp" là kết quả của phiên bản được đánh giá. Kết quả sau thay đổi: [VERIFICATION_LOG.md §19](VERIFICATION_LOG.md#19-bỏ-birthtime-và-attributes-khỏi-metadata-entryversion-2-2026-12-08).
- Thuật ngữ mới (fuzzing, reference implementation, throughput…) có trong [GLOSSARY.md §9](GLOSSARY.md#9-kiểm-thử-tự-động-và-đánh-giá-testing-and-evaluation).

## 1. Tóm tắt

| | Kết quả |
| --- | --- |
| Tổng số kiểm tra | **729** (178 × 4 bản build + 17 kiểm tra chung) |
| PASS | **709** |
| WARN (chạy được nhưng có rủi ro hoặc giới hạn) | **16** = 4 vấn đề × 4 bản build |
| FAIL | **4** = **1 lỗi** × 4 bản build |
| Thời gian chạy | 150 giây (gồm benchmark) |

**Kết luận:** phần lõi của `MiniWinrar` rất chắc chắn, gồm mật mã, định dạng, chống sửa file và chống archive độc hại. Bộ test ném vào hơn 100 kiểu đầu vào hỏng hoặc độc hại, và không trường hợp nào làm tool crash, treo, ghi file ra ngoài thư mục đích hay để lại rác.

Điểm yếu nằm ở **thao tác với file đích khi mã hóa**. Có **1 lỗi mức Cao**: `encrypt --out` trỏ đúng vào file đầu vào sẽ xóa mất dữ liệu gốc. Ngoài ra còn 3 vấn đề nhỏ hơn cùng nhóm. Cả 4 đều dễ sửa và không cần đổi định dạng file.

### Bảng điểm theo tiêu chí

Mức đánh giá dưới đây là nhận định của người đánh giá, dựa trên số liệu ở các mục sau.

| Tiêu chí | Mức | Căn cứ chính |
| --- | :---: | --- |
| Thuật toán và tham số mật mã | ✅ Tốt | AES-256-CBC + HMAC-SHA256 (Encrypt-then-MAC), RSA-3072 OAEP-SHA256, khóa phiên mới cho mỗi file (§3.1) |
| Toàn vẹn và chống sửa file | ✅ Rất tốt | 31/31 kiểu sửa bị từ chối, 240/240 ca fuzz bị từ chối sạch (§3.2) |
| An toàn khi giải nén (path traversal) | ✅ Rất tốt | 36/36 archive độc hại bị chặn, 0 file thoát ra ngoài (§3.3) |
| Đúng đắn round-trip và metadata | ✅ Rất tốt | 13/13 bộ dữ liệu giống hệt từng byte; thuộc tính, mtime, birthtime, atime khớp đến ms (§3.4) |
| Tuân thủ đặc tả, tương thích | ✅ Rất tốt | Hiện thực Python độc lập đọc/ghi được file của `MiniWinrar` theo cả hai chiều; 16/16 tổ hợp chéo giữa các bản build (§3.5) |
| Tỷ lệ nén | 🟡 Trung bình | Bằng zlib mức 6 / ZIP; kém bzip2 30% và LZMA 24% trên text (§3.6) |
| Tốc độ | 🟡 Khá | Nén 47 MB/s (một luồng), giải nén 390–700 MB/s; nhiều file nhỏ giải nén chậm (14 MB/s) (§3.6) |
| Bộ nhớ | ✅ Rất tốt | RAM đỉnh khoảng 8 MB, không đổi từ file 16 MB đến 256 MB (§3.6) |
| Xử lý lỗi và mã thoát | ✅ Tốt | Lỗi đúng nhóm, có thông báo rõ, không để lại file dở dang (§3.7) |
| An toàn thao tác với file đích | 🔴 Cần sửa | F-01 (Cao), F-02, F-05, F-06 (§4) |
| Bảo vệ khóa bí mật | 🟠 Hạn chế | Private Key lưu không mã hóa (F-03) |

## 2. Phương pháp

### 2.1. Cách test

`python tools/test_mwr.py` chạy **chính các file `MiniWinrar.exe` đã build**, không cần sửa code của tool. Mỗi bản build có một thư mục làm việc và keystore riêng dưới `verify/auto/` (nằm trong `.gitignore`), truyền vào bằng `--keystore` / `MWR_KEYSTORE`. Script kiểm tra rằng keystore thật của người dùng (`%APPDATA%\MiniWinrar`) không bị đụng tới, và kiểm này đạt.

| Nhóm | Nội dung | Số kiểm tra mỗi build |
| --- | --- | ---: |
| `CLI` | help, version, lỗi cú pháp → exit 1 | 9 |
| `KEY` | keygen, list, export, import, delete; Key ID tính lại bằng Python | 17 |
| `RT` | Round-trip 13 bộ dữ liệu (+ đường dẫn dài); mã hóa bằng keystore **chỉ có Public Key**; atime; `info` | 40 |
| `FMT` | Header, bố cục chunk, kích thước chính xác, IV, khóa phiên, tương thích với hiện thực Python | 22 |
| `TAMPER` | 31 kiểu sửa file và 3 kiểu sai khóa | 34 |
| `PATH` | 40 archive **được mã hóa hợp lệ** bằng Public Key thật: 36 độc hại hoặc sai cấu trúc, 3 đối chứng, 1 tùy hành vi; cộng 1 kiểm tra không có file thoát ra ngoài | 41 |
| `FUZZ` | 60 đột biến ngẫu nhiên (seed 1772) | 1 |
| `IO` | Ghi đè, thư mục đích mặc định, file bị khóa, junction, tên trùng | 14 |

Thêm 16 tổ hợp giải mã chéo giữa các bản build (`XBUILD`) và 1 kiểm tra cách ly keystore.

### 2.2. Vì sao cần hiện thực tham chiếu

Nếu chỉ dùng `MiniWinrar` để kiểm `MiniWinrar`, một lỗi có mặt ở cả hai chiều (ghi sai và đọc sai cùng một kiểu) sẽ không bao giờ lộ ra. `tools/mwrref.py` được viết lại từ đặc tả bằng Python thuần: AES-256 tự viết, đã kiểm bằng test vector FIPS-197; RSA-OAEP bằng `pow()`; HMAC và DEFLATE dùng thư viện chuẩn. Nó dùng vào hai việc:

1. Đọc archive do `MiniWinrar` tạo, và để `MiniWinrar` đọc archive do nó tạo. Đạt theo cả hai chiều, kể cả với ChunkSize 16 byte, 1 KiB, 4 KiB. Điều này chứng minh **định dạng trên đĩa đúng với đặc tả**, không chỉ "tự khớp với chính nó".
2. Tạo các archive độc hại mà `MiniWinrar` không bao giờ tự sinh ra, ví dụ entry `root/../evil.txt` được mã hóa và ký MAC hợp lệ. Như vậy chỉ phần kiểm tra đường dẫn của `MiniWinrar` mới có thể chặn chúng; tầng xác thực không chặn hộ.

### 2.3. Dữ liệu test

| Bộ dữ liệu | Mục đích |
| --- | --- |
| `empty.txt` (0 byte), `hello.txt` | Trường hợp biên, đường đi cơ bản |
| `tài liệu 中文 😀 𝄞.txt` | Unicode, ký tự ngoài BMP (cặp surrogate UTF-16) |
| `random.bin` 3,5 MB | Không nén được, 4 chunk |
| `server.log` 6 MB | Nén tốt |
| `Dự án mẫu/` | 168 entry: thư mục lồng sâu, thư mục rỗng, 150 file nhỏ; file Hidden/ReadOnly/System; mtime và birthtime cũ đặt có chủ đích |
| `edge1/2/3.bin` (`--compression none`) | Luồng dữ liệu dài đúng 1 MiB, 2 MiB, 1 MiB + 1 byte: kiểm ranh giới chunk |
| `withlink/` | Junction trỏ về chính nó (vòng lặp) và trỏ ra ngoài (rò rỉ dữ liệu) |
| `longpath/` | Đường dẫn dài hơn 260 ký tự |

## 3. Kết quả chi tiết

Mọi số liệu dưới đây là kết quả của lần chạy ngày 2026-12-08. Bốn bản build cho kết quả giống hệt nhau, trừ khi ghi khác.

### 3.1. Mật mã

| Kiểm tra | Kết quả |
| --- | --- |
| Key ID = 16 byte đầu SHA-256(DER SPKI), tính lại độc lập bằng Python | ✅ khớp |
| RSA modulus 3072 bit, e = 65537; Private Key khớp Public Key | ✅ |
| Mã hóa 2 lần cùng một file → EncSessionKey khác nhau, toàn bộ nội dung khác nhau | ✅ |
| Mỗi chunk có IV riêng (kiểm trên mọi archive mẫu) | ✅ |
| Chỉ cần Public Key để mã hóa (keystore chỉ có Public Key) | ✅ |
| Kiểm MAC trước khi giải mã, so sánh constant-time | ✅ theo code review (`CngAesCbcHmac.cpp:130-142`, `Bytes.cpp:17`) |

Độ an toàn tổng thể khoảng 128 bit, bị giới hạn bởi RSA-3072. AES-256 và HMAC-SHA256 đều mạnh hơn mức này.

### 3.2. Toàn vẹn: file bị sửa và sai khóa (`TAMPER`, `FUZZ`)

Các vị trí sửa được tính từ bố cục thật của archive `random.bin` (4 chunk). Mọi trường hợp đều bị từ chối, và thư mục đích **trống hoàn toàn** sau đó (không có file, không còn thư mục staging).

| Nhóm sửa đổi | Ví dụ | Mã thoát |
| --- | --- | :---: |
| Cấu trúc Header | Signature, version, HeaderSize, ID thuật toán lạ, ArchiveType, ChunkSize, EncSessionKeyLen | 2 |
| Nội dung Header (được MAC bảo vệ) | OriginalSize, EntryCount | 4 |
| Khóa | Đổi Key ID → 3; sửa EncSessionKey → 4 | 3 / 4 |
| Chunk | IV, ciphertext đầu/giữa, MAC chunk 0, MAC chunk cuối, ciphertext chunk 1 | 4 |
| Thứ tự chunk | Bỏ chunk cuối, bỏ chunk giữa, đổi chỗ chunk 0 ↔ 1, nhân đôi chunk 0, chép thêm chunk cuối | 4 |
| Độ dài | Cắt 1 / 100 byte → 2; thêm 1 byte → 4; chỉ còn Header, file rỗng, file text → 2 | 2 / 4 |
| Sai khóa | Keystore chỉ có Public Key, cặp khóa khác → 3; Private Key bị tráo → 2 (`Private key in key store does not match key ID`) | 2 / 3 |

**Fuzzing:** 60 đột biến ngẫu nhiên mỗi build (lật bit, ghi đè byte, cắt, chèn, xóa đoạn) trên một archive nhỏ. Kết quả: **240/240 bị từ chối sạch**. Phân bố mã thoát giống hệt nhau trên 4 bản build: `{2: 14, 3: 3, 4: 43}`. Không crash, không treo; ca chậm nhất mất 0,04 giây.

### 3.3. Archive độc hại (`PATH`)

36/36 archive độc hại bị từ chối và **không có file nào được ghi ra ngoài thư mục đích**. Ba archive đối chứng hợp lệ được giải nén đúng. Một ca được xếp "tùy hành vi" (xem bên dưới) và được xử lý an toàn.

| Loại tấn công | Ca thử |
| --- | --- |
| Path traversal | `root/../evil.txt`, `root/a/../../evil.txt`, `..`, `root/./evil.txt` |
| Đường dẫn tuyệt đối | `C:/evil.txt`, `/evil.txt`, `//server/share/evil.txt`, `root\..\evil.txt` |
| Tên đặc biệt của Windows | `CON.txt`, `nul`, `COM1`, `evil.` (dấu chấm cuối), `evil ` (dấu cách cuối), `a.txt:evil` (ADS), `a?.txt`, ký tự điều khiển, UTF-8 sai |
| Cấu trúc cây | Đi ra ngoài thư mục gốc, entry trùng tên, trùng tên khác hoa/thường (`A.txt` và `a.txt`), file rồi lại dùng làm thư mục, archive một file chứa thư mục |
| Nói dối về kích thước | EntryCount thừa/thiếu/bằng 0, dữ liệu thừa sau entry cuối, OriginalSize sai, DataSize = 10¹² byte, EntryLen ≈ 4 GB, PathLen tràn |
| Tham số lạ | ChunkSize 1000 (không chia hết cho 16) bị từ chối; ChunkSize 16 hợp lệ được giải nén đúng |

Hai ca đáng chú ý:

- **DataSize = 10¹² byte** bị từ chối ngay, nhờ `DataSize` được chặn bởi `OriginalSize` trước khi ghi (`Decryptor.cpp:446`). Ca **EntryLen ≈ 4 GB** bị từ chối nhờ `kMaxEntryLen`. Không có cấp phát bộ nhớ khổng lồ.
- Entry con xuất hiện trước thư mục cha (`root/sub/x.txt` khi chưa có `root/sub`) được giải nén an toàn, thư mục cha được tạo tự động. Đây là hành vi chấp nhận được, nhưng đặc tả chưa nói rõ.

### 3.4. Đúng đắn round-trip (`RT`)

| Bộ dữ liệu | Kết quả |
| --- | --- |
| empty, hello, Unicode, random 3,5 MB, log 6 MB, cây 168 entry, mini, cây và random ở chế độ `--compression none`, edge1/2/3 | ✅ 13/13 giống hệt: SHA-256 nội dung, thuộc tính ReadOnly/Hidden/System/Archive, mtime và birthtime đến ms, cho **mọi** file và thư mục |
| atime | ✅ Khớp đúng giá trị lưu trong archive (đọc trước khi có bất kỳ thao tác đọc nội dung nào) |
| Junction | ✅ Không đi theo junction: không lặp vô hạn, không đưa `secret.txt` ở ngoài vào archive (EntryCount = 3) |
| Đường dẫn dài hơn 260 ký tự | ⚠️ Không hỗ trợ: `Cannot open ...`, exit 3, thất bại sạch, không để lại file. Xem F-04 |

### 3.5. Tuân thủ đặc tả và tương thích (`FMT`, `XBUILD`)

| Kiểm tra | Kết quả |
| --- | --- |
| Header của 4 archive mẫu: version 2, HeaderSize 434, byte 12..15, OriginalSize, KeyID, ChunkSize, EntryCount, EncSessionKeyLen 384 | ✅ đúng §3 của đặc tả |
| Mọi chunk không phải chunk cuối dài đúng 1 048 644 byte (4 + 16 + 1 048 592 + 32); chunk cuối kết thúc đúng tại EOF; số chunk bằng số `MiniWinrar` báo | ✅ |
| Kích thước chính xác ở ranh giới chunk: 1 049 078 / 2 097 722 / 1 049 146 byte | ✅ đúng từng byte so với công thức |
| Python đọc archive của `MiniWinrar` (mini, hello, empty) | ✅ |
| `MiniWinrar` đọc archive của Python (DEFLATE chunk 4 KiB, store chunk 1 KiB, DEFLATE chunk 1 MiB), kể cả thuộc tính và thời gian | ✅ |
| Giải mã chéo 4 × 4 bản build (x64 ↔ x86, Debug ↔ Release) | ✅ 16/16 |

### 3.6. Hiệu năng (`BENCH`, x64 Release, trung vị của 3 lần)

**Tỷ lệ nén và tốc độ** (dữ liệu 64 MB; ratio càng nhỏ càng tốt):

| Dữ liệu | Công cụ | Ratio | Nén MB/s | Giải nén MB/s | RAM đỉnh enc / dec |
| --- | --- | ---: | ---: | ---: | ---: |
| Log text | **MiniWinrar** | **0,2429** | **47,3** | **387** | **8,1 / 7,8 MB** |
| Log text | ZIP (`tar.exe`, Deflate) | 0,2428 | 47,1 | — | — |
| Log text | zlib mức 6 / mức 9 | 0,2495 / 0,2362 | 74,2 / 45,7 | — | — |
| Log text | bzip2 -9 | 0,1696 | 19,1 | — | — |
| Log text | LZMA preset 6 | 0,1851 | 1,7 | — | — |
| Ngẫu nhiên | **MiniWinrar** | **1,0004** | **47,8** | **694** | **8,2 / 7,8 MB** |
| Ngẫu nhiên | **MiniWinrar `--compression none`** | **1,0001** | **514** | **700** | **7,8 / 7,8 MB** |
| 2000 file nhỏ (7,8 MB) | **MiniWinrar** | **0,2421** | **28,1** | **13,8** | **9,0 / 8,5 MB** |
| 2000 file nhỏ (7,8 MB) | ZIP (`tar.exe`) | 0,3377 | 24,5 | — | — |

Cột "giải nén MB/s" của `MiniWinrar` bao gồm cả giải mã, kiểm MAC, ghi file và đặt metadata. Các công cụ khác chỉ được đo phần nén, và không có mã hóa. Máy không cài 7-Zip nên phần so sánh với 7-Zip được bỏ qua; script tự dùng 7-Zip nếu tìm thấy.

**Nhận xét:**

- **Tỷ lệ nén ngang ZIP/Deflate**, đúng như thuật toán đã chọn. Trên text, kém bzip2 khoảng 30% và LZMA khoảng 24%, nhưng nhanh hơn LZMA khoảng 28 lần.
- **Với nhiều file nhỏ, `MiniWinrar` nén tốt hơn ZIP 28%**: 0,24 so với 0,34. Lý do là `MiniWinrar` nén "solid", tức gom mọi file thành một luồng DEFLATE, nên các file giống nhau dùng chung từ điển.
- **Phần mật mã không phải nút thắt.** Chế độ store đạt 514 MB/s, nên khoảng 47 MB/s khi nén hoàn toàn do DEFLATE chạy trên một luồng. Với dữ liệu ngẫu nhiên, tool vẫn chạy DEFLATE và chậm hơn 10 lần so với store mà không được lợi gì.
- **Giải nén nhiều file nhỏ chậm (13,8 MB/s).** Mỗi file tốn chi phí tạo file, đặt thời gian và thuộc tính, rồi move từ staging. Chậm hơn cả lúc nén.
- **Bộ nhớ không tăng theo kích thước file:**

| Đầu vào ngẫu nhiên | RAM đỉnh mã hóa | RAM đỉnh giải mã | Mã hóa | Giải mã |
| ---: | ---: | ---: | ---: | ---: |
| 16 MB | 8,2 MB | 7,8 MB | 0,34 s | 0,03 s |
| 256 MB | 8,2 MB | 7,8 MB | 4,97 s | 0,27 s |

- **Chi phí cố định:** file 0, 1 hay 100 byte đều thành archive 534 byte (Header 434 + 1 chunk). Với file lớn, mỗi MiB thêm 68 byte (0,0065%).

### 3.7. Xử lý lỗi và thao tác file (`CLI`, `KEY`, `IO`)

| Kiểm tra | Kết quả |
| --- | --- |
| Lệnh lạ, tùy chọn lạ, thiếu tham số, Key ID sai dạng, `--compression zip` | ✅ exit 1, có thông báo |
| Import trùng → 5; import Private Key → 2; import file rác → bị từ chối; xóa khóa không tồn tại → 3 | ✅ |
| `keys delete` không có `--yes`, trả lời `n` → giữ khóa; có `--yes` → xóa | ✅ |
| `--keystore` được ưu tiên hơn `MWR_KEYSTORE` | ✅ |
| Giải mã khi đích đã tồn tại mà không có `--overwrite` → exit 5, giữ nguyên file cũ | ✅ |
| `--overwrite` trên file ReadOnly; trên thư mục có file thừa → kết quả đúng bằng nội dung archive | ✅ |
| `--out` tới thư mục chưa có → tự tạo, kết quả đúng | ✅ |
| Mã hóa file không tồn tại → 3; file đang bị tiến trình khác khóa → lỗi; thư mục đích không tồn tại → lỗi. Cả ba không để lại `.mwr` hay `.tmp` | ✅ |
| `encrypt X --out X` | ❌ **F-01** |
| `encrypt` lên file `.mwr` đã có | ⚠️ F-02 |
| File `<out>.tmp` có sẵn của người dùng | ⚠️ F-05 |
| `--out` nằm trong chính thư mục đang mã hóa | ⚠️ F-06 |

## 4. Danh sách phát hiện

| ID | Mức | Phát hiện | Đề xuất sửa |
| --- | :---: | --- | --- |
| **F-01** | 🔴 Cao | `MiniWinrar encrypt a.txt --out a.txt` báo thành công (exit 0) và **thay file gốc bằng archive**. Nếu mã hóa cho Public Key của người khác, người dùng không thể lấy lại dữ liệu của mình. | Trong `EncryptToMwr`, so đường dẫn đầy đủ (hoặc File ID qua `GetFileInformationByHandle`) của đầu ra với đầu vào; với thư mục thì từ chối khi đầu ra nằm trong cây đầu vào. Trả exit 1. |
| **F-02** | 🟠 Trung bình | `encrypt` ghi đè file `.mwr` đã có mà không hỏi, trong khi `decrypt` lại yêu cầu `--overwrite`. Hai lệnh không nhất quán, và dễ mất một archive cũ. | Thêm `--overwrite` cho `encrypt`; mặc định trả exit 5 như `decrypt`. |
| **F-03** | 🟠 Trung bình | `private.pem` là PKCS#8 **không mã hóa**. Ai đọc được thư mục keystore (bản sao lưu, máy bị nhiễm mã độc, đồng bộ cloud) là giải mã được mọi archive. README đã ghi giới hạn này. | Bọc Private Key bằng DPAPI (`CryptProtectData`, gắn với tài khoản Windows), hoặc dùng PKCS#8 có mật khẩu (PBKDF2 + AES). |
| **F-04** | 🟡 Thấp | Không hỗ trợ đường dẫn dài hơn 260 ký tự (`Cannot open`, exit 3). Thất bại sạch, không mất dữ liệu. | Thêm tiền tố `\\?\` cho đường dẫn tuyệt đối trong `Win32FileSystem`, hoặc khai báo `longPathAware` trong manifest. |
| **F-05** | 🟡 Thấp | File tạm có tên cố định `<out>.tmp`. Nếu người dùng có sẵn file trùng tên, file đó bị ghi đè rồi biến mất. | Đặt tên tạm ngẫu nhiên (ví dụ `<out>.<8 hex>.tmp`) và tạo bằng `CREATE_NEW`. |
| **F-06** | 🟡 Thấp | `--out` trỏ vào chính thư mục đang mã hóa: lần đầu đúng, nhưng các lần sau gói luôn archive cũ vào, làm archive phình dần. | Bỏ qua đường dẫn đầu ra khi duyệt cây, hoặc từ chối như F-01. |
| F-07 | ℹ️ Thiết kế | Không có chữ ký người gửi. Ai có Public Key cũng tạo được archive hợp lệ; người nhận biết file **không bị sửa**, nhưng không biết **ai** tạo ra nó. Header không mã hóa nên lộ kích thước tổng, số entry và Key ID người nhận. | Nếu cần xác thực người gửi, thêm chữ ký (ví dụ RSA-PSS hoặc ECDSA) trên Header + MAC chunk cuối, ở FormatVersion mới. Ghi rõ trong tài liệu những gì Header làm lộ. |
| F-08 | ℹ️ Hiệu năng | DEFLATE một luồng (~47 MB/s) là nút thắt; dữ liệu không nén được vẫn bị nén; giải nén nhiều file nhỏ chậm. | Tự chuyển sang store khi một chunk nén không giảm kích thước (cần thiết kế định dạng); nén song song theo khối; gom thao tác metadata khi giải nén. |
| F-09 | ℹ️ Tài liệu | Đặc tả chưa nói bên đọc có chấp nhận entry con đứng trước thư mục cha không (hiện tại: có, và tự tạo cha). | Ghi rõ vào `FORMAT_SPEC.md` §5. |

## 5. Giới hạn của lần đánh giá này

- Chỉ chạy trên **một máy**. Số đo tốc độ chỉ có ý nghĩa tương đối; mỗi số là trung vị của 3 lần.
- Không có 7-Zip trên máy nên chưa so với 7z/AES. Mốc so sánh là zlib, bzip2, LZMA của Python và ZIP của `tar.exe`, và các công cụ này **không mã hóa**.
- Fuzzing là đột biến ngẫu nhiên (60 ca mỗi build), không dựa trên độ phủ code như libFuzzer. Nó chỉ bổ sung cho các ca sửa có chủ đích, không thay thế chúng.
- Thư viện mật mã (Windows CNG) được dùng như hộp đen. Phép so sánh constant-time và thứ tự "kiểm MAC trước khi giải mã" được xác nhận qua **code review**, không đo bằng phân tích thời gian.
- Chưa thử các tình huống: hết dung lượng đĩa giữa chừng, không có quyền ghi (ACL), file đang bị sửa trong lúc mã hóa, mất điện.
- `ctime` (ChangeTime) do Windows quản lý nên không thể khôi phục; tool chỉ lưu và hiển thị giá trị này.

## 6. Cách chạy lại

> Không còn áp dụng: `tools/test_mwr.py` và `tools/mwrref.py` đã được gỡ khỏi dự án. Phần dưới đây giữ lại làm lịch sử.

```powershell
# Build 4 cấu hình (xem README), rồi:
python tools/test_mwr.py                    # mọi bản build tìm thấy, fuzz 60, benchmark 64 MB × 3
python tools/test_mwr.py --quick            # fuzz 20, benchmark 16 MB × 1
python tools/test_mwr.py --build x64-Release=x64\Release\MiniWinrar.exe --no-bench --fuzz 500
```

Kết quả nằm ở `verify/auto/results.md` (bảng chi tiết từng kiểm tra, kèm thông báo lỗi thật của `MiniWinrar` cho mọi ca TAMPER/PATH) và `verify/auto/results.json`. Exit code của script là 0 khi không có FAIL. Sau khi sửa F-01, chạy lại để thấy kiểm tra `IO out-equals-input` chuyển sang PASS.

> `verify/auto/` chứa Private Key thử nghiệm. Thư mục này nằm trong `.gitignore`; xóa nó khi không cần nữa.
