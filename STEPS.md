# MiniWinrar — Các bước thực hiện theo Module / Function

Tài liệu đi kèm `TASK_ANALYSIS.md` (v2.1). Công việc được chia theo **Project → Module (file) → Function**, khớp với code hiện tại: một chương trình C++14 `MiniWinrar` gồm các tầng `core/`, `platform/windows/`, `bricks/`, `app/`.

- `[x]` = đã implement và đã xác minh. Bằng chứng nằm trong `docs/vi/VERIFICATION_LOG.md`.
- Ô `[ ]` không bấm được khi xem preview. Muốn tick thì sửa `[ ]` thành `[x]` trực tiếp trong file.
- CHK ghi cạnh tên module là ID checklist trong `TASK_ANALYSIS.md`.
- Quy ước code:
  - chỉ dùng tiếng Anh;
  - không `throw`, `assert`, `abort`;
  - hàm có thể lỗi trả `ErrorCode`, kết quả qua tham số out, lời nhắn qua `SetError` (module `core/Error`);
  - một lệnh một dòng (`.clang-format`).
- Sơ đồ UML của các module: `docs/vi/UML.md`.

> **Lịch sử.** Kế hoạch của thiết kế trước đã được thay thế (CHG-19 → CHG-31). Nội dung cũ còn trong lịch sử git của file này và trong `docs/vi/VERIFICATION_LOG.md`.

---

## 1. Bản đồ tổng quát

### 1.1. Các project và module

```text
MiniWinrar.sln
│
├── zlib  (static lib)  ← external\zlib-1.3.1
│
└── MiniWinrar   (C++14, /W4 /utf-8, exe; link zlib.lib, bcrypt.lib, crypt32.lib)
    ├── core/                    chỉ C++ chuẩn, không biết Windows / zlib
    │   ├── Error                ErrorCode, SetError, LastErrorMessage (lời nhắn mặc định / tùy chỉnh)
    │   ├── Bytes                ByteView, MutableByteView, SecretBytes, ByteWriter, ByteReader
    │   ├── Utf8, Time, KeyId    UTF-8 ↔ UTF-16, ngày giờ ISO, Key ID hex
    │   ├── Metadata             FileMetadata, FileType
    │   ├── FileSystem           IFileSystem, IReadStream, IWriteStream + ReadFull/ReadAll/WriteAll
    │   ├── Compression          ICompressionCodec, ICompressor, IDecompressor
    │   ├── Crypto               IRandom, ICipherSuite, IChunkCipher, IKeyFactory, IPublicKey, IPrivateKey
    │   ├── KeyStore             IKeyProvider, IKeyStore, KeyInfo
    │   ├── Components           AlgorithmRegistry (ID trong Header → brick), struct Components
    │   ├── FileFormat           Header + Entry record (build / parse)
    │   ├── Encryptor            EncryptToMwr: quét → wrap key → nén → mã hóa chunk → .tmp → rename
    │   └── Decryptor            DecryptMwr, ReadArchiveInfo, ValidateEntryPath
    ├── platform/windows/
    │   ├── WinHandles.h         UniqueHandle<Traits> (RAII cho HANDLE, CNG handle)
    │   └── WinError             GetLastError / NTSTATUS → ErrorCode + lời nhắn
    ├── bricks/
    │   ├── win32fs              Win32FileSystem (file, thư mục, thời gian, tên hợp lệ)
    │   ├── cng                  CngRandom, CngAesCbcHmacSuite (SymAlgo 2), CngRsaKeyFactory (KeyWrapAlgo 1)
    │   ├── zlib                 DeflateCodec (CompressionAlgo 2)
    │   ├── store                StoreCodec (CompressionAlgo 0, không nén)
    │   └── folderkeystore       FolderKeyStore (mỗi key một thư mục)
    └── app/main.cpp             lắp ráp brick, dòng lệnh, mã thoát

tools/check_dependencies.py      kiểm tra tầng nào được #include tầng nào
```

