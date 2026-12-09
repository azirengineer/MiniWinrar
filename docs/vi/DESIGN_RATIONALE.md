# MiniWinrar — Lý do chọn thuật toán và tham số

[English](../en/DESIGN_RATIONALE.md) · Tiếng Việt · [Mục lục tài liệu](../README.md)

Tài liệu này giải thích **vì sao** chọn từng thuật toán và tham số. Đặc tả kỹ thuật đến từng byte nằm ở [FORMAT_SPEC.md](FORMAT_SPEC.md).

## Mục lục

1. [Ràng buộc thiết kế](#1-ràng-buộc-thiết-kế)
2. [Tổng quan lựa chọn](#2-tổng-quan-lựa-chọn)
3. [Mã hóa lai (hybrid encryption)](#3-mã-hóa-lai-hybrid-encryption)
4. [RSA-3072](#4-rsa-3072)
5. [OAEP với SHA-256](#5-oaep-với-sha-256)
6. [AES-256-CBC + HMAC-SHA256 thay vì AES-GCM](#6-aes-256-cbc--hmac-sha256-thay-vì-aes-gcm)
7. [Session Key 64 byte và IV ngẫu nhiên mỗi chunk](#7-session-key-64-byte-và-iv-ngẫu-nhiên-mỗi-chunk)
8. [Chia chunk 1 MiB và cờ chunk cuối](#8-chia-chunk-1-mib-và-cờ-chunk-cuối)
9. [Nén raw DEFLATE, nén trước rồi mới mã hóa](#9-nén-raw-deflate-nén-trước-rồi-mới-mã-hóa)
10. [Key ID = SHA-256 của Public Key](#10-key-id--sha-256-của-public-key)
11. [Bộ sinh số ngẫu nhiên](#11-bộ-sinh-số-ngẫu-nhiên)
12. [Định dạng key, byte order, thời gian](#12-định-dạng-key-byte-order-thời-gian)
13. [Windows CNG thay cho thư viện mã hóa ngoài](#13-windows-cng-thay-cho-thư-viện-mã-hóa-ngoài)
14. [Mức an toàn tổng thể và giới hạn](#14-mức-an-toàn-tổng-thể-và-giới-hạn)
15. [Lịch sử thay đổi thiết kế](#15-lịch-sử-thay-đổi-thiết-kế)

## 1. Ràng buộc thiết kế

| Ràng buộc | Nguồn | Ảnh hưởng tới lựa chọn |
| --- | --- | --- |
| Nén, giải nén, mã hóa, giải mã trong một công cụ C/C++ | Đề bài | Một chương trình `MiniWinrar`; mật mã dùng Windows CNG, nén dùng zlib |
| Mã hóa chỉ cần Public Key; mỗi file một Session Key, được mã hóa và lưu trong Header | Đề bài | Bắt buộc dùng mã hóa lai (bất đối xứng + đối xứng) |
| Thuật toán đối xứng "bảo mật cao", tự chọn | Đề bài | Chọn AES-256 có xác thực |
| File và key đã tạo phải tiếp tục dùng được | Tương thích ngược | Giữ nguyên định dạng FormatVersion 2 (mục 6, 15) |
| Nén được cả thư mục, file lớn | Yêu cầu của người dùng | Xử lý streaming theo chunk, nén "solid" |

## 2. Tổng quan lựa chọn

| Thành phần | Lựa chọn | Lý do chính (chi tiết ở các mục bên dưới) |
| --- | --- | --- |
| Bọc Session Key | RSA-3072, OAEP-SHA256 | Đạt khoảng 128 bit an toàn, đủ dùng sau năm 2030; OAEP là chuẩn hiện hành |
| Mã hóa nội dung | AES-256-CBC + HMAC-SHA256 (Encrypt-then-MAC) | Có xác thực; giữ nguyên để file đã tạo vẫn mở được |
| Session Key | 64 byte ngẫu nhiên (32 cho AES, 32 cho HMAC), mới cho mỗi file | Khóa mã hóa và khóa MAC độc lập nhau |
| IV | 16 byte ngẫu nhiên cho mỗi chunk | CBC yêu cầu IV không đoán trước được |
| Chunk | 1 MiB | Bộ nhớ dùng cố định, phát hiện lỗi sớm |
| Nén | raw DEFLATE, nén trước khi mã hóa | zlib nén và giải nén được; dữ liệu đã mã hóa thì không nén được nữa |
| Key ID | 16 byte đầu của SHA-256(DER SPKI) | Ai có Public Key cũng tự tính ra cùng giá trị, không cần đăng ký |
| Số ngẫu nhiên | `BCryptGenRandom` (CSPRNG của hệ điều hành) | CSPRNG chuẩn NIST SP 800-90A |

## 3. Mã hóa lai (hybrid encryption)

Không dùng RSA để mã hóa thẳng nội dung file, vì:

- **RSA chỉ mã hóa được dữ liệu rất nhỏ.** Với khóa 3072 bit và OAEP-SHA256, tối đa là 318 byte.
- **RSA chậm hơn AES hàng nghìn lần.**

Vì vậy cách làm là:

1. Sinh một **Session Key** ngẫu nhiên.
2. Mã hóa nội dung bằng AES với Session Key.
3. Mã hóa riêng Session Key bằng RSA.

Mỗi file chỉ cần đúng một phép RSA, nên tốc độ gần như chỉ phụ thuộc AES. Đây cũng chính là mô hình mà đề bài mô tả.

## 4. RSA-3072

| Độ dài khóa RSA | Độ an toàn tương đương | Theo NIST SP 800-57 Part 1 |
| --- | --- | --- |
| 2048 bit | ~112 bit | Chỉ được chấp nhận tới hết năm 2030 |
| **3072 bit** | **~128 bit** | **Dùng được sau năm 2030** |
| 4096 bit | ~140 bit | Không có mức riêng trong bảng của NIST |
| 7680 bit | ~192 bit | — |
| 15360 bit | ~256 bit | Không thực tế |

Lý do chọn 3072 bit:

- **Đủ dùng lâu dài.** File mã hóa có thể được lưu trữ nhiều năm; dùng 2048 bit là đã sát giới hạn năm 2030.
- **Phần yếu nhất quyết định độ an toàn chung.** AES-256 mạnh khoảng 256 bit, nhưng kẻ tấn công chỉ cần phá RSA là lấy được Session Key. Muốn RSA ngang AES-256 thì cần khóa 15360 bit, quá lớn và quá chậm. Mức 128 bit hiện được coi là đủ cho hầu hết ứng dụng.
- **4096 bit không đáng đổi.** Chỉ tăng từ khoảng 128 lên khoảng 140 bit, trong khi sinh khóa và giải mã RSA chậm hơn rõ rệt (giải mã khoảng 2 lần).
- **Tương thích.** Windows CNG sinh và dùng khóa 3072 bit trực tiếp (`BCryptGenerateKeyPair`).

Định dạng file **không gắn cứng** độ dài khóa: độ dài được ghi trong trường `EncSessionKeyLen` của Header. `MiniWinrar` chấp nhận Public Key từ 2048 bit trở lên, và có thể chuyển lên 4096 bit bằng cách đổi `CngRsaKeyFactory::kDefaultBits` (`bricks/cng/CngRsa.h`) mà không phải sửa định dạng.

## 5. OAEP với SHA-256

| Padding | Lý do loại / chọn |
| --- | --- |
| PKCS#1 v1.5 | **Loại.** Dễ bị tấn công padding oracle (Bleichenbacher, 1998) |
| OAEP-SHA1 | Vẫn an toàn khi dùng trong OAEP, nhưng SHA-1 đã lỗi thời |
| **OAEP-SHA256 (MGF1-SHA256)** | **Chọn.** Là chuẩn hiện hành (PKCS#1 v2.2, RFC 8017) |

Cách dùng trong Windows CNG: `BCryptEncrypt`/`BCryptDecrypt` với `BCRYPT_PAD_OAEP` và `BCRYPT_OAEP_PADDING_INFO{BCRYPT_SHA256_ALGORITHM}`. CNG dùng cùng một hàm hash cho OAEP và MGF1, đúng với OAEP-SHA256/MGF1-SHA256.

## 6. AES-256-CBC + HMAC-SHA256 thay vì AES-GCM

Yêu cầu bắt buộc là **mã hóa có xác thực**, tức là phát hiện được mọi thay đổi trên file. Mã hóa không có xác thực thì vẫn có thể bị sửa ciphertext mà không ai biết.

| Phương án | Có xác thực | Windows CNG |
| --- | --- | --- |
| AES-ECB | Không | Có (**loại**: lộ cấu trúc dữ liệu) |
| AES-CBC đơn thuần | Không | Có (**loại**) |
| AES-GCM | Có (AEAD) | Có |
| ChaCha20-Poly1305 | Có (AEAD) | Không dùng (không có trên các bản Windows cũ) |
| **AES-256-CBC + HMAC-SHA256 (Encrypt-then-MAC)** | **Có** | **Có** |

- **Lý do dùng:** có xác thực và là định dạng của các file `.mwr` đã tạo. Nó được chọn khi dự án còn một ràng buộc tương thích cũ khiến AES-GCM không dùng được; ràng buộc đó nay không còn.
- **Có nên đổi:** CNG có sẵn AES-GCM, nhưng đổi sẽ cần FormatVersion 3 với `SymAlgo` mới và vẫn phải giữ đường đọc cho file cũ.
- **Vì sao Encrypt-then-MAC:** đây là thứ tự an toàn nhất. Bên đọc kiểm tra MAC (so sánh constant-time) **trước** khi giải mã, nên không có padding oracle và không bao giờ xử lý dữ liệu chưa được xác thực.
- **Phạm vi MAC:** MAC bao trùm toàn bộ Header, số thứ tự chunk, cờ chunk cuối, IV và ciphertext. Nhờ vậy mọi thao tác sửa Header, đổi thứ tự chunk hay cắt bớt file đều bị phát hiện.
- **AES-256 thay vì AES-128:** chi phí gần như bằng nhau, và có thêm dư địa an toàn (kể cả trước thuật toán Grover trên máy tính lượng tử).
- **HMAC-SHA256:** tag 256 bit, có sẵn ở mọi nơi; không cắt ngắn tag để giữ biên an toàn tối đa.

## 7. Session Key 64 byte và IV ngẫu nhiên mỗi chunk

- **Hai khóa riêng: 32 byte cho AES và 32 byte cho HMAC.** Dùng chung một khóa cho cả mã hóa lẫn MAC là thực hành xấu. Ở đây hai khóa được sinh ngẫu nhiên độc lập, nên không cần thêm bước dẫn xuất khóa (KDF).
- **Session Key mới cho mỗi file.** Lộ khóa của một file không ảnh hưởng tới file khác. Hai lần mã hóa cùng một file cũng cho ra hai kết quả hoàn toàn khác nhau.
- **IV ngẫu nhiên 16 byte cho mỗi chunk.** CBC yêu cầu IV không đoán trước được, và dùng IV ngẫu nhiên là cách đơn giản nhất để bảo đảm điều đó. Đổi lại mỗi chunk tốn thêm 16 byte, không đáng kể so với 1 MiB.

## 8. Chia chunk 1 MiB và cờ chunk cuối

- **Bộ nhớ dùng cố định**, không phụ thuộc kích thước file, nên mã hóa được file nhiều GB.
- **Mỗi chunk được xác thực riêng.** Dữ liệu sai bị phát hiện ngay tại chunk đó, và không bao giờ có dữ liệu chưa xác thực đi tiếp vào bước giải nén.
- **Tại sao 1 MiB:** đủ lớn để chi phí phụ trên mỗi chunk (4 + 16 + 32 byte, khoảng 0,005%) không đáng kể, và đủ nhỏ để không tốn nhiều RAM.
- **Cờ `isFinal` nằm trong MAC**, để chống tấn công cắt bỏ nguyên chunk cuối. Thiếu cờ này, một file bị cắt đúng ranh giới chunk vẫn trông như hợp lệ.

## 9. Nén raw DEFLATE, nén trước rồi mới mã hóa

- **Nén trước, mã hóa sau.** Dữ liệu đã mã hóa gần như ngẫu nhiên nên không nén được nữa.
- **raw DEFLATE (RFC 1951)** thay vì zlib hay gzip: không cần header và checksum Adler-32 vì HMAC đã bảo vệ toàn vẹn dữ liệu, bên đọc còn kiểm tra tổng kích thước. `MiniWinrar` giải nén bằng zlib (`inflateInit2` với windowBits = -15).
- **Nén "solid"** (toàn bộ entry trong một stream DEFLATE): thư mục nhiều file nhỏ nén tốt hơn nhiều so với nén từng file riêng.
- **Mức nén mặc định của zlib (6):** cân bằng giữa tốc độ và tỉ lệ nén.

## 10. Key ID = SHA-256 của Public Key

- `KeyID` = 16 byte đầu của SHA-256(DER SubjectPublicKeyInfo).
- **Ai có Public Key cũng tự tính được**, không cần đăng ký hay đồng bộ danh sách ID. Hai Public Key khác nhau gần như không thể trùng ID (128 bit).
- **Dùng DER canonical của SPKI** vì đây là dạng chuẩn hóa, được CryptoAPI (`CryptEncodeObjectEx`) và các thư viện khác hiểu giống nhau. Khi sinh key, `MiniWinrar` tự dựng SPKI (`CNG_RSA_PUBLIC_KEY_BLOB` → PKCS#1 → SPKI có tham số `NULL`). Đã kiểm chứng: Key ID của các key sinh bởi phiên bản trước được tính lại trùng khớp.
- **Chỉ lấy 16 byte** thay vì đủ 32 byte để Header gọn hơn; 128 bit vẫn thừa để không bị trùng.

## 11. Bộ sinh số ngẫu nhiên

- **C++:** `BCryptGenRandom` với `BCRYPT_USE_SYSTEM_PREFERRED_RNG` — CSPRNG của hệ điều hành (NIST SP 800-90A CTR_DRBG bên trong CNG).
- **Sinh cặp RSA:** `BCryptGenerateKeyPair` cũng dùng CSPRNG của hệ điều hành.
- **Không dùng `rand()` hay `std::mt19937`:** đó không phải bộ sinh số ngẫu nhiên an toàn cho mật mã.

## 12. Định dạng key, byte order, thời gian

| Lựa chọn | Lý do |
| --- | --- |
| Public Key dạng PEM SPKI, Private Key dạng PEM PKCS#8 | Định dạng chuẩn, OpenSSL và CryptoAPI đều đọc được; dạng text nên dễ trao đổi. `MiniWinrar` đọc/ghi bằng `CryptEncodeObjectEx`/`CryptDecodeObjectEx` (`PKCS_PRIVATE_KEY_INFO`, `CNG_RSA_PRIVATE_KEY_BLOB`) |
| Little-endian, ghi từng byte | Khớp với kiến trúc x86/x64 phổ biến; ghi tường minh nên không phụ thuộc padding của struct hay kiến trúc máy (đã kiểm chứng chéo x86 ↔ x64) |
| Thời gian là Unix timestamp millisecond, 8 byte | Theo yêu cầu của đề bài; không phụ thuộc múi giờ; `int64` đủ cho hàng trăm triệu năm |
| Chuỗi UTF-8, độ dài `u16` | Hỗ trợ tên file tiếng Việt và Unicode; không phụ thuộc code page |

## 13. Windows CNG thay cho thư viện mã hóa ngoài

- **Nhẹ hơn:** CNG (`bcrypt.dll`, `crypt32.dll`) có sẵn trong Windows, nên không phải build hay phân phối thư viện mã hóa. Khi bỏ mbedTLS, file exe mã hóa (tiền thân của `MiniWinrar.exe`) giảm từ 464 KB xuống 162 KB (x64); Solution bớt được 79 file `.c` của mbedTLS.
- **Có đủ mọi thứ cần dùng:** sinh cặp RSA, RSA-OAEP-SHA256, AES-CBC (padding PKCS#7), HMAC-SHA256, SHA-256, CSPRNG; đọc/ghi PEM/DER qua `CryptStringToBinaryA`, `CryptBinaryToStringA`, `CryptDecodeObjectEx`, `CryptEncodeObjectEx`, `CryptImportPublicKeyInfoEx2`. Yêu cầu Windows 8 trở lên (vì `CNG_RSA_PRIVATE_KEY_BLOB`).
- **Vẫn giữ zlib:** Compression API của Windows chỉ có MSZIP/XPRESS/LZMS, không có raw DEFLATE; zlib (15 file `.c`) vẫn là cách nhẹ nhất để nén và giải nén raw DEFLATE. Thiết kế trước đây dùng mbedTLS 3.5.2 (xem mục 15).

## 14. Mức an toàn tổng thể và giới hạn

- **Độ an toàn tổng thể ≈ 128 bit**, bị giới hạn bởi RSA-3072. AES-256 và HMAC-SHA256 mạnh hơn mức này.
- **Máy tính lượng tử:** RSA ở mọi độ dài khóa đều bị thuật toán Shor phá được. Muốn chống lượng tử phải đổi sang thuật toán hậu lượng tử (ví dụ ML-KEM, FIPS 203) để bọc Session Key. Định dạng file đã có trường `KeyWrapAlgo` để mở rộng theo hướng này.
- **Private Key lưu không có mật khẩu:** độ an toàn thực tế phụ thuộc vào việc bảo vệ thư mục keystore.
- **Header không được mã hóa:** tên thuật toán, Key ID và tổng kích thước dữ liệu có thể đọc được mà không cần khóa. Đây là điều đề bài yêu cầu (File Size, Key ID nằm trong Header). Nội dung, tên file và toàn bộ metadata đều được mã hóa.

## 15. Lịch sử thay đổi thiết kế

| Phiên bản | Thay đổi | Lý do |
| --- | --- | --- |
| FormatVersion 1 | AES-256-GCM, nén zlib, một file | Thiết kế ban đầu |
| **FormatVersion 2** | **AES-256-CBC + HMAC-SHA256, raw DEFLATE**, nhiều entry | Mã hóa cả thư mục và ràng buộc tương thích lúc đó |
| FormatVersion 2 (không đổi định dạng) | Chuyển từ mbedTLS 3.5.2 sang Windows CNG | Nhẹ hơn, không phụ thuộc thư viện mã hóa ngoài |
| FormatVersion 2 (không đổi định dạng) | Mã hóa, giải mã, nén, giải nén và quản lý key trong một chương trình C++ `MiniWinrar` | Đề bài: một công cụ duy nhất |
| FormatVersion 2 (không đổi định dạng) | Kiến trúc "lego": `core/` chỉ dùng interface, các viên gạch trong `bricks/`, lắp ở `app/main.cpp` | Thay hoặc bỏ thành phần mà không sửa lõi |
| FormatVersion 2 (không đổi định dạng) | Hàm trả `ErrorCode` với module `core/Error`; chuẩn C++14 | Cách báo lỗi đơn giản; biên dịch được với compiler C++14 |
| FormatVersion 2 (EntryVersion 2) | Bỏ birthtime và Attributes khỏi entry record; vẫn đọc được EntryVersion 1 | Yêu cầu của người dùng |
