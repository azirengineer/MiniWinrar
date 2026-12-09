# MiniWinrar — Đặc tả định dạng file `.mwr` (FormatVersion 2)

[English](../en/FORMAT_SPEC.md) · Tiếng Việt · [Mục lục tài liệu](../README.md)

Lý do chọn từng thuật toán và tham số được giải thích trong [DESIGN_RATIONALE.md](DESIGN_RATIONALE.md).

Đây là nguồn chuẩn duy nhất cho chương trình `MiniWinrar` (C++14 / Windows CNG / zlib), gồm cả mã hóa lẫn giải mã. FormatVersion 2 được giữ ổn định để file `.mwr` đã tạo vẫn mở được.

## 1. Thuật toán

| Thành phần | Lựa chọn | Tham số | API trong `MiniWinrar` |
| --- | --- | --- | --- |
| Mã hóa nội dung | AES-256-CBC, PKCS#7 padding | key 32 byte, IV 16 byte ngẫu nhiên cho mỗi chunk | CNG `BCryptEncrypt`/`BCryptDecrypt` + `BCRYPT_BLOCK_PADDING` |
| Xác thực | HMAC-SHA256, kiểu Encrypt-then-MAC | key 32 byte, MAC 32 byte | CNG SHA-256 với `BCRYPT_ALG_HANDLE_HMAC_FLAG` |
| Session Key | 64 byte ngẫu nhiên = `EncKey (32)` ‖ `MacKey (32)`, mới cho mỗi file `.mwr` | — | `BCryptGenRandom` |
| Mã hóa Session Key (lưu trong Header) | RSA-OAEP | RSA-3072, SHA-256, MGF1-SHA-256, không label | CNG `BCRYPT_PAD_OAEP` |
| Nén | raw DEFLATE (RFC 1951, không có header zlib/gzip), mặc định | mức nén mặc định | zlib `deflateInit2`/`inflateInit2`, windowBits = -15 |
| Nén (`--compression lzma`) | LZMA2 (định dạng của 7-Zip), một stream solid | mức 5, từ điển 32 MiB | LZMA SDK `Lzma2Enc_Encode2`/`Lzma2Dec_DecodeToBuf`; stream bắt đầu bằng 1 byte thuộc tính LZMA2 (xem bên dưới) |
| Sinh số ngẫu nhiên | `BCryptGenRandom` (CSPRNG của hệ điều hành) | — | — |
| Byte order | Little-endian cho mọi số nguyên | — | — |
| Kích thước chunk | 1 MiB (1048576 byte) plaintext | phải là bội số của 16 | — |

### Thuật toán ↔ viên gạch (brick)

Mỗi byte ID trong Header ứng với một viên gạch trong `MiniWinrar/bricks/`, được `AlgorithmRegistry` (`core/Components.h`) tra khi đọc file. ID chưa có viên gạch đăng ký → lỗi `Unsupported SymAlgo/KeyWrapAlgo/CompressionAlgo N` (mã thoát 2).

| Trường Header | ID | Viên gạch | Interface |
| --- | --- | --- | --- |
| `SymAlgo` | `2` | `bricks/cng/CngAesCbcHmac` (`CngAesCbcHmacSuite`), mặc định | `ICipherSuite` |
| `SymAlgo` | `3` | `bricks/cng/CngAesCbc` (`CngAesCbcSuite`), do `MiniWinrar encrypt --no-mac` ghi | `ICipherSuite` |
| `KeyWrapAlgo` | `1` | `bricks/cng/CngRsa` (`CngRsaKeyFactory`) | `IKeyFactory`, `IPublicKey`, `IPrivateKey` |
| `CompressionAlgo` | `2` | `bricks/zlib/DeflateCodec` | `ICompressionCodec` |
| `CompressionAlgo` | `3` | `bricks/lzma/LzmaCodec` (ghi bằng `MiniWinrar encrypt --compression lzma`) | `ICompressionCodec` |
| `CompressionAlgo` | `0` | `bricks/store/StoreCodec` (ghi bằng `MiniWinrar encrypt --compression none`) | `ICompressionCodec` |

Thêm thuật toán mới = thêm một viên gạch với ID mới. Phần pipeline (`core/`) không đổi; nhưng file dùng ID mới chỉ mở được bằng bản `MiniWinrar` có viên gạch đó.

Thứ tự xử lý: **nén → mã hóa**. Toàn bộ entry (metadata + dữ liệu) được nén thành **một** stream duy nhất (nén "solid" như RAR), sau đó stream này được chia chunk và mã hóa.