### 1.2. Luồng dữ liệu

```text
 ENCRYPT  (MiniWinrar encrypt)                                     DECRYPT  (MiniWinrar decrypt)
 ──────────────────────                                     ──────────────────────
 file / folder                                              file.mwr
   │ ScanInput (pre-order, bỏ qua link) + IFileSystem::Stat   │ PeekHeaderSize → ParseHeader → HeaderInfo
   │ IKeyProvider::LoadPublic(key_id)                         │ AlgorithmRegistry::Find* (3 byte ID)
   │ IRandom::Fill(session_key 64 byte)                       │ IKeyProvider::LoadPrivate → IPrivateKey::Unwrap
   │ IPublicKey::Wrap → HeaderInfo::enc_session_key           │ ICipherSuite::CreateCipher(session_key, raw_header)
   │ BuildHeader                                              ▼
   ▼                                                        ChunkReader::Next  (IChunkCipher::Open: kiểm MAC → giải mã)
 [Entry][Data][Entry][Data]...                                │ PlainReader::Read (IDecompressor::Decompress)
   │ ICompressor::Feed / Finish  ("solid")                    │ ParseEntryRecord → ValidateEntryPath
   │ ChunkWriter::Append / Finish                             │ ghi vào thư mục staging ẩn (StagingGuard)
   │ IChunkCipher::Seal (AES-256-CBC + HMAC-SHA256)           ▼
   ▼                                                        MoveIntoPlace → SetTimes
 output.mwr.tmp ─ MoveReplace ─► output.mwr  ─────────────►  thư mục đích
```

### 1.3. Lộ trình

| Mốc | Nội dung | Module | Checkpoint | Xong |
| --- | --- | --- | --- | --- |
| M0 | Toolchain, đặc tả định dạng | `MiniWinrar.sln`, `docs/vi/FORMAT_SPEC.md` | CP-01 | [x] |
| M1 | Nền tảng lõi: lỗi, byte, chuỗi, định dạng | `core/Error`, `Bytes`, `Utf8`, `Time`, `KeyId`, `Metadata`, `FileFormat` | CP-04 | [x] |
| M2 | Interface + brick Windows | `core/*.h` (interface), `platform/windows`, `bricks/win32fs`, `bricks/cng` | CP-03 | [x] |
| M3 | Nén + kho key | `bricks/zlib`, `bricks/store`, `bricks/folderkeystore` | CP-02 | [x] |
| M4 | Mã hóa | `core/Components`, `core/Encryptor` | CP-04, CP-08 | [x] |
| M5 | Giải mã | `core/Decryptor` | CP-05, CP-06, CP-07 | [x] |
| M6 | Dòng lệnh, xác minh, tài liệu | `app/main.cpp`, `tools/`, `README.md`, `docs/` | CP-09 | [x] |

---

## 2. M0 — Toolchain và đặc tả (CHK-01 → CHK-05, CHK-10)

| ✔ | Việc | Xong khi |
| --- | --- | --- |
| [x] | Visual Studio 2022, toolset v143, `external\zlib-1.3.1` | Mở `MiniWinrar.sln` thấy 2 project `zlib`, `MiniWinrar` |
| [x] | `zlib.vcxproj` (static lib) + `MiniWinrar.vcxproj` (`LanguageStandard = stdcpp14`, `/W4`) | Build x64/x86 × Release/Debug: 0 warning, 0 error |
| [x] | `docs/vi/FORMAT_SPEC.md` (FormatVersion 2): Header, chunk Encrypt-then-MAC, Entry record, Key ID | Đọc đối chiếu đề bài không thiếu trường |
| [x] | `.clang-format` | `clang-format --dry-run` trên `MiniWinrar/` không báo gì |

- [x] **CP-01:** đặc tả có đủ trường đề bài yêu cầu, kèm offset, kích thước, kiểu và byte order.

