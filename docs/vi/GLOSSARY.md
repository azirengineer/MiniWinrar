# Bảng thuật ngữ (Glossary)

[English](../en/GLOSSARY.md) · Tiếng Việt · [Mục lục tài liệu](../README.md)

Các thuật ngữ chuyên ngành dùng trong MiniWinrar, kèm nghĩa ngắn gọn và vị trí trong code. Trong source code (C++), comment viết bằng tiếng Anh theo chuẩn **Doxygen** (`/// @brief`, `@param`, `@return`, `@pre`). Khi rê chuột lên tên hàm, Visual Studio hiện các chú thích này.

## Mục lục

1. [Mật mã học (Cryptography)](#1-mật-mã-học-cryptography)
2. [Định dạng file và mã hóa dữ liệu (Encoding)](#2-định-dạng-file-và-mã-hóa-dữ-liệu-encoding)
3. [Nén (Compression)](#3-nén-compression)
4. [Thiết kế C++ (C++ Core Guidelines, Google Style)](#4-thiết-kế-c-c-core-guidelines-google-style)
5. [Windows và build](#5-windows-và-build)
6. [Bảo mật khi xử lý file](#6-bảo-mật-khi-xử-lý-file)
7. [Kiểm chứng (Verification)](#7-kiểm-chứng-verification)
8. [Kiến trúc lắp ráp (Modular architecture)](#8-kiến-trúc-lắp-ráp-modular-architecture)
9. [Kiểm thử tự động và đánh giá (Testing and evaluation)](#9-kiểm-thử-tự-động-và-đánh-giá-testing-and-evaluation)

## 1. Mật mã học (Cryptography)

| Thuật ngữ | Nghĩa | Trong project |
| --- | --- | --- |
| **Plaintext / Ciphertext** | Dữ liệu gốc / dữ liệu đã mã hóa | `IChunkCipher::Seal(…, plaintext, …)` |
| **Symmetric encryption** (mã hóa đối xứng) | Cùng một khóa dùng để mã hóa và giải mã; rất nhanh | AES-256 |
| **Asymmetric encryption** (mã hóa bất đối xứng) | Cặp khóa: **public key** để mã hóa, **private key** để giải mã | RSA-3072 |
| **Key pair** (cặp khóa) | Public key (chia sẻ được) + private key (giữ bí mật) | `MiniWinrar keygen`, `CngRsaKeyFactory::Generate` |
| **Hybrid encryption** (mã hóa lai) | Mã hóa dữ liệu bằng khóa đối xứng, rồi mã hóa khóa đó bằng public key | Toàn bộ thiết kế |
| **Session key** | Khóa ngẫu nhiên chỉ dùng cho một file; ở đây 64 byte = EncKey 32 ‖ MacKey 32 | `ICipherSuite::session_key_size()` (= 64 với `CngAesCbcHmacSuite`; = 32 với `CngAesCbcSuite` của `--no-mac`, chỉ có EncKey) |
| **Key wrapping** / **unwrapping** | Mã hóa / giải mã một khóa bằng một khóa khác | `IPublicKey::Wrap`, `IPrivateKey::Unwrap`, `UnwrapSessionKey` |
| **AES** (Advanced Encryption Standard) | Chuẩn mã hóa đối xứng; xử lý theo **block** 16 byte; AES-256 dùng khóa 256 bit | `BCRYPT_AES_ALGORITHM` |
| **Block cipher mode** (chế độ mã khối) | Cách ghép nhiều block lại với nhau: ECB, CBC, GCM… | — |
| **CBC** (Cipher Block Chaining) | Mỗi block được trộn với block mã hóa ngay trước nó; cần IV | `BCRYPT_CHAIN_MODE_CBC` |
| **IV** (Initialization Vector) | 16 byte ngẫu nhiên giúp hai plaintext giống nhau ra ciphertext khác nhau; không bí mật | `SealedChunk::iv` |
| **Padding / PKCS#7** | Thêm N byte có giá trị N (1..16) để độ dài chia hết cho 16 | `BCRYPT_BLOCK_PADDING` |
| **AEAD** (Authenticated Encryption with Associated Data) | Mã hóa có xác thực trong một bước (ví dụ AES-GCM) | Thiết kế v1; xem DESIGN_RATIONALE |
| **Hash function** (hàm băm) | Biến dữ liệu bất kỳ thành một **digest** cố định; không đảo ngược được | SHA-256 |
| **Digest** | Kết quả của hàm băm (SHA-256: 32 byte) | `Sha256Digest` |
| **MAC** (Message Authentication Code) | "Checksum có khóa": không có khóa thì không giả mạo được → phát hiện mọi sửa đổi | `SealedChunk::tag` |
| **HMAC** | MAC xây trên hàm băm (HMAC-SHA256) | `BCRYPT_ALG_HANDLE_HMAC_FLAG` |
| **Encrypt-then-MAC** | Mã hóa trước, tính MAC trên ciphertext; bên đọc kiểm MAC **trước** khi giải mã | `IChunkCipher::Seal` / `IChunkCipher::Open` (`AesCbcHmacCipher`) |
| **Authentication / Integrity** | Xác thực / toàn vẹn: chắc chắn dữ liệu không bị sửa | MAC của từng chunk |
| **RSA** | Thuật toán bất đối xứng dựa trên phân tích thừa số; độ dài khóa = độ dài **modulus** (3072 bit) | `RsaPublicKey`, `RsaPrivateKey` |
| **Padding scheme của RSA** | Cách định dạng dữ liệu trước khi mã hóa RSA: PKCS#1 v1.5 (cũ), **OAEP** (hiện đại) | `BCRYPT_PAD_OAEP` |
| **OAEP** (Optimal Asymmetric Encryption Padding) | Padding RSA an toàn; ở đây dùng SHA-256 | `RsaPublicKey::Wrap`, `RsaPrivateKey::Unwrap` |
| **MGF1** (Mask Generation Function 1) | Hàm sinh mặt nạ bên trong OAEP; dùng cùng hash SHA-256 | `BCRYPT_OAEP_PADDING_INFO{BCRYPT_SHA256_ALGORITHM}` |
| **Key ID / Fingerprint** | Mã nhận diện ngắn của public key: 16 byte đầu SHA-256(SPKI) | `RsaPublicKey::key_id()` |
| **CSPRNG** | Bộ sinh số ngẫu nhiên an toàn mật mã (không đoán trước được) | `IRandom::Fill` → `CngRandom` → `SystemRandom` → `BCryptGenRandom` |
| **CTR_DRBG** | Một CSPRNG chuẩn NIST SP 800-90A, chạy bên trong CNG | — |
| **Security level** (mức an toàn, bit) | Số phép thử ước tính để phá: RSA-3072 ≈ 128 bit | DESIGN_RATIONALE §4 |
| **Constant-time comparison** | So sánh mọi byte, không dừng sớm, để thời gian chạy không lộ thông tin | `ConstantTimeEquals` |
| **Padding oracle attack** | Tấn công khai thác thông báo lỗi padding; bị chặn vì MAC được kiểm trước. Với `--no-mac` (SymAlgo 3) thì **không** bị chặn | `AesCbcHmacCipher::Open`; `AesCbcKey::Decrypt` |
| **Malleability** (tính dễ bị sửa) | Kẻ tấn công sửa ciphertext để plaintext đổi theo cách đoán trước được mà không cần key. Ở CBC: lật một bit ciphertext thì bit tương ứng ở block plaintext kế tiếp bị lật theo. MAC chặn được việc này | `CngAesCbcSuite` (`--no-mac`) không chặn |
| **Timing attack** | Tấn công đo thời gian xử lý để đoán bí mật | Lý do dùng constant-time |
| **Zeroize / wipe** | Ghi đè bằng 0 lên khóa sau khi dùng | `SecureZero`, `SecretBytes` |
| **Rejection sampling** (lấy mẫu loại bỏ) | Chọn chỉ số ngẫu nhiên đều trong [0, n): giá trị ngẫu nhiên rơi vào khối cuối không đủ n thì bỏ và lấy lại, vì chỉ dùng `value % n` sẽ làm số nhỏ dễ ra hơn | `RandomIndex()` trong `app/MiniWinrarApi.cpp` |
| **Built-in (embedded) key** (khóa nhúng sẵn) | Cặp khóa được biên dịch vào chương trình thay vì đọc từ key store. Ai có chương trình đều giải mã được | `app/DefaultKeys.h` (`kPublicPemDefault`, `kPrivatePemDefault`) |

## 2. Định dạng file và mã hóa dữ liệu (Encoding)

| Thuật ngữ | Nghĩa | Trong project |
| --- | --- | --- |
| **File format** | Quy ước byte nào nằm ở đâu trong file | `docs/vi/FORMAT_SPEC.md` |
| **Header** | Phần đầu file mô tả cách đọc phần còn lại | `BuildHeader`, `ParseHeader` |
| **Signature / Magic number** | Byte cố định ở đầu file để nhận diện định dạng | `kSignature` = "MINIWRAR" |
| **Offset** | Vị trí tính bằng byte từ đầu file / đầu cấu trúc | Bảng Header |
| **Field** (trường) | Một giá trị trong cấu trúc, có offset, kích thước, kiểu | `HeaderInfo` |
| **Endianness** | Thứ tự byte của số nhiều byte | — |
| **Little-endian (LE)** | Byte thấp trước: 434 = 0x01B2 → `B2 01` | `ByteWriter`, `ByteReader` |
| **u8 / u16 / u32 / u64 / i64** | Số nguyên không dấu 1/2/4/8 byte; có dấu 8 byte | Bảng định dạng |
| **Serialization / Deserialization** | Biến giá trị thành byte / đọc byte thành giá trị | `ByteWriter` / `ByteReader`, `ParseHeader` |
| **Chunk** | Một đoạn 1 MiB của dữ liệu, mã hóa và xác thực riêng | `ChunkWriter`, `ChunkReader` |
| **Entry / Entry record** | Một file hoặc thư mục trong archive + metadata của nó | `BuildEntryRecord`, `ParseEntryRecord` |
| **Archive** | File chứa nhiều file/thư mục (như .zip, .rar) | ArchiveType = folder |
| **Metadata** | Dữ liệu *về* file: thời gian, loại, kích thước, đường dẫn | `FileMetadata` |
| **atime / mtime / ctime** | Thời gian truy cập / sửa nội dung / đổi metadata | `FileMetadata` |
| **birthtime** (thời gian tạo) | Lúc file được tạo; định dạng mới (EntryVersion 2) **không lưu** nó, nên file giải nén mang thời gian tạo là lúc giải nén | Bị bỏ qua khi đọc EntryVersion 1 (`ParseEntryRecord`) |
| **File attributes** (thuộc tính file) | Cờ của Windows: ReadOnly, Hidden, System, Archive. Định dạng mới không lưu | Chỉ còn `kAttributeHidden` cho thư mục staging |
| **Backward compatibility** (tương thích ngược) | Phiên bản mới vẫn đọc được file do phiên bản cũ tạo | `kEntryVersionLegacy` (EntryVersion 1) |
| **Unix timestamp** | Số millisecond kể từ 1970-01-01 UTC | `FileTimeToUnixMs`, `UnixMsToFileTime` |
| **FILETIME** | Thời gian của Windows: đơn vị 100 ns kể từ 1601-01-01 UTC | `bricks/win32fs/Win32FileSystem.cpp` |
| **UTF-8 / UTF-16** | Cách mã hóa ký tự Unicode; Windows dùng UTF-16 (`wchar_t`), file dùng UTF-8 | `ToUtf8`, `FromUtf8`, `FromUtf8Strict` |
| **Base64** | Biểu diễn dữ liệu nhị phân bằng chữ cái/số | Nội dung file PEM |
| **ASN.1** | Ngôn ngữ mô tả cấu trúc dữ liệu (dùng cho khóa, chứng chỉ) | — |
| **DER** | Cách mã hóa nhị phân **duy nhất** (canonical) của ASN.1, dạng Tag-Length-Value | `CryptEncodeObjectEx`, `CryptDecodeObjectEx` |
| **TLV** (Tag-Length-Value) | Mỗi phần tử DER = loại + độ dài + nội dung | (do CryptoAPI xử lý) |
| **PEM** | DER bọc Base64 giữa `-----BEGIN …-----` và `-----END …-----` | `.pub.pem`, `private.pem` |
| **SPKI** (SubjectPublicKeyInfo) | Cấu trúc DER chuẩn chứa thuật toán + public key | `RsaPublicKey::FromSpkiDer`, `CngRsaKeyFactory::PublicFromPem` |
| **PKCS#8** | Cấu trúc DER chuẩn chứa private key | `RsaPrivateKey::ToPem`, `CngRsaKeyFactory::PrivateFromPem` (`PKCS_PRIVATE_KEY_INFO`) |
| **Canonical encoding** | Mỗi giá trị chỉ có đúng một cách mã hóa → hai bên tính ra cùng Key ID | `CryptEncodeObjectEx` |
| **Versioning** | Đánh số phiên bản định dạng để thay đổi mà không đọc nhầm file cũ | `kFormatVersion` = 2 |

## 3. Nén (Compression)

| Thuật ngữ | Nghĩa | Trong project |
| --- | --- | --- |
| **DEFLATE** (RFC 1951) | Thuật toán nén của ZIP/gzip/PNG | `DeflateCompressor`, `InflateDecompressor` |
| **Raw DEFLATE** | Chỉ dữ liệu nén, không có header zlib/gzip | `deflateInit2(…, -15, …)`, `inflateInit2(…, -15)` |
| **zlib / gzip wrapper** | Lớp bao quanh DEFLATE (header + checksum Adler-32/CRC-32) | Không dùng |
| **Solid compression** | Nén mọi file trong một stream chung → tỉ lệ nén tốt hơn | Một stream nén cho cả archive (DEFLATE hoặc LZMA2) |
| **LZMA / LZMA2** | Thuật toán nén của 7-Zip và `.xz`. LZMA2 đóng gói LZMA thành các gói và lưu nguyên phần dữ liệu không nén được | `bricks/lzma/LzmaCodec`, CompressionAlgo 3 |
| **Dictionary (từ điển, cửa sổ)** | Khoảng dữ liệu phía trước mà bộ nén được tìm đoạn lặp: DEFLATE 32 KiB, LZMA2 ở đây 32 MiB. Càng lớn nén càng tốt nhưng càng tốn bộ nhớ | `kLevel` trong `LzmaCodec.cpp`; byte thuộc tính của stream LZMA2 |
| **Range coder** | Bộ mã hóa số học: ghi mỗi ký hiệu bằng số bit lẻ tùy theo xác suất của nó; LZMA dùng nó thay cho mã Huffman | Bên trong LZMA SDK |
| **Pull và push API** | Pull: thư viện tự đòi dữ liệu qua callback (bộ nén của LZMA SDK). Push: bên gọi đưa dữ liệu vào (zlib, `ICompressor::Feed`) | `LzmaCompressor` nối hai kiểu bằng một luồng phụ và hàng đợi có giới hạn |
| **Streaming** | Xử lý dữ liệu từng phần, không cần nạp cả file vào RAM | `ICompressor::Feed` / `Finish`, `IDecompressor::Decompress` |
| **Compress-then-encrypt** | Nén trước, mã hóa sau (dữ liệu đã mã hóa không nén được) | `EncryptToMwr` |

## 4. Thiết kế C++ (C++ Core Guidelines, Google Style)

| Thuật ngữ | Nghĩa | Trong project |
| --- | --- | --- |
| **Exception** | Cơ chế `throw`/`catch` để báo lỗi; project **không dùng** | — |
| **Error code** (mã lỗi) | Giá trị trả về cho biết *loại* lỗi (không tìm thấy, sai key…); `kOk` = thành công. Cách làm giống `errno` của C hay `GetLastError()` của Windows | `core/Error.h`: `enum class ErrorCode` |
| **Default message / Custom message** | Mỗi mã lỗi có sẵn một lời nhắn mặc định; khi cần chi tiết thì truyền lời nhắn riêng | `SetError(ErrorCode::kNotFound)` → "Not found"; `SetError(ErrorCode::kNotFound, "No key ...")`; `DefaultErrorMessage`, `LastErrorMessage()` |
| **Output parameter** (tham số out) | Tham số tham chiếu mà hàm ghi kết quả vào, vì giá trị trả về đã dành cho mã lỗi | `ErrorCode List(std::vector<KeyInfo>& out)` |
| **Error translation** (dịch lỗi) | Đổi mã lỗi của thư viện khác thành `ErrorCode` + lời nhắn, ngay cạnh chỗ gọi; API của thư viện không đổi | `SetWin32Error` (`GetLastError()`), `SetNtStatusError` (CNG `NTSTATUS`), `SetZlibError` (`Z_DATA_ERROR`…) |
| **thread_local** | Mỗi luồng có một bản riêng của biến; lỗi của luồng này không ghi đè lời nhắn của luồng khác | biến `LastError` trong `core/Error.cpp` |
| **Precondition / Contract** | Điều kiện bên gọi phải bảo đảm. Hàm tự kiểm tra và trả lỗi (`kInvalidArgument`, hoặc `kInternalError` nếu là bug) thay vì dùng `assert`/`abort` làm dừng chương trình | `@pre`, `SetError(ErrorCode::kInternalError, ...)` |
| **RAII** | Đối tượng tự giải phóng tài nguyên trong destructor | `UniqueHandle`, `SecretBytes`, `TempFileGuard` |
| **Handle** | Số định danh tài nguyên do hệ điều hành cấp (file, khóa…) | `UniqueFile`, `UniqueKey` |
| **Ownership** (quyền sở hữu) | Ai chịu trách nhiệm giải phóng tài nguyên | `Release()`, `Put()` |
| **Move-only type** | Chỉ di chuyển được, không sao chép được → không giải phóng hai lần | `UniqueHandle`, `SecretBytes` |
| **Rule of zero / five** | Hoặc không tự viết hàm đặc biệt nào, hoặc viết đủ cả 5 (destructor, copy, move) | `SecretBytes`, `UniqueHandle` |
| **Scope guard** | Đối tượng RAII dọn dẹp khi ra khỏi scope (trừ khi được báo thành công) | `TempFileGuard`, `StagingGuard` |
| **View** (khung nhìn) | Cặp (con trỏ, độ dài) trỏ tới bộ nhớ của người khác; không sở hữu. C++20 có `std::span`; project dùng C++14 nên tự viết lớp nhỏ | `BasicByteView`, `ByteView`, `MutableByteView` (`core/Bytes.h`) |
| **C++14** | Phiên bản chuẩn C++ project dùng (`/std:c++14`); không có `std::span`, `std::string_view`, `if constexpr`, structured binding, nested namespace `a::b` | `MiniWinrar.vcxproj`: `LanguageStandard = stdcpp14` |
| **Civil from days** | Thuật toán đổi số ngày kể từ 1970-01-01 thành năm/tháng/ngày (Howard Hinnant), thay cho lịch `<chrono>` của C++20 | `ToCalendar` trong `core/Time.cpp` |
| **Narrowing conversion** | Ép sang kiểu nhỏ hơn có thể mất dữ liệu; chỉ làm khi đã chắc giá trị vừa | `Length()`, `CheckLength()` trong `bricks/cng/CngCommon` |
| **Secret buffer** | Vùng nhớ chứa bí mật, tự ghi đè 0 khi hủy | `SecretBytes` |
| **Bounds-checked reader** | Bộ đọc không bao giờ đọc quá cuối buffer; lỗi được ghi nhận để kiểm một lần | `ByteReader::ok()` |
| **Template / lambda** | Hàm nhận kiểu tổng quát / hàm vô danh truyền như tham số | `ForEachEntry(…, visit, …)` |
| **In / out / in-out parameter** | Tham số chỉ đọc / chỉ ghi kết quả / vừa đọc vừa ghi | `@param[in,out] out` |
| **`noexcept`** | Hàm cam kết không ném exception | Nhiều hàm nhỏ |
| **Internal linkage** (`static` ở cấp file) | Hàm hoặc biến khai báo `static` ngoài class chỉ dùng được trong file `.cpp` chứa nó; file khác có hàm trùng tên cũng không xung đột. Hằng `const`/`constexpr` ở cấp namespace mặc định đã như vậy | Hàm trợ giúp trong `Decryptor.cpp`, `Encryptor.cpp`, `Utf8.cpp`… (project không dùng namespace không tên) |
| **ODR** (One Definition Rule) | Mỗi class/hàm có external linkage chỉ được định nghĩa một kiểu trong cả chương trình. Hai file `.cpp` định nghĩa hai class khác nhau mà cùng tên, cùng namespace là lỗi, và trình biên dịch không báo | Class chỉ dùng trong một file (`ChunkWriter`, `PlainReader`…) có tên riêng, không trùng nhau |
| **Named constructor / factory** | Hàm static tạo đối tượng và có thể trả lỗi | `RsaPublicKey::FromSpkiDer`, `FolderKeyStore::Open`, `DeflateCompressor::Create` |
| **Interface** | Phần khai báo công khai (file `.h`): người dùng chỉ cần đọc phần này | `*.h` |
| **Magic statics** | Từ C++11, biến `static` cục bộ trong hàm được khởi tạo đúng một lần, kể cả khi nhiều luồng gọi hàm cùng lúc | `GetBricks()` trong `app/MwrApi.cpp` |

## 5. Windows và build

| Thuật ngữ | Nghĩa | Trong project |
| --- | --- | --- |
| **Win32 API** | Các hàm C của Windows; hậu tố **W** là bản UTF-16 | `CreateFileW`, `FindFirstFileExW` |
| **CNG** (Cryptography API: Next Generation) | Thư viện mật mã của Windows (`bcrypt.dll`) | `bricks/cng/` |
| **CryptoAPI** (`crypt32.dll`) | Hàm mã hóa/giải mã cấu trúc chứng chỉ, PEM/DER | `CryptStringToBinaryA` |
| **NTSTATUS / GetLastError** | Mã lỗi của CNG / của Win32 | `SetNtStatusError`, `SetWin32Error` (`platform/windows/WinError`) |
| **Reparse point** | Đối tượng NTFS chuyển hướng (symlink, junction); không đi theo | `FileType::kSymlink` |
| **Atomic rename** | Đổi tên một lần: hoặc xong hẳn, hoặc không đổi gì | `MoveReplace` |
| **Solution / Project** (`.sln`, `.vcxproj`) | Cấu trúc build của Visual Studio | `MiniWinrar.sln` |
| **Static library** (`.lib`) | Thư viện được nhúng thẳng vào file `.exe` khi link | `zlib.lib` |
| **Runtime Library** (`/MT`, `/MTd`) | Chọn bộ thư viện chạy C/C++ (CRT: `printf`, `new`, `std::string`...) mà chương trình dùng. `/MT` (Release) và `/MTd` (Debug) chép CRT vào thẳng file `.exe` (CRT tĩnh) nên máy chạy không cần cài Visual C++ Redistributable; `/MD` thì nạp CRT từ DLL. Mọi project link chung với nhau phải chọn giống nhau, nếu không sẽ lỗi LNK2038 | `RuntimeLibrary` trong mọi `.vcxproj` |
| **Linker / dependency** | Bước ghép code; các DLL mà `.exe` cần khi chạy | `bcrypt.lib`, `crypt32.lib` |
| **Vendoring** | Đặt source thư viện bên thứ ba ngay trong repo | `external/zlib-1.3.1` |
| **Platform toolset** | Phiên bản trình biên dịch MSVC | `v143` |
| **PE header** | Phần đầu file `.exe`, cho biết kiến trúc x86/x64 | Kiểm chứng x86 |

## 6. Bảo mật khi xử lý file

| Thuật ngữ | Nghĩa | Trong project |
| --- | --- | --- |
| **Path traversal** | Tên kiểu `..\..\x` cố ghi file ra ngoài thư mục đích | `ValidateEntryPath`, `IsGenericSafeSegment` |
| **Reserved device name** | Tên đặc biệt của Windows (`CON`, `NUL`, `COM1`…) | `IFileSystem::IsValidName` (`Win32FileSystem`) |
| **Staging directory** | Thư mục tạm; chỉ move vào đích khi mọi kiểm tra đều đạt | `DecryptMwr`, `StagingGuard`, `MoveIntoPlace` |
| **Truncation attack** | Cắt bớt file mã hóa để bên đọc tưởng là đủ | Cờ `isFinal` trong MAC (`is_final` trong code) |
| **Tampering** | Sửa đổi dữ liệu trái phép | Bị MAC phát hiện |
| **Defense in depth** | Nhiều lớp bảo vệ chồng nhau | MAC + kiểm tra kích thước + kiểm tra đường dẫn |

## 7. Kiểm chứng (Verification)

| Thuật ngữ | Nghĩa | Trong project |
| --- | --- | --- |
| **Round-trip** | Mã hóa rồi giải mã, so với bản gốc | `docs/vi/VERIFICATION_LOG.md` |
| **Snapshot comparison** | So đường dẫn, hash, thuộc tính, thời gian của hai cây thư mục | `compare_snapshots.py` (skill `verifying-cli-tools-manually`) |
| **Tamper test / Negative test** | Thử với dữ liệu hỏng; tool phải từ chối | `make_tampered_copies.py` (skill `verifying-cli-tools-manually`) |
| **Interoperability** (tương thích chéo) | Hai chương trình / phiên bản / kiến trúc làm việc được với nhau | x86 ↔ x64; file và key của phiên bản trước ↔ `MiniWinrar` hiện tại |
| **Exit code** | Mã trả về của chương trình (0 = thành công) | `ExitCodeOf(ErrorCode)` |
| **Backward compatibility** (tương thích ngược) | Bản mới vẫn đọc được dữ liệu do bản cũ tạo | FormatVersion 2 giữ nguyên |
| **Evidence** | Bằng chứng thật (output lệnh, log) cho một checkpoint | `TASK_ANALYSIS.md` |

## 8. Kiến trúc lắp ráp (Modular architecture)

| Thuật ngữ | Nghĩa | Trong project |
| --- | --- | --- |
| **Module** | Một phần chương trình có ranh giới rõ, ở đây là một thư mục | `core/`, `bricks/<tên>/`, `app/` |
| **Abstract interface** (lớp trừu tượng) | Lớp chỉ có hàm `virtual ... = 0`: nói *cần làm gì*, không nói *làm thế nào* | `IFileSystem`, `ICompressionCodec`, `ICipherSuite`, `IKeyFactory`, `IRandom`, `IKeyStore` |
| **Implementation** (hiện thực) | Lớp kế thừa interface và viết phần "làm thế nào" | `Win32FileSystem`, `DeflateCodec`, `CngAesCbcHmacSuite` |
| **Brick** (viên gạch) | Tên gọi trong project cho một implementation đóng gói trong một thư mục `bricks/`, thay được độc lập | `bricks/zlib`, `bricks/store`, `bricks/cng` |
| **Polymorphism / virtual call** (đa hình) | Gọi hàm qua tham chiếu interface; hàm thật được chọn lúc chạy | `codec.CreateCompressor()` |
| **Dependency** (phụ thuộc) | A phụ thuộc B nếu A `#include` hoặc gọi B; thiếu B thì A không build được | Quy tắc theo tầng trong `ARCHITECTURE.md` §2 |
| **Dependency inversion** (đảo ngược phụ thuộc) | Phần lõi phụ thuộc vào interface, còn phần chi tiết (Windows, zlib) phụ thuộc vào interface đó, không phải ngược lại | `core/` không include gì từ `bricks/` |
| **Dependency injection** (tiêm phụ thuộc) | Đối tượng nhận các thành phần nó cần từ bên ngoài, thay vì tự tạo | `Components`, `EncryptSettings` truyền vào `EncryptToMwr` |
| **Composition root** (nơi lắp ráp) | Một chỗ duy nhất tạo mọi viên gạch và nối chúng với nhau | `app/main.cpp`: `struct Bricks`, `Assemble()` |
| **Registry** (bảng đăng ký) | Bảng tra ID → đối tượng; dùng để chọn thuật toán theo byte trong Header | `AlgorithmRegistry::FindCipher(id)` |
| **Factory** | Đối tượng/hàm tạo ra đối tượng khác; trả về `std::unique_ptr<Interface>` | `ICompressionCodec::CreateDecompressor`, `IKeyFactory::Generate` |
| **Plug-in / extensibility** | Thêm tính năng bằng cách thêm code mới, không sửa code cũ | Thêm codec = thêm thư mục brick + một dòng `Add(...)` |
| **Platform abstraction** | Che chi tiết hệ điều hành sau interface, để lõi dùng được ở nơi khác | `IFileSystem` ↔ `Win32FileSystem` |
| **Layer** (tầng) | Nhóm module có quy tắc ai được dùng ai | core → platform → bricks → app |
| **In-memory key provider** (nguồn khóa trong bộ nhớ) | Một `IKeyProvider` đọc khóa từ văn bản PEM nằm trong bộ nhớ; thay được folder key store mà không sửa pipeline | `DefaultKeyProvider` trong `app/MiniWinrarApi.cpp` |

## 9. Kiểm thử tự động và đánh giá (Testing and evaluation)

| Thuật ngữ | Nghĩa | Trong project |
| --- | --- | --- |
| **End-to-end test** (kiểm thử đầu-cuối) | Chạy chính file `.exe` đã build như người dùng thật, rồi kiểm kết quả trên đĩa | Cách đánh giá trong `docs/vi/EVALUATION_REPORT.md` |
| **Reference implementation** (hiện thực tham chiếu) | Một chương trình thứ hai, viết độc lập từ đặc tả. Hai bên đọc được file của nhau nghĩa là cả hai cùng theo đặc tả | `docs/vi/EVALUATION_REPORT.md` §3 |
| **Interoperability** (khả năng tương thích) | File do chương trình A ghi thì chương trình B đọc được, và ngược lại | Nhóm `FMT` (`ref-reads-*`, `mwr-reads-python-*`) |
| **Test vector** | Cặp đầu vào/đầu ra chuẩn đã công bố, dùng để kiểm một thuật toán | FIPS-197 C.3 (`docs/vi/EVALUATION_REPORT.md`) |
| **Tamper test** (kiểm thử sửa đổi) | Sửa có chủ đích từng phần của file (header, IV, MAC, thứ tự chunk) rồi kiểm rằng bên đọc từ chối | Nhóm `TAMPER` |
| **Fuzzing** | Tạo hàng loạt đầu vào hỏng ngẫu nhiên để tìm crash, treo hoặc xử lý sai | Nhóm `FUZZ`, tham số `--fuzz`, `--seed` |
| **Seed** (hạt giống ngẫu nhiên) | Số khởi tạo bộ sinh ngẫu nhiên; cùng seed thì ra cùng dãy, nên chạy lại được đúng ca lỗi | `--seed 1772` |
| **Zip Slip** | Tên gọi phổ biến của path traversal khi giải nén archive | Nhóm `PATH` |
| **Decompression bomb** (bom giải nén) | Archive rất nhỏ nhưng khi giải nén ra cực lớn, làm đầy đĩa hoặc RAM | `DataSize` bị chặn bởi `OriginalSize` (`Decryptor.cpp`) |
| **Benchmark** | Đo hiệu năng có kiểm soát (cùng dữ liệu, nhiều lần, lấy trung vị) để so sánh | Nhóm `BENCH` |
| **Compression ratio** (tỷ lệ nén) | Kích thước sau nén / kích thước gốc; càng nhỏ càng tốt | Cột `Ratio` |
| **Throughput** (thông lượng) | Lượng dữ liệu xử lý mỗi giây, ví dụ MB/s | Cột `Compress MB/s` |
| **Peak working set** (RAM đỉnh) | Lượng RAM vật lý lớn nhất mà tiến trình từng dùng | `K32GetProcessMemoryInfo` (Windows API) |
| **Median** (trung vị) | Giá trị ở giữa khi sắp xếp; ít bị ảnh hưởng bởi một lần đo bất thường | `--bench-repeat` |
| **Severity** (mức độ nghiêm trọng) | Phân loại phát hiện: Cao / Trung bình / Thấp | `docs/vi/EVALUATION_REPORT.md` |
| **Black-box test** (kiểm thử hộp đen) | Chỉ kiểm đầu vào/đầu ra của chương trình, không gọi vào code bên trong | `TestTask/TestTask.cpp` |
| **Exit code** (mã thoát) | Số chương trình trả về khi kết thúc; 0 là thành công | `RunCase()` trong `TestTask.cpp` |
| **Pipe** (đường ống) | Kênh trong bộ nhớ: một tiến trình ghi, tiến trình kia đọc | `RunMwr()` (`CreatePipe`, `CreateProcessW`) |
| **Table-driven test** (kiểm thử theo bảng) | Mỗi ca test là một dòng dữ liệu; một hàm chung chạy tất cả | Bảng `kTests` trong `TestTask.cpp` |