Stream LZMA2 (`CompressionAlgo = 3`) có dạng `[1 byte thuộc tính][các gói LZMA2][0x00]`. Byte thuộc tính `p` (0…40) cho kích thước từ điển `(2 | (p & 1)) << (p / 2 + 11)` byte; bên ghi dùng `26` (32 MiB). Bên đọc từ chối `p > 32` (lớn hơn 256 MiB), vì bộ giải nén phải cấp phát toàn bộ từ điển. Gói `0x00` cuối cùng là dấu kết thúc: stream thiếu nó là bị cắt cụt.

## 2. Bố cục file

Mọi số nguyên đều là **little-endian**. Với RSA-3072, Header dài 434 byte:

```text
offset 0                                       offset 434 (RSA-3072: 50 + 384)
|<------------------ HEADER ------------------>|<---------------- CONTENT ---------------->|
+------------------+---------------------------+-----------+-----------+-------+-----------+
|  50 bytes fixed  |  EncSessionKey (N bytes)  |  CHUNK 0  |  CHUNK 1  |  ...  |  CHUNK n  |
+------------------+---------------------------+-----------+-----------+-------+-----------+
```

Một chunk đầy (plaintext 1 MiB) dài `4 + 16 + 1048592 + 32 = 1048644` byte.

```text
+--------------------------------------------+
| HEADER (HeaderSize byte, không mã hóa)     |  nằm trong MAC của mọi chunk
+--------------------------------------------+
| CONTENT                                    |
|   Chunk 0: [u32 Len][IV 16][Ct Len][MAC 32]|
|   ...                                      |
|   Chunk N (isFinal = 1)                    |
+--------------------------------------------+

Plaintext của Content (sau khi giải mã và ghép chunk) = Nén(
    [Entry record 0][Data 0][Entry record 1][Data 1] ... [Entry record EntryCount-1][Data])
```

## 3. Header

| Offset | Size | Kiểu | Trường | Giá trị / ghi chú |
| --- | --- | --- | --- | --- |
| 0 | 8 | byte[8] | Signature | ASCII `MINIWRAR` = `4D 49 4E 49 57 52 41 52` |
| 8 | 2 | u16 | FormatVersion | `2` |
| 10 | 2 | u16 | HeaderSize | `50 + N` (RSA-3072: `434` = `B2 01`) |
| 12 | 1 | u8 | SymAlgo | `2` = AES-256-CBC + HMAC-SHA256 (mặc định), `3` = AES-256-CBC không MAC (`--no-mac`) |
| 13 | 1 | u8 | KeyWrapAlgo | `1` = RSA-OAEP-SHA256 |
| 14 | 1 | u8 | CompressionAlgo | `0` = không nén, `2` = raw DEFLATE, `3` = LZMA2 |
| 15 | 1 | u8 | ArchiveType | `1` = một file, `2` = folder |
| 16 | 8 | u64 | OriginalSize | Tổng kích thước nội dung của mọi file (byte) — trường "File Size" |
| 24 | 16 | byte[16] | KeyID | 16 byte đầu SHA-256(DER SubjectPublicKeyInfo) |
| 40 | 4 | u32 | ChunkSize | `1048576` |
| 44 | 4 | u32 | EntryCount | Số entry (file + thư mục); `1` nếu ArchiveType = 1 |
| 48 | 2 | u16 | EncSessionKeyLen | N (RSA-3072: `384` = `80 01`) |
| 50 | N | byte[N] | EncSessionKey | **Session Key đã mã hóa** = RSA-OAEP(PublicKey, SessionKey 64 byte) |

"Thông tin cần thiết để khôi phục Session Key" gồm `KeyWrapAlgo`, `KeyID`, `EncSessionKeyLen` và `EncSessionKey`.

## 4. Chunk (Encrypt-then-MAC)