---

## 3. M1 — Nền tảng lõi (CHK-17)

### `core/Error.h/.cpp`

| ✔ | Function | Việc cần làm | Xong khi |
| --- | --- | --- | --- |
| [x] | `enum class ErrorCode : std::uint8_t` | 9 mã: `kOk` → `kInternalError` | `app/main.cpp` `ExitCodeOf` phủ mọi mã |
| [x] | `const char* DefaultErrorMessage(ErrorCode code) noexcept` | Lời nhắn mặc định tiếng Anh | Mỗi mã có một chuỗi |
| [x] | `ErrorCode SetError(ErrorCode code)` / `SetError(ErrorCode code, std::string message)` | Ghi lỗi vào biến `thread_local`, trả lại `code` | `return SetError(...)` dùng được trong một dòng |
| [x] | `std::string LastErrorMessage()`, `ErrorCode LastErrorCode() noexcept`, `void ClearError() noexcept` | Lời nhắn riêng nếu có, không thì lời nhắn mặc định | `MiniWinrar decrypt` file hỏng in đúng lời nhắn (VERIFICATION_LOG §16) |

### `core/Bytes.h/.cpp`

| ✔ | Function | Việc cần làm | Xong khi |
| --- | --- | --- | --- |
| [x] | `template <typename T> class BasicByteView` (`ByteView`, `MutableByteView`) | Thay `std::span` (C++14) | Build C++14 không lỗi |
| [x] | `void SecureZero(MutableByteView bytes) noexcept`, `bool ConstantTimeEquals(ByteView a, ByteView b) noexcept` | Ghi đè qua con trỏ `volatile`; so sánh không dừng sớm | Dùng trong `SecretBytes`, kiểm MAC |
| [x] | `class SecretBytes` (move-only) | Tự xóa khi hủy | Session key, PEM private key đều nằm trong `SecretBytes` |
| [x] | `class ByteWriter` / `class ByteReader` | Little-endian; reader có cờ `ok()` dính | Header parse đúng file `.mwr` cũ |

### `core/Utf8`, `core/Time`, `core/KeyId`, `core/Metadata.h`

| ✔ | Function | Việc cần làm | Xong khi |
| --- | --- | --- | --- |
| [x] | `std::string ToUtf8(const std::wstring& text)`, `std::wstring FromUtf8(const std::string& text)` | Có cặp surrogate | Tên `😀`, `中文`, `𝄞` round-trip đúng |
| [x] | `ErrorCode FromUtf8Strict(const std::string& text, std::wstring& out)` | Từ chối UTF-8 sai | Path trong entry bị sửa → `kInvalidData` |
| [x] | `std::string FormatIsoUtc(std::int64_t unix_ms)`, `std::string NowUtcText()` | Tự tính lịch (civil-from-days) | 9/9 mốc khớp kết quả đối chiếu (2000-02-29, 2100-03-01, 9999-12-31) |
| [x] | `std::string ToHex(ByteView bytes)`, `bool IsValidKeyIdHex(const std::string& text) noexcept`, `ErrorCode NormalizeKeyIdHex(const std::string& text, std::string& out)` | Key ID 32 ký tự hex thường | `MiniWinrar keys export 123` → exit 1 |
| [x] | `struct FileMetadata`, `enum class FileType`, `kAttributeHidden` | atime/ctime/mtime, type, size, path, extension; `kAttributeHidden` chỉ dùng cho thư mục staging | — |

### `core/FileFormat.h/.cpp`

| ✔ | Function | Việc cần làm | Xong khi |
| --- | --- | --- | --- |
| [x] | `ErrorCode BuildHeader(const HeaderInfo& header, std::vector<std::uint8_t>& out)` | 50 + N byte, little-endian | `Format-Hex`: `MINIWRAR`, version 2 |
| [x] | `ErrorCode PeekHeaderSize(ByteView prefix, std::uint16_t& header_size)`, `ErrorCode ParseHeader(ByteView bytes, HeaderInfo& out)` | Kiểm signature, version, kích thước | `sig.mwr` → exit 2, `version.mwr` → exit 2 |
| [x] | `ErrorCode BuildEntryRecord(const FileMetadata& meta, std::vector<std::uint8_t>& out)`, `ErrorCode ParseEntryRecord(ByteView body, FileMetadata& out)` | EntryVersion 2: path UTF-8 + extension + 3 thời gian (atime, ctime, mtime); đọc được cả EntryVersion 1 | `MiniWinrar info --verbose` in đúng các trường |

- [x] **CP-04:** cấu trúc nhị phân `.mwr` khớp đặc tả (`MiniWinrar info`, `Format-Hex`).

---

## 4. M2 — Interface và brick Windows (CHK-12, CHK-13, CHK-15, CHK-16)

### Interface trong `core/` (chỉ khai báo)

| ✔ | Interface | Hàm chính | Xong khi |
| --- | --- | --- | --- |
| [x] | `IFileSystem` (`core/FileSystem.h`) | `ErrorCode Stat(const std::wstring& path, FileMetadata& out) const`, `ErrorCode OpenRead(const std::wstring& path, std::unique_ptr<IReadStream>& out) const`, `ErrorCode Create(const std::wstring& path, CreateMode mode, std::unique_ptr<IWriteStream>& out) const`, `ErrorCode MoveReplace(...) const` | `python tools/check_dependencies.py MiniWinrar`: 0 vi phạm |
| [x] | `IRandom`, `ICipherSuite`, `IChunkCipher`, `IKeyFactory`, `IPublicKey`, `IPrivateKey` (`core/Crypto.h`) | `ErrorCode Seal(std::uint64_t index, bool is_final, ByteView plaintext, SealedChunk& out)`, `ErrorCode Open(...) const`, `ErrorCode Wrap(ByteView secret, std::vector<std::uint8_t>& wrapped) const`, `ErrorCode Unwrap(ByteView wrapped, SecretBytes& secret) const` | như trên |
| [x] | `ICompressionCodec`, `ICompressor`, `IDecompressor` (`core/Compression.h`) | `ErrorCode Feed(ByteView input, std::vector<std::uint8_t>& output)`, `ErrorCode Decompress(ByteView& input, MutableByteView output, std::size_t& produced)` | như trên |
| [x] | `IKeyProvider`, `IKeyStore` (`core/KeyStore.h`) | `ErrorCode LoadPublic(const std::string& key_id_hex, std::unique_ptr<IPublicKey>& out) const`, `ErrorCode LoadPrivate(const KeyId& key_id, std::unique_ptr<IPrivateKey>& out) const` | như trên |

### `platform/windows/WinHandles.h`, `WinError.h/.cpp`

| ✔ | Function | Việc cần làm | Xong khi |
| --- | --- | --- | --- |
| [x] | `template <typename Traits> class UniqueHandle` + `UniqueFile`, `UniqueFind`, `UniqueAlgorithm`, `UniqueKey`, `UniqueHash`, `UniqueLocalMemory` | RAII, move-only | Không còn `CloseHandle` / `BCryptDestroyKey` gọi tay |
| [x] | `ErrorCode SetWin32Error(ErrorCode code, const std::string& context, unsigned long error)` | Thêm text của `FormatMessageW` | `encrypt nothere.txt` → "Win32 error 2: The system cannot find the file specified.", exit 3 |
| [x] | `ErrorCode SetNtStatusError(const std::string& context, long nt_status)` | Lỗi CNG → `kCryptoFailure` | — |

### `bricks/win32fs/Win32FileSystem`