| Trường | Size | Ghi chú |
| --- | --- | --- |
| CipherLen | 4 (u32) | Độ dài ciphertext, là bội số của 16, `16..ChunkSize+16` |
| IV | 16 | Ngẫu nhiên, mỗi chunk một IV |
| Ciphertext | CipherLen | AES-256-CBC(EncKey, IV, PKCS#7(plaintext chunk)) |
| MAC | 32 | HMAC-SHA256(MacKey, `Header` ‖ `LE64(index)` ‖ `u8 isFinal` ‖ `IV` ‖ `Ciphertext`). **Không có (0 byte) với `SymAlgo 3`** |

**`SymAlgo 3` (`--no-mac`)**: cùng bố cục nhưng không có trường MAC, nên một chunk là `[CipherLen][IV][Ciphertext]`. Session Key dài 32 byte (chỉ có EncKey). Không có gì được xác thực: chunk, Header, thứ tự chunk và chunk cuối đều không được kiểm. Ciphertext bị sửa sẽ giải mã ra dữ liệu sai mà không báo lỗi; chỉ những hư hỏng làm vỡ một cấu trúc (RSA-OAEP, padding, luồng nén, entry record, kích thước) mới còn bị từ chối. Xem [SECURITY.md](SECURITY.md).

- Plaintext stream được chia thành các chunk `ChunkSize` byte. Mọi chunk không phải chunk cuối đều có plaintext dài **đúng** `ChunkSize`; chunk cuối dài `0..ChunkSize`. Luôn có ít nhất 1 chunk.
- `isFinal = 1` chỉ ở chunk cuối. Bên giải mã xác định `isFinal` bằng cách kiểm tra chunk vừa đọc có kết thúc đúng tại cuối file hay không.
- **Phải kiểm tra MAC trước khi giải mã** (so sánh constant-time), nên không có padding oracle.
- Vì Header, chỉ số chunk và cờ isFinal đều nằm trong MAC, các thao tác sửa Header, đổi thứ tự chunk, cắt bớt hay bỏ chunk cuối đều bị phát hiện.

## 5. Entry record

Bên ghi luôn ghi **EntryVersion 2**. Tổng độ dài một record là `4 + 39 + P + E` byte.

| Offset | Size | Kiểu | Trường | Ghi chú |
| --- | --- | --- | --- | --- |
| 0 | 4 | u32 | EntryLen | Số byte phía sau trường này (`39 + P + E`) |
| 4 | 2 | u16 | EntryVersion | `2` |
| 6 | 8 | i64 | atime | Unix ms — thời gian truy cập |
| 14 | 8 | i64 | ctime | Unix ms — thời gian thay đổi metadata (Windows: `ChangeTime`) |
| 22 | 8 | i64 | mtime | Unix ms — thời gian sửa nội dung |
| 30 | 1 | u8 | FileType | `1` = file, `2` = thư mục |
| 31 | 8 | u64 | DataSize | Số byte dữ liệu ngay sau record (`0` với thư mục) |
| 39 | 2 | u16 | PathLen | P |
| 41 | P | UTF-8 | FilePath | Đường dẫn trong archive, dấu phân cách `/` |
| 41+P | 2 | u16 | ExtLen | E |
| 43+P | E | UTF-8 | Extension | Loại file theo phần mở rộng, ví dụ `.pdf` (rỗng với thư mục) |

Thời gian là Unix timestamp đơn vị **millisecond**, kiểu `int64` (8 byte). Quy đổi từ Windows: `(FILETIME − 116444736000000000) / 10000`.

**Không lưu** thời gian tạo (birthtime) và thuộc tính Windows (Attributes). File giải nén ra có thời gian tạo là lúc giải nén và thuộc tính mặc định.

### EntryVersion 1 (cũ, vẫn đọc được)

File `.mwr` tạo trước 2026-12-08 dùng EntryVersion 1: có thêm `birthtime` (i64, ngay sau `mtime`) và `Attributes` (u32, ngay sau `FileType`). Record dài `4 + 51 + P + E` byte; PathLen nằm ở offset 51.

| Offset | Size | Trường (khác với version 2) |
| --- | --- | --- |
| 30 | 8 | birthtime (i64) |
| 38 | 1 | FileType |
| 39 | 4 | Attributes (u32) |
| 43 | 8 | DataSize |
| 51.. | | PathLen, FilePath, ExtLen, Extension như version 2 |

Bên đọc chấp nhận cả version 1 và version 2, nhưng **bỏ qua** `birthtime` và `Attributes` của version 1. EntryVersion khác 1 và 2 bị từ chối (`Unsupported entry version N`, mã thoát 2). `FormatVersion` của Header vẫn là `2`, vì Header không đổi; mỗi Entry record tự mang version của nó.

### Quy tắc đường dẫn

- **ArchiveType = 1 (một file):** đúng 1 entry kiểu file, `FilePath` = tên file (không có `/`).
- **ArchiveType = 2 (folder):**
  - Entry đầu tiên là thư mục gốc, `FilePath` = tên thư mục.
  - Mọi entry khác nằm dưới thư mục gốc (`<root>/...`).
  - Thứ tự duyệt là pre-order: một thư mục luôn đứng trước nội dung của nó.
  - Thư mục rỗng vẫn có entry riêng.
  - Symlink/junction/reparse point bị bỏ qua, không đi theo liên kết.
- **Bên giải mã từ chối:**
  - Quy tắc chung (pipeline, `core/Decryptor.cpp`):
    - segment rỗng, `.`, `..`
    - ký tự `/`, `\`, ký tự điều khiển (mã 0–31)
    - entry nằm ngoài thư mục gốc
  - Quy tắc của hệ thống file đích (`IFileSystem::IsValidName`; với Windows là `Win32FileSystem`):
    - ký tự không hợp lệ trong tên file Windows (`<>:"|?*`)
    - segment kết thúc bằng dấu cách hoặc dấu chấm
    - tên thiết bị dành riêng (`CON`, `NUL`, `COM1`…)

## 6. Key file và Key ID

| Thành phần | Định dạng | Vị trí |
| --- | --- | --- |
| Public Key | PEM `-----BEGIN PUBLIC KEY-----` (SubjectPublicKeyInfo, DER canonical) | `<keystore>\<keyid>\public.pem`; file xuất ra để chia sẻ: `<keyid>.pub.pem` |
| Private Key | PEM `-----BEGIN PRIVATE KEY-----` (PKCS#8, không mã hóa) | `<keystore>\<keyid>\private.pem` (chỉ có với cặp key của mình) |
| Thông tin key | text `key=value` (`id`, `name`, `algorithm`, `created`, `kind` = `pair`/`public`) | `<keystore>\<keyid>\key.info` |

**Key ID** = 16 byte đầu của SHA-256(DER SubjectPublicKeyInfo), hiển thị bằng 32 ký tự hex thường.

- Từ file PEM: `CryptDecodeObjectEx(X509_PUBLIC_KEY_INFO)` → `CryptEncodeObjectEx` (DER canonical) → SHA-256 (CNG).
- Từ Private Key / key mới sinh: `BCRYPT_RSAPUBLIC_BLOB` → `CNG_RSA_PUBLIC_KEY_BLOB` (PKCS#1) → SPKI với `rsaEncryption` + tham số `NULL` → cùng quy trình trên.
- Chuỗi byte DER này trùng với cách các phiên bản trước tính, nên keystore đã có vẫn dùng được.

## 7. Quy tắc khi giải mã

1. Kiểm tra Header:
   - Signature đúng, `FormatVersion = 2`, `ArchiveType ∈ {1, 2}`.
   - `SymAlgo`, `KeyWrapAlgo`, `CompressionAlgo` đều có viên gạch đã đăng ký (bản hiện tại: `{2, 3}`, `1`, `{0, 2, 3}`).
   - `HeaderSize = 50 + EncSessionKeyLen`.
   - `ChunkSize` từ 1 đến 64 MiB, và hợp lệ với cipher suite (AES-CBC: bội số của 16).
   - `EntryCount ≥ 1`.
2. Tìm Private Key theo KeyID (key phải cùng `KeyWrapAlgo`), giải mã RSA-OAEP-SHA256. Session Key phải dài đúng `session_key_size()` của cipher suite (AES-CBC + HMAC: 64 byte; AES-CBC không MAC: 32 byte).
3. Với từng chunk:
   - Kiểm tra `CipherLen`.
   - Kiểm tra MAC (constant-time).
   - Giải mã AES-CBC.
   - Kiểm tra kích thước plaintext: bằng đúng `ChunkSize` nếu không phải chunk cuối.
4. Giải nén (DEFLATE hoặc LZMA2), đọc đúng `EntryCount` entry, ghi `DataSize` byte cho mỗi file.
5. Sau entry cuối phải không còn dữ liệu thừa; chunk cuối phải đã được xác thực; tổng `DataSize` phải bằng `OriginalSize`.
6. Ghi toàn bộ vào thư mục staging ẩn nằm trong thư mục đích, và chỉ move vào vị trí cuối khi mọi kiểm tra đều đạt. Nếu có lỗi, xóa staging. Với `--overwrite`, bản cũ được đổi tên làm backup trước, và chỉ bị xóa sau khi move thành công.
7. Khôi phục mtime và atime cho file và thư mục. Thư mục được xử lý từ sâu đến nông, sau khi đã ghi xong nội dung. ctime do hệ điều hành quản lý nên chỉ hiển thị, không đặt lại được. Thời gian tạo và thuộc tính không được lưu nên không được khôi phục.