| ✔ | Function | Việc cần làm | Xong khi |
| --- | --- | --- | --- |
| [x] | `ErrorCode Stat(const std::wstring& path, FileMetadata& out) const` | `GetFileInformationByHandleEx`, FILETIME → Unix ms, nhận diện reparse point | **CP-03** |
| [x] | `ErrorCode List(...)`, `OpenRead(...)`, `Create(...)` | Stream nội bộ `Win32ReadStream` / `Win32WriteStream` | Round-trip 57/57 |
| [x] | `bool IsValidName(const std::wstring& name) const`, `bool SameName(...) const` | Ký tự cấm, tên thiết bị (`CON`, `NUL`…), so sánh không phân biệt hoa thường | `verify/v3/paths/*.mwr` → exit 2 |
| [x] | `ErrorCode SetTimes(...)`, `ErrorCode SetAttributes(...)`, `void RemoveTree(...) const noexcept` | `RemoveTree` không gọi `SetError` (code dọn dẹp) | **CP-07** |

### `bricks/cng/` — CngCommon, CngRandom, CngAesCbcHmac, CngRsa

| ✔ | Function | Việc cần làm | Xong khi |
| --- | --- | --- | --- |
| [x] | `ErrorCode SystemRandom(MutableByteView out)`, `ErrorCode Sha256(ByteView data, Sha256Digest& out)`, `ErrorCode OpenAlgorithm(LPCWSTR algorithm, ULONG flags, UniqueAlgorithm& out)` | Hàm CNG dùng chung | — |
| [x] | `CngRandom::Fill(MutableByteView out) const` | `BCryptGenRandom` | **CP-08** |
| [x] | `CngAesCbcHmacSuite::CreateCipher(ByteView session_key, ByteView header, std::unique_ptr<IChunkCipher>& out) const` | `AesCbcHmacCipher`: PKCS#7 + AES-256-CBC + HMAC-SHA256(header, index, isFinal, IV, ct) | Tamper chunk → exit 4 |
| [x] | `CngRsaKeyFactory::Generate(std::unique_ptr<IPrivateKey>& out) const` | RSA-3072, SPKI/PKCS#8 PEM | `MiniWinrar keygen` |
| [x] | `CngRsaKeyFactory::PublicFromPem(...)`, `PrivateFromPem(ByteView pem, ...)`, `CheckImport(...)` | PEM private key truyền dạng byte (không có bản sao `std::string`) | Import private key → exit 2 |
| [x] | `RsaPublicKey::Wrap(...)`, `RsaPrivateKey::Unwrap(...)` | OAEP-SHA256 | `enckey.mwr` → exit 4 |

---

## 5. M3 — Nén và kho key (CHK-07 → CHK-09, CHK-11, CHK-14)

### `bricks/zlib/DeflateCodec`, `bricks/store/StoreCodec`

| ✔ | Function | Việc cần làm | Xong khi |
| --- | --- | --- | --- |
| [x] | `DeflateCodec::CreateCompressor(std::unique_ptr<ICompressor>& out) const` | `deflateInit2(windowBits = -15)`; lỗi zlib → `SetZlibError` (kèm `zError`) | File tạo bằng phiên bản trước giải mã đúng |
| [x] | `DeflateCodec::CreateDecompressor(std::unique_ptr<IDecompressor>& out) const` | `inflate` vẫn được gọi khi buffer output đầy vừa khít (ISS-03) | Archive hợp lệ không còn bị báo "truncated" |
| [x] | `StoreCodec::CreateCompressor/CreateDecompressor` | Sao chép nguyên dữ liệu | `--compression none`: byte CompressionAlgo = 0, round-trip đúng |

### `bricks/folderkeystore/FolderKeyStore`

| ✔ | Function | Việc cần làm | Xong khi |
| --- | --- | --- | --- |
| [x] | `static ErrorCode Open(const std::wstring& root, const IFileSystem& fs, const IKeyFactory& factory, std::unique_ptr<FolderKeyStore>& out)` | Đường dẫn tuyệt đối; chỉ tạo thư mục khi ghi key | — |
| [x] | `ErrorCode Generate(const std::string& name, KeyInfo& out) const` | `public.pem`, `private.pem`, `key.info`; lỗi giữa chừng thì xóa thư mục | `MiniWinrar keygen --name ...` |
| [x] | `ErrorCode List(std::vector<KeyInfo>& out) const` | Kiểm Key ID khớp tên thư mục | Keystore của phiên bản trước đọc được 2 key |
| [x] | `ImportPublic(...)`, `ExportPublic(...)`, `Delete(...)` | Import trùng → lỗi; import private key → lỗi | Kịch bản §15 VERIFICATION_LOG |
| [x] | `LoadPublic(...)`, `LoadPrivate(...)` | Private key phải khớp Key ID | Kho chỉ có public key → exit 3 |

- [x] **CP-02:** Key ID tính bằng `MiniWinrar` trùng với Key ID trong keystore và file `.mwr` của bản cũ.

---

## 6. M4 — Mã hóa (CHK-15, CHK-16, CHK-18)

### `core/Components.h/.cpp`

| ✔ | Function | Việc cần làm | Xong khi |
| --- | --- | --- | --- |
| [x] | `ErrorCode AlgorithmRegistry::Add(const ICompressionCodec& codec)` (+ 2 overload) | Trùng ID hoặc tên → `kInvalidArgument` | `MiniWinrar version` liệt kê đủ brick |
| [x] | `FindCompression(std::uint8_t id) const noexcept`, `FindCipher(...)`, `FindKeyWrap(...)`, `FindCompression(const std::string& name)` | Trả `nullptr` khi không có | Header có ID lạ → "Unsupported ...", exit 2 |

### `core/Encryptor.h/.cpp`

| ✔ | Function | Việc cần làm | Xong khi |
| --- | --- | --- | --- |
| [x] | `ErrorCode ScanInput(const IFileSystem& fs, const std::wstring& input, ScanResult& result)` | Pre-order, bỏ qua link và báo trong `skipped` | Folder có junction: link bị bỏ qua |
| [x] | `class ChunkWriter` — `ErrorCode Append(ByteView data)`, `ErrorCode Finish()` | Luôn giữ ≥ 1 byte cho chunk cuối (`is_final`) | `drop-last-chunk.mwr` → exit 4 |
| [x] | `class TempFileGuard` | Xóa `.tmp` nếu không `Keep()` | Lỗi giữa chừng không để lại file |
| [x] | `ErrorCode EncryptToMwr(const Components& parts, const EncryptSettings& settings, const std::wstring& input, const std::wstring& output, const std::string& key_id_hex, EncryptResult& result)` | Session key mới trong `SecretBytes`; ghi `.tmp` → `MoveReplace` | **CP-08:** mã hóa 2 lần → `EncSessionKey` khác nhau |

---

## 7. M5 — Giải mã (CHK-19 → CHK-23)

### `core/Decryptor.h/.cpp`

| ✔ | Function | Việc cần làm | Xong khi |
| --- | --- | --- | --- |
| [x] | `OpenArchive(...)`, `ResolveAlgorithms(...)` (nội bộ) | Đọc header, tìm brick theo ID, kiểm ChunkSize | `sig`, `version`, `truncated` → exit 2 |
| [x] | `UnwrapSessionKey(...)` (nội bộ) | Private key theo Key ID; kiểm KeyWrapAlgo; session key đúng độ dài | `keyid.mwr` → exit 3, `enckey.mwr` → exit 4 |
| [x] | `class ChunkReader` — `ErrorCode Next(std::vector<std::uint8_t>& plaintext, bool& has_chunk)` | Kiểm MAC trước khi giải mã; cờ `is_final` theo vị trí cuối file | `chunk0-ct`, `chunk0-iv`, `last-mac`, `appended` → exit 4 |
| [x] | `class PlainReader` — `ErrorCode Read(MutableByteView out, std::size_t& bytes_read)` | Giải nén theo dòng | Round-trip `big.bin` khớp |
| [x] | `ErrorCode ValidateEntryPath(const IFileSystem& fs, const HeaderInfo& header, const FileMetadata& meta, std::uint32_t index, std::wstring& top_name, std::wstring& relative)` | Chặn `..`, tên thiết bị, entry ngoài thư mục gốc | 12 archive độc hại → exit 2, archive hợp lệ → exit 0; thư mục đích chỉ có `root` |
| [x] | `class StagingGuard`, `MoveIntoPlace(...)` (nội bộ) | Ghi vào staging ẩn; `--overwrite` có rollback; giữ lời nhắn lỗi khi rollback | Thư mục tamper rỗng sau 11 trường hợp |
| [x] | `ErrorCode DecryptMwr(const Components& parts, const std::wstring& mwr_path, const std::wstring& out_dir, bool overwrite, ExtractResult& result)` | Khôi phục mtime/atime (thư mục sâu nhất trước); lỗi nhỏ → `warnings` | **CP-07** |
| [x] | `ErrorCode ReadArchiveInfo(const Components& parts, const std::wstring& mwr_path, ArchiveInfo& info)` | Liệt kê entry nếu có private key | `MiniWinrar info --verbose` |

- [x] **CP-05:** round-trip giữ nguyên nội dung (57/57 × 4 bản build, VERIFICATION_LOG §16).
- [x] **CP-06:** từ chối file sai key / bị sửa / bị cắt cụt / sai signature, không để lại file.
- [x] **CP-07:** mtime và atime được khôi phục.

---

## 8. M6 — Dòng lệnh, xác minh, tài liệu (CHK-24 → CHK-27)

### `app/main.cpp`

| ✔ | Function | Việc cần làm | Xong khi |
| --- | --- | --- | --- |
| [x] | `struct Bricks`, `mwr::ErrorCode Assemble(Bricks& b)` | Composition root: tạo brick, đăng ký thuật toán | `MiniWinrar version` |
| [x] | `static mwr::ErrorCode Options::Parse(int argc, wchar_t* argv[], int first, Options& out)` | Flag lạ / thiếu giá trị → usage | `encrypt x --bogus` → exit 1 |
| [x] | `mwr::ErrorCode OpenKeyStore(const Bricks& b, const Options& options, std::unique_ptr<FolderKeyStore>& out)` | `--keystore`, `MWR_KEYSTORE`, `%APPDATA%` | — |
| [x] | `CmdKeygen`, `CmdKeys`, `CmdEncrypt`, `CmdDecrypt`, `CmdInfo`, `CmdVersion` | Mỗi lệnh in tóm tắt | README → Cách dùng |
| [x] | `int Fail(mwr::ErrorCode code)`, `int ExitCodeOf(mwr::ErrorCode code)` | In `LastErrorMessage()`; mã thoát 0 – 6 | Bảng mã thoát trong README |

### Xác minh và tài liệu

| ✔ | Việc | Xong khi |
| --- | --- | --- |
| [x] | Ma trận 57 kiểm tra × 4 bản build (round-trip, tamper, path, cross-build) | VERIFICATION_LOG §16: `pass=57 fail=0` × 4 |
| [x] | `tools/check_dependencies.py`, `check_doc_comments.py`, `clang-format --dry-run` | 0 vi phạm, 300/300 doc comment, 0 cảnh báo |
| [x] | `README.md`, `docs/vi/FORMAT_SPEC.md`, `DESIGN_RATIONALE.md`, `GLOSSARY.md`, `UML.md` | Tên hàm / file trong tài liệu khớp code |

- [x] **CP-09:** README đủ để build và chạy lại từ thư mục sạch.
- [ ] Người dùng nghiệm thu DEL-01 → DEL-05 (CLO-04) → Task `Completed`.
