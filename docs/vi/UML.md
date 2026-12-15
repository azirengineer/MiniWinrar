# Sơ đồ UML của `MiniWinrar`

[English](../en/UML.md) · Tiếng Việt · [Mục lục tài liệu](../README.md)

Tài liệu này vẽ lại code trong `MiniWinrar/` bằng UML (Unified Modeling Language: ngôn ngữ mô hình hóa thống nhất). Sơ đồ viết bằng [Mermaid](https://mermaid.js.org/), GitHub và VS Code (extension Markdown Preview Mermaid) hiển thị trực tiếp.

Sơ đồ khớp với code tại thời điểm TASK_ANALYSIS v2.1 (C++14, `ErrorCode` + module `core/Error`). Kiểu dữ liệu được viết gọn: `wstring` là `std::wstring`, `unique_ptr~T~` là `std::unique_ptr<T>`, `&` là tham chiếu. Tham số out đặt cuối danh sách tham số.

## Mục lục

1. [Ký hiệu UML dùng trong tài liệu](#1-ký-hiệu-uml-dùng-trong-tài-liệu)
2. [Sơ đồ gói: các tầng và hướng phụ thuộc](#2-sơ-đồ-gói-các-tầng-và-hướng-phụ-thuộc)
3. [Sơ đồ thành phần: lắp ráp ở `app/main.cpp`](#3-sơ-đồ-thành-phần-lắp-ráp-ở-appmaincpp)
4. [Sơ đồ lớp](#4-sơ-đồ-lớp)
   - 4.1 [File system](#41-file-system)
   - 4.2 [Nén](#42-nén)
   - 4.3 [Mật mã và key](#43-mật-mã-và-key)
   - 4.4 [Kho key](#44-kho-key)
   - 4.5 [Bảng đăng ký thuật toán và `Components`](#45-bảng-đăng-ký-thuật-toán-và-components)
   - 4.6 [Cấu trúc dữ liệu](#46-cấu-trúc-dữ-liệu)
   - 4.7 [Pipeline mã hóa / giải mã (lớp nội bộ)](#47-pipeline-mã-hóa--giải-mã-lớp-nội-bộ)
   - 4.8 [Module lỗi và bộ dịch lỗi](#48-module-lỗi-và-bộ-dịch-lỗi)
   - 4.9 [Tiện ích: byte view, secret, RAII handle](#49-tiện-ích-byte-view-secret-raii-handle)
5. [Sơ đồ tuần tự](#5-sơ-đồ-tuần-tự)
   - 5.1 [`MiniWinrar encrypt`](#51-miniwinrar-encrypt)
   - 5.2 [`MiniWinrar decrypt`](#52-miniwinrar-decrypt)
   - 5.3 [Một lỗi đi từ thư viện ngoài tới mã thoát](#53-một-lỗi-đi-từ-thư-viện-ngoài-tới-mã-thoát)
6. [Sơ đồ hoạt động: kiểm tra một entry khi giải mã](#6-sơ-đồ-hoạt-động-kiểm-tra-một-entry-khi-giải-mã)
7. [Sơ đồ trạng thái](#7-sơ-đồ-trạng-thái)
   - 7.1 [`ChunkWriter`](#71-chunkwriter)
   - 7.2 [File đầu ra khi mã hóa và giải mã](#72-file-đầu-ra-khi-mã-hóa-và-giải-mã)
8. [Bảng tra: sơ đồ ↔ file code](#8-bảng-tra-sơ-đồ--file-code)

---

## 1. Ký hiệu UML dùng trong tài liệu

| Ký hiệu | Tên UML | Nghĩa trong code C++ |
| --- | --- | --- |
| `<<interface>>` | Interface (giao diện) | Lớp chỉ có hàm `virtual ... = 0`, ví dụ `IFileSystem` |
| `A ..\|> B` (mũi tên rỗng, nét đứt) | Realization (hiện thực hóa) | `class A : public B` với `B` là interface |
| `A --\|> B` (mũi tên rỗng, nét liền) | Generalization (kế thừa) | `class A : public B` với `B` là lớp thường hoặc interface mở rộng |
| `A *-- B` (thoi đặc) | Composition (hợp thành) | `A` chứa `B` làm thành viên; `B` sống chết cùng `A` |
| `A o-- B` (thoi rỗng) | Aggregation (kết tập) | `A` giữ con trỏ / tham chiếu tới `B` nhưng không sở hữu |
| `A ..> B` (mũi tên nét đứt) | Dependency (phụ thuộc) | `A` dùng `B` (tham số, biến cục bộ, tạo ra `B`) |
| `+` / `-` | Visibility | `public` / `private` |
| `<<struct>>`, `<<enum>>` | Stereotype | Ghi chú loại kiểu dữ liệu |
| Lifeline, message | Sơ đồ tuần tự | Mỗi cột là một đối tượng; mũi tên là một lời gọi hàm, theo thứ tự thời gian từ trên xuống |

---

## 2. Sơ đồ gói: các tầng và hướng phụ thuộc

Mũi tên `A --> B` nghĩa là "A được phép `#include` B". Không được include gì khác.

```mermaid
flowchart TB
    subgraph APP["app/"]
        MAIN["main.cpp<br/>composition root"]
    end
    subgraph BRICKS["bricks/"]
        WFS["win32fs"]
        CNG["cng"]
        ZL["zlib"]
        ST["store"]
        FKS["folderkeystore"]
    end
    subgraph PLATFORM["platform/windows/"]
        WH["WinHandles.h"]
        WE["WinError"]
    end
    subgraph CORE["core/ (chỉ C++ chuẩn)"]
        IF["Interface<br/>FileSystem, Compression, Crypto, KeyStore"]
        PIPE["Pipeline<br/>Encryptor, Decryptor, FileFormat"]
        UTIL["Tiện ích<br/>Error, Bytes, Utf8, Time, KeyId, Metadata, Components"]
    end
    SDK[["Windows SDK<br/>Win32, CNG bcrypt, crypt32"]]
    ZLIB[["zlib"]]

    MAIN --> BRICKS
    MAIN --> CORE
    WFS --> PLATFORM
    CNG --> PLATFORM
    WFS --> CORE
    CNG --> CORE
    ZL --> CORE
    ST --> CORE
    FKS --> CORE
    PLATFORM --> CORE
    PLATFORM --> SDK
    ZL --> ZLIB
    PIPE --> IF
    PIPE --> UTIL
    IF --> UTIL
```

| Gói | Được `#include` | Không được `#include` |
| --- | --- | --- |
| `core/` | thư viện chuẩn C++, `core/` | `windows.h`, `zlib.h`, mọi brick |
| `platform/windows/` | `core/`, Windows SDK | brick |
| `bricks/win32fs`, `bricks/cng` | `core/`, `platform/windows/` | brick khác, `zlib.h` |
| `bricks/zlib` | `core/`, `zlib.h` | Windows SDK, brick khác |
| `bricks/store`, `bricks/folderkeystore` | chỉ `core/` | mọi thứ khác |
| `app/` | tất cả | — |

---

## 3. Sơ đồ thành phần: lắp ráp ở `app/main.cpp`

`struct Bricks` chứa (composition) mọi viên gạch. `Assemble()` đăng ký các thuật toán vào `AlgorithmRegistry`. Mỗi lệnh tạo một `FolderKeyStore` rồi gom tham chiếu vào `Components` để truyền cho pipeline. Pipeline chỉ thấy interface.

```mermaid
classDiagram
    direction LR
    class Bricks {
        <<struct>>
        +Win32FileSystem fs
        +CngRandom random
        +CngAesCbcHmacSuite aes
        +CngRsaKeyFactory rsa
        +DeflateCodec deflate
        +StoreCodec store
        +AlgorithmRegistry algorithms
    }
    class Components {
        <<struct>>
        +IFileSystem& fs
        +IRandom& random
        +IKeyProvider& keys
        +AlgorithmRegistry& algorithms
    }
    class EncryptSettings {
        <<struct>>
        +ICompressionCodec& compression
        +ICipherSuite& cipher
        +uint32 chunk_size
        +EncryptSettings(ICompressionCodec& compression, ICipherSuite& cipher, uint32 chunk_size)
    }
    class FolderKeyStore
    class main_cpp {
        <<module>>
        +wmain(argc, argv) int
        -Assemble(Bricks&) ErrorCode
        -OpenKeyStore(Bricks&, Options&, unique_ptr~FolderKeyStore~& out) ErrorCode
        -CmdKeygen() int
        -CmdKeys() int
        -CmdEncrypt() int
        -CmdDecrypt() int
        -CmdInfo() int
        -CmdVersion() int
        -Fail(ErrorCode) int
        -ExitCodeOf(ErrorCode) int
    }
    class Options {
        +Parse(argc, argv, first, Options& out)$ ErrorCode
        +Positional(i) wstring
        +Get(flag) wstring
        +Has(flag) bool
    }

    main_cpp *-- Bricks : static, sống tới khi thoát
    main_cpp ..> Options
    main_cpp ..> FolderKeyStore : tạo mỗi lệnh
    main_cpp ..> Components : tạo
    main_cpp ..> EncryptSettings : tạo
    Components o-- FolderKeyStore : keys
    Components o-- Bricks : fs, random, algorithms
    main_cpp ..> Encryptor : EncryptToMwr()
    main_cpp ..> Decryptor : DecryptMwr(), ReadArchiveInfo()
    class Encryptor {
        <<module>>
    }
    class Decryptor {
        <<module>>
    }
```

---

## 4. Sơ đồ lớp

### 4.1. File system

`Win32FileSystem` là viên gạch duy nhất gọi Win32 API cho file. Stream đọc/ghi là lớp nội bộ trong `Win32FileSystem.cpp`; bên ngoài chỉ thấy `IReadStream` / `IWriteStream` qua `unique_ptr`.

```mermaid
classDiagram
    class IFileSystem {
        <<interface>>
        +FullPath(wstring path, wstring& out) ErrorCode
        +Join(wstring dir, wstring name) wstring
        +ParentDirectory(wstring path) wstring
        +FileName(wstring path) wstring
        +IsValidName(wstring name) bool
        +SameName(wstring a, wstring b) bool
        +Exists(wstring path) bool
        +Stat(wstring path, FileMetadata& out) ErrorCode
        +List(wstring dir, vector~DirectoryEntry~& out) ErrorCode
        +OpenRead(wstring path, unique_ptr~IReadStream~& out) ErrorCode
        +Create(wstring path, CreateMode mode, unique_ptr~IWriteStream~& out) ErrorCode
        +EnsureDirectory(wstring path) ErrorCode
        +EnsureDirectoryTree(wstring path) ErrorCode
        +Move(wstring from, wstring to) ErrorCode
        +MoveReplace(wstring from, wstring to) ErrorCode
        +RemoveFile(wstring path) void
        +RemoveTree(wstring path) void
        +SetTimes(wstring path, FileMetadata meta) ErrorCode
        +SetAttributes(wstring path, uint32 attributes) ErrorCode
    }
    class IReadStream {
        <<interface>>
        +Read(MutableByteView buffer, size_t& bytes_read) ErrorCode
        +Size(uint64& size) ErrorCode
    }
    class IWriteStream {
        <<interface>>
        +Write(ByteView data) ErrorCode
        +Close() ErrorCode
    }
    class CreateMode {
        <<enum>>
        kNew
        kReplace
    }
    class DirectoryEntry {
        <<struct>>
        +wstring name
        +bool is_directory
    }
    class FileSystemHelpers {
        <<free functions>>
        +ReadFull(IReadStream&, MutableByteView, size_t& bytes_read) ErrorCode
        +ReadAll(IFileSystem&, wstring path, uint64 max, vector~uint8~& out) ErrorCode
        +WriteAll(IFileSystem&, wstring path, ByteView data) ErrorCode
    }
    class Win32FileSystem {
        <<brick win32fs>>
    }
    class Win32ReadStream {
        -UniqueFile handle_
    }
    class Win32WriteStream {
        -UniqueFile handle_
    }

    Win32FileSystem ..|> IFileSystem
    Win32ReadStream ..|> IReadStream
    Win32WriteStream ..|> IWriteStream
    Win32FileSystem ..> Win32ReadStream : OpenRead() tạo
    Win32FileSystem ..> Win32WriteStream : Create() tạo
    IFileSystem ..> CreateMode
    IFileSystem ..> DirectoryEntry
    IFileSystem ..> FileMetadata
    FileSystemHelpers ..> IFileSystem
    FileSystemHelpers ..> IReadStream
```

### 4.2. Nén

Mỗi codec (`ICompressionCodec`) là một factory: nó tạo ra một bộ nén hoặc giải nén mới cho từng file `.mwr`. `id()` là byte `CompressionAlgo` trong Header.

```mermaid
classDiagram
    class ICompressionCodec {
        <<interface>>
        +id() uint8
        +name() string
        +description() string
        +CreateCompressor(unique_ptr~ICompressor~& out) ErrorCode
        +CreateDecompressor(unique_ptr~IDecompressor~& out) ErrorCode
    }
    class ICompressor {
        <<interface>>
        +Feed(ByteView input, vector~uint8~& output) ErrorCode
        +Finish(vector~uint8~& output) ErrorCode
    }
    class IDecompressor {
        <<interface>>
        +Decompress(ByteView& input, MutableByteView output, size_t& produced) ErrorCode
        +finished() bool
        +Finish() ErrorCode
    }
    class DeflateCodec {
        <<brick zlib, id 2>>
        +kId = 2$
    }
    class DeflateCompressor {
        -z_stream stream_
        +Create(unique_ptr~ICompressor~& out)$ ErrorCode
    }
    class InflateDecompressor {
        -z_stream stream_
        +Create(unique_ptr~IDecompressor~& out)$ ErrorCode
    }
    class StoreCodec {
        <<brick store, id 0>>
        +kId = 0$
    }
    class StoreCompressor
    class StoreDecompressor

    DeflateCodec ..|> ICompressionCodec
    StoreCodec ..|> ICompressionCodec
    DeflateCompressor ..|> ICompressor
    StoreCompressor ..|> ICompressor
    InflateDecompressor ..|> IDecompressor
    StoreDecompressor ..|> IDecompressor
    DeflateCodec ..> DeflateCompressor : tạo
    DeflateCodec ..> InflateDecompressor : tạo
    StoreCodec ..> StoreCompressor : tạo
    StoreCodec ..> StoreDecompressor : tạo
```

### 4.3. Mật mã và key

Có hai nhóm thuật toán:

- **Cipher suite**: mã hóa từng chunk bằng session key. `ICipherSuite` → `IChunkCipher`, `id()` = byte `SymAlgo`.
- **Key wrap**: dùng cặp RSA để bọc session key vào Header. `IKeyFactory` → `IPublicKey` / `IPrivateKey`, `id()` = byte `KeyWrapAlgo`.

```mermaid
classDiagram
    class IRandom {
        <<interface>>
        +Fill(MutableByteView out) ErrorCode
    }
    class ICipherSuite {
        <<interface>>
        +id() uint8
        +name() string
        +description() string
        +session_key_size() size_t
        +iv_size() size_t
        +tag_size() size_t
        +IsValidChunkSize(uint32) bool
        +IsValidCiphertextSize(uint32 size, uint32 chunk_size) bool
        +CreateCipher(ByteView session_key, ByteView header, unique_ptr~IChunkCipher~& out) ErrorCode
    }
    class IChunkCipher {
        <<interface>>
        +Seal(uint64 index, bool is_final, ByteView plaintext, SealedChunk& out) ErrorCode
        +Open(uint64 index, bool is_final, SealedChunk chunk, vector~uint8~& plaintext) ErrorCode
    }
    class SealedChunk {
        <<struct>>
        +vector~uint8~ iv
        +vector~uint8~ ciphertext
        +vector~uint8~ tag
    }
    class IKeyFactory {
        <<interface>>
        +id() uint8
        +name() string
        +description() string
        +Generate(unique_ptr~IPrivateKey~& out) ErrorCode
        +PublicFromPem(string pem, unique_ptr~IPublicKey~& out) ErrorCode
        +PrivateFromPem(ByteView pem, unique_ptr~IPrivateKey~& out) ErrorCode
        +CheckImport(IPublicKey key) ErrorCode
    }
    class IPublicKey {
        <<interface>>
        +wrap_algorithm() uint8
        +key_id() KeyId
        +description() string
        +ToPem(string& out) ErrorCode
        +Wrap(ByteView secret, vector~uint8~& wrapped) ErrorCode
    }
    class IPrivateKey {
        <<interface>>
        +public_key() IPublicKey&
        +ToPem(SecretBytes& out) ErrorCode
        +Unwrap(ByteView wrapped, SecretBytes& secret) ErrorCode
    }

    class CngRandom {
        <<brick cng>>
    }
    class CngAesCbcHmacSuite {
        <<brick cng, SymAlgo 2>>
        +kId = 2$
        +kEncKeySize = 32$
        +kMacKeySize = 32$
        +kBlockSize = 16$
        +kTagSize = 32$
    }
    class AesCbcHmacCipher {
        -UniqueAlgorithm aes_algorithm_
        -UniqueKey aes_key_
        -UniqueAlgorithm hmac_algorithm_
        -array~uint8~ mac_key_
        -vector~uint8~ header_
    }
    class CngRsaKeyFactory {
        <<brick cng, KeyWrapAlgo 1>>
        +kId = 1$
        +kMinBits = 2048$
        +kDefaultBits = 3072$
    }
    class RsaPublicKey {
        -UniqueKey key_
        -KeyId key_id_
        +FromSpkiDer(ByteView der, unique_ptr~RsaPublicKey~& out)$ ErrorCode
    }
    class RsaPrivateKey {
        -UniqueKey key_
        -RsaPublicKey public_key_
        +FromHandle(UniqueKey key, unique_ptr~IPrivateKey~& out)$ ErrorCode
    }

    CngRandom ..|> IRandom
    CngAesCbcHmacSuite ..|> ICipherSuite
    AesCbcHmacCipher ..|> IChunkCipher
    CngRsaKeyFactory ..|> IKeyFactory
    RsaPublicKey ..|> IPublicKey
    RsaPrivateKey ..|> IPrivateKey
    RsaPrivateKey *-- RsaPublicKey
    ICipherSuite ..> IChunkCipher : tạo
    IChunkCipher ..> SealedChunk
    IKeyFactory ..> IPublicKey : tạo
    IKeyFactory ..> IPrivateKey : tạo
    CngAesCbcHmacSuite ..> AesCbcHmacCipher : tạo
    CngRsaKeyFactory ..> RsaPublicKey : tạo
    CngRsaKeyFactory ..> RsaPrivateKey : tạo
```

Ghi chú:
- `AesCbcHmacCipher` tách session key 64 byte thành EncKey (AES-256) và MacKey (HMAC-SHA256). MAC phủ cả Header, số thứ tự chunk và cờ chunk cuối, nên chunk bị đổi chỗ hoặc cắt cụt đều bị phát hiện.
- Các hàm CNG dùng chung (`OpenAlgorithm`, `SystemRandom`, `Sha256`, `CheckLength`) nằm trong `bricks/cng/CngCommon`.

### 4.4. Kho key

Pipeline chỉ cần **lấy** key, nên chỉ phụ thuộc `IKeyProvider`. Các lệnh `MiniWinrar keys ...` cần thêm thao tác quản lý, nên dùng `IKeyStore`, interface mở rộng của `IKeyProvider`.

```mermaid
classDiagram
    class IKeyProvider {
        <<interface>>
        +LoadPublic(string key_id_hex, unique_ptr~IPublicKey~& out) ErrorCode
        +LoadPrivate(KeyId key_id, unique_ptr~IPrivateKey~& out) ErrorCode
    }
    class IKeyStore {
        <<interface>>
        +location() wstring
        +Generate(string name, KeyInfo& out) ErrorCode
        +ImportPublic(wstring pem_file, string name, KeyInfo& out) ErrorCode
        +ExportPublic(string key_id_hex, wstring out_dir, wstring& written_path) ErrorCode
        +Delete(string key_id_hex) ErrorCode
        +List(vector~KeyInfo~& out) ErrorCode
    }
    class FolderKeyStore {
        <<brick folderkeystore>>
        -wstring root_
        -IFileSystem* fs_
        -IKeyFactory* factory_
        +Open(wstring root, IFileSystem& fs, IKeyFactory& factory, unique_ptr~FolderKeyStore~& out)$ ErrorCode
        -KeyDir(string key_id_hex, wstring& out) ErrorCode
        -WriteKeyFolder(wstring dir, string public_pem, SecretBytes* private_pem, string info) ErrorCode
        -ReadText(wstring path, string& out) ErrorCode
    }
    class KeyInfo {
        <<struct>>
        +string id
        +string name
        +string algorithm
        +string created
        +bool has_private
    }

    IKeyStore --|> IKeyProvider
    FolderKeyStore ..|> IKeyStore
    FolderKeyStore o-- IFileSystem : fs_
    FolderKeyStore o-- IKeyFactory : factory_
    IKeyStore ..> KeyInfo
```

Trên đĩa, mỗi key là một thư mục: `<root>\<keyid>\public.pem`, `private.pem` (chỉ có với cặp key của mình) và `key.info`.

### 4.5. Bảng đăng ký thuật toán và `Components`

`AlgorithmRegistry` giữ con trỏ (aggregation) tới các brick đã đăng ký. Khi giải mã, nó tra 3 byte ID trong Header để tìm brick tương ứng.

```mermaid
classDiagram
    class AlgorithmRegistry {
        -vector~ICompressionCodec*~ compressions_
        -vector~ICipherSuite*~ ciphers_
        -vector~IKeyFactory*~ key_wraps_
        +Add(ICompressionCodec&) ErrorCode
        +Add(ICipherSuite&) ErrorCode
        +Add(IKeyFactory&) ErrorCode
        +FindCompression(uint8 id) ICompressionCodec* (null nếu không có)
        +FindCompression(string name) ICompressionCodec* (null nếu không có)
        +FindCipher(uint8 id) ICipherSuite* (null nếu không có)
        +FindKeyWrap(uint8 id) IKeyFactory* (null nếu không có)
        +compressions() vector
        +ciphers() vector
        +key_wraps() vector
    }
    class Components {
        <<struct>>
        +IFileSystem& fs
        +IRandom& random
        +IKeyProvider& keys
        +AlgorithmRegistry& algorithms
    }
    AlgorithmRegistry o-- "0..*" ICompressionCodec
    AlgorithmRegistry o-- "0..*" ICipherSuite
    AlgorithmRegistry o-- "0..*" IKeyFactory
    Components o-- IFileSystem
    Components o-- IRandom
    Components o-- IKeyProvider
    Components o-- AlgorithmRegistry
```

`Add()` trả `kInvalidArgument` nếu một ID hoặc tên đã được đăng ký.

### 4.6. Cấu trúc dữ liệu

```mermaid
classDiagram
    class HeaderInfo {
        <<struct>>
        +uint8 sym_algo
        +uint8 key_wrap_algo
        +uint8 compression
        +uint8 archive_type
        +uint64 original_size
        +KeyId key_id
        +uint32 chunk_size
        +uint32 entry_count
        +vector~uint8~ enc_session_key
    }
    class FileMetadata {
        <<struct>>
        +int64 atime_ms
        +int64 ctime_ms
        +int64 mtime_ms
        +FileType file_type
        +uint64 size
        +string path
        +string extension
    }
    class FileType {
        <<enum>>
        kUnknown = 0
        kRegular = 1
        kDirectory = 2
        kSymlink = 3
    }
    class EncryptResult {
        <<struct>>
        +uint64 original_size
        +uint64 output_size
        +uint64 chunk_count
        +uint32 file_count
        +uint32 directory_count
        +vector~string~ skipped
        +string key_id_hex
    }
    class ExtractResult {
        <<struct>>
        +wstring output_path
        +HeaderInfo header
        +uint32 file_count
        +uint32 directory_count
        +uint64 bytes_written
        +uint64 chunk_count
        +vector~string~ warnings
    }
    class ArchiveInfo {
        <<struct>>
        +HeaderInfo header
        +vector~FileMetadata~ entries
        +string entries_error
    }
    class FileFormat {
        <<module>>
        +BuildHeader(HeaderInfo h, vector~uint8~& out) ErrorCode
        +ParseHeader(ByteView bytes, HeaderInfo& out) ErrorCode
        +PeekHeaderSize(ByteView prefix, uint16& header_size) ErrorCode
        +BuildEntryRecord(FileMetadata meta, vector~uint8~& out) ErrorCode
        +ParseEntryRecord(ByteView body, FileMetadata& out) ErrorCode
    }

    FileMetadata *-- FileType
    ExtractResult *-- HeaderInfo
    ArchiveInfo *-- HeaderInfo
    ArchiveInfo *-- "0..*" FileMetadata
    FileFormat ..> HeaderInfo : đọc / ghi
    FileFormat ..> FileMetadata : đọc / ghi
```

Bố cục byte của Header và entry record: xem `docs/vi/FORMAT_SPEC.md`.

### 4.7. Pipeline mã hóa / giải mã (lớp nội bộ)

Các lớp này chỉ được định nghĩa trong `Encryptor.cpp` / `Decryptor.cpp`, không có trong header nào, nên file khác không dùng được. Các hàm trợ giúp đi kèm được khai báo `static` (chỉ thấy được trong file đó). Bên ngoài chỉ thấy `EncryptToMwr`, `DecryptMwr`, `ReadArchiveInfo` và `ValidateEntryPath`.

```mermaid
classDiagram
    class Encryptor {
        <<module>>
        +EncryptToMwr(Components, EncryptSettings, wstring input, wstring output, string key_id_hex, EncryptResult& result) ErrorCode
        -ScanInput(IFileSystem&, wstring input, ScanResult& result) ErrorCode
        -WriteArchive(...) ErrorCode
        -StreamFileData(...) ErrorCode
        -CheckChunkSize(ICipherSuite&, uint32) ErrorCode
    }
    class ScanResult {
        <<struct>>
        +uint8 archive_type
        +vector~ArchiveEntry~ entries
        +vector~string~ skipped
    }
    class ArchiveEntry {
        <<struct>>
        +wstring source
        +FileMetadata meta
    }
    class ChunkWriter {
        -IWriteStream& out_
        -IChunkCipher& cipher_
        -uint32 chunk_size_
        -vector~uint8~ pending_
        -SealedChunk chunk_
        -uint64 index_
        -bool finished_
        +Append(ByteView data) ErrorCode
        +Finish() ErrorCode
        +chunk_count() uint64
        -Emit(ByteView plaintext, bool is_final) ErrorCode
    }
    class TempFileGuard {
        -IFileSystem& fs_
        -wstring path_
        -bool kept_
        +Keep() void
        +destructor() xóa file .tmp nếu chưa Keep()
    }

    class Decryptor {
        <<module>>
        +ReadArchiveInfo(Components, wstring path, ArchiveInfo& info) ErrorCode
        +DecryptMwr(Components, wstring path, wstring out_dir, bool overwrite, ExtractResult& result) ErrorCode
        +ValidateEntryPath(IFileSystem&, HeaderInfo, FileMetadata, uint32 index, wstring& top_name, wstring& relative) ErrorCode
        -OpenArchive(...) ErrorCode
        -UnwrapSessionKey(...) ErrorCode
        -ForEachEntry(...) ErrorCode
        -MoveIntoPlace(...) ErrorCode
    }
    class OpenedArchive {
        <<struct>>
        +unique_ptr~IReadStream~ file
        +uint64 file_size
        +vector~uint8~ raw_header
        +HeaderInfo header
        +ICipherSuite* cipher
        +ICompressionCodec* compression
    }
    class ChunkReader {
        -IReadStream& in_
        -IChunkCipher& cipher_
        -ICipherSuite& suite_
        -uint64 file_size_
        -uint64 offset_
        -uint32 chunk_size_
        -SealedChunk chunk_
        -uint64 index_
        +Next(vector~uint8~& plaintext, bool& has_chunk) ErrorCode
    }
    class PlainReader {
        -ChunkReader& chunks_
        -IDecompressor& decompressor_
        -vector~uint8~ buffer_
        +Read(MutableByteView out, size_t& bytes_read) ErrorCode
    }
    class StagingGuard {
        -IFileSystem& fs_
        -wstring path_
        +destructor() xóa thư mục staging
    }

    Encryptor ..> ScanResult
    ScanResult *-- "1..*" ArchiveEntry
    Encryptor ..> ChunkWriter
    Encryptor ..> TempFileGuard
    ChunkWriter o-- IWriteStream
    ChunkWriter o-- IChunkCipher
    Decryptor ..> OpenedArchive
    Decryptor ..> PlainReader
    Decryptor ..> StagingGuard
    PlainReader o-- ChunkReader
    PlainReader o-- IDecompressor
    ChunkReader o-- IReadStream
    ChunkReader o-- IChunkCipher
    OpenedArchive *-- IReadStream
```

Ghi chú:
- **Luồng dữ liệu khi mã hóa:** entry record + dữ liệu file → `ICompressor::Feed` → `ChunkWriter::Append` → `IChunkCipher::Seal` → `IWriteStream::Write`. Giải mã đi ngược lại: `ChunkReader::Next` (`Open` = kiểm MAC rồi giải mã) → `IDecompressor::Decompress` → `PlainReader::Read`.
- `ChunkWriter` luôn giữ lại ít nhất 1 byte trong `pending_`, để chunk cuối (cờ `is_final`) không bao giờ rỗng.

### 4.8. Module lỗi và bộ dịch lỗi

`core/Error` không biết gì về Windows hay zlib. Mỗi thư viện ngoài có một hàm dịch lỗi riêng, đặt ở tầng được phép `#include` thư viện đó.

```mermaid
classDiagram
    class ErrorCode {
        <<enum, uint8>>
        kOk = 0
        kInvalidArgument
        kNotFound
        kInvalidData
        kAuthFailure
        kCryptoFailure
        kCompressionFailure
        kIoFailure
        kInternalError
    }
    class Error {
        <<module core/Error>>
        -thread_local LastError last
        +DefaultErrorMessage(ErrorCode) const char* (chuỗi hằng)
        +SetError(ErrorCode code) ErrorCode
        +SetError(ErrorCode code, string message) ErrorCode
        +LastErrorCode() ErrorCode
        +LastErrorMessage() string
        +ClearError() void
    }
    class LastError {
        <<struct>>
        +ErrorCode code
        +string message
    }
    class WinError {
        <<module platform/windows>>
        +SetWin32Error(ErrorCode code, string context, DWORD error) ErrorCode
        +SetNtStatusError(string context, NTSTATUS status) ErrorCode
    }
    class ZlibErrors {
        <<DeflateCodec.cpp>>
        -SetZlibError(ErrorCode code, char* operation, int zlib_rc) ErrorCode
    }
    class main_cpp {
        <<app>>
        -Fail(ErrorCode) int
        -ExitCodeOf(ErrorCode) int
    }

    Error *-- LastError
    Error ..> ErrorCode
    WinError ..> Error : SetError(code, msg + FormatMessage)
    ZlibErrors ..> Error : SetError(code, msg + zError)
    main_cpp ..> Error : LastErrorMessage()
```

| `ErrorCode` | Lời nhắn mặc định | Mã thoát |
| --- | --- | --- |
| `kOk` | Success | 0 |
| `kInvalidArgument` | Invalid argument | 1 |
| `kInvalidData`, `kCompressionFailure` | Invalid or damaged data / Compression failed | 2 |
| `kNotFound` | Not found | 3 |
| `kAuthFailure`, `kCryptoFailure` | Authentication failed… / Cryptographic operation failed | 4 |
| `kIoFailure` | Input/output error | 5 |
| `kInternalError` | Internal error (a bug in MiniWinrar) | 6 |

### 4.9. Tiện ích: byte view, secret, RAII handle

```mermaid
classDiagram
    class BasicByteView~T~ {
        -T* data_
        -size_t size_
        +data() T* (byte đầu)
        +size() size_t
        +empty() bool
        +begin() T* (iterator)
        +end() T* (iterator)
        +subspan(size_t offset, size_t count) BasicByteView
    }
    class ByteView {
        <<alias>>
        = BasicByteView of const uint8
    }
    class MutableByteView {
        <<alias>>
        = BasicByteView of uint8
    }
    class SecretBytes {
        <<move-only>>
        -vector~uint8~ bytes_
        +view() ByteView
        +mutable_view() MutableByteView
        +Truncate(size_t size) void
        +destructor() ghi đè 0 bằng SecureZero
    }
    class ByteWriter {
        -vector~uint8~ buffer_
        +U16(uint16 value) void
        +U32(uint32 value) void
        +U64(uint64 value) void
        +Bytes(ByteView) void
        +Take() vector~uint8~
    }
    class ByteReader {
        -ByteView data_
        -size_t offset_
        -bool ok_
        +U16() uint16
        +U32() uint32
        +U64() uint64
        +Bytes(size_t count) ByteView
        +ok() bool
        +remaining() size_t
    }
    class UniqueHandle~Traits~ {
        <<move-only, platform/windows>>
        -Pointer handle_
        +get() Pointer
        +valid() bool
        +Put() Pointer* (nhận handle mới)
        +Release() Pointer
        +Reset(Pointer) void
    }
    ByteView ..> BasicByteView~T~
    MutableByteView ..> BasicByteView~T~
    SecretBytes ..> MutableByteView
    ByteReader *-- ByteView
```

Các bản cụ thể của `UniqueHandle` (`platform/windows/WinHandles.h`):

| Alias | Traits | Giải phóng bằng |
| --- | --- | --- |
| `UniqueFile` | `FileHandleTraits` | `CloseHandle` |
| `UniqueFind` | `FindHandleTraits` | `FindClose` |
| `UniqueAlgorithm` | `AlgorithmHandleTraits` | `BCryptCloseAlgorithmProvider` |
| `UniqueKey` | `KeyHandleTraits` | `BCryptDestroyKey` |
| `UniqueHash` | `HashHandleTraits` | `BCryptDestroyHash` |
| `UniqueLocalMemory` | `LocalMemoryTraits` | `LocalFree` |

---

## 5. Sơ đồ tuần tự

### 5.1. `MiniWinrar encrypt`

Để sơ đồ gọn, các bước kiểm tra `ErrorCode` không được vẽ. Ở mỗi lời gọi, nếu kết quả khác `kOk` thì hàm trả mã đó ngay; khi ấy `TempFileGuard` xóa file `.tmp`.

```mermaid
sequenceDiagram
    autonumber
    actor U as Người dùng
    participant M as main.cpp
    participant KS as FolderKeyStore
    participant E as EncryptToMwr
    participant FS as IFileSystem
    participant R as IRandom
    participant PK as IPublicKey
    participant CS as ICipherSuite
    participant CC as ICompressionCodec
    participant W as ChunkWriter

    U->>M: MiniWinrar encrypt input --key ID
    M->>M: Options::Parse, FindCompression("deflate")
    M->>KS: FolderKeyStore::Open(root, fs, rsa, out)
    M->>E: EncryptToMwr(parts, settings, input, output, ID, result)
    E->>KS: LoadPublic(ID, key)
    KS-->>E: IPublicKey
    E->>FS: ScanInput: Stat, List (đệ quy)
    E->>R: Fill(session_key)
    E->>PK: Wrap(session_key, enc_session_key)
    E->>E: BuildHeader(header_info, header)
    E->>FS: Create(output.tmp, kReplace, out)
    Note over E,FS: TempFileGuard canh file .tmp
    E->>FS: out.Write(header)
    E->>CS: CreateCipher(session_key, header, cipher)
    E->>CC: CreateCompressor(compressor)
    loop mỗi entry
        E->>E: BuildEntryRecord(meta, record)
        E->>W: compressor.Feed(record) → Append
        opt entry là file
            loop mỗi khối đọc từ file
                E->>FS: OpenRead / Read
                E->>W: compressor.Feed(data) → Append
                W->>W: Seal(index, false, chunk) → Write
            end
        end
    end
    E->>W: compressor.Finish → Append, Finish()
    W->>W: Seal(index, true, chunk cuối) → Write
    E->>FS: out.Close()
    E->>FS: MoveReplace(output.tmp, output)
    Note over E: temp_guard.Keep()
    E-->>M: kOk + EncryptResult
    M-->>U: In tóm tắt, exit 0
```

### 5.2. `MiniWinrar decrypt`

Thứ tự này bảo đảm an toàn:

- Chunk được **kiểm MAC trước** khi giải mã.
- Mọi entry được ghi vào thư mục staging ẩn. Chỉ khi toàn bộ file đã qua kiểm tra thì kết quả mới được chuyển vào chỗ thật.

```mermaid
sequenceDiagram
    autonumber
    actor U as Người dùng
    participant M as main.cpp
    participant D as DecryptMwr
    participant FS as IFileSystem
    participant REG as AlgorithmRegistry
    participant KS as IKeyProvider
    participant SK as IPrivateKey
    participant CR as ChunkReader
    participant PR as PlainReader

    U->>M: MiniWinrar decrypt file.mwr --out dir
    M->>D: DecryptMwr(parts, path, out_dir, overwrite, result)
    D->>FS: OpenRead(path), Size
    D->>D: PeekHeaderSize, ParseHeader
    D->>REG: FindCipher / FindKeyWrap / FindCompression (ID trong Header)
    alt ID chưa đăng ký
        REG-->>D: nullptr
        D-->>M: SetError(kInvalidData, "Unsupported ...")
    end
    D->>KS: LoadPrivate(header.key_id, key)
    D->>SK: Unwrap(enc_session_key, session_key)
    D->>D: cipher_suite.CreateCipher(session_key, raw_header, cipher)
    D->>FS: EnsureDirectoryTree(root), EnsureDirectory(staging)
    Note over D,FS: StagingGuard xóa staging nếu có lỗi
    loop ForEachEntry
        D->>CR: Next(plaintext, has_chunk)
        CR->>CR: Open(index, is_final) kiểm MAC rồi giải mã
        D->>PR: Read entry record → ParseEntryRecord
        D->>D: ValidateEntryPath (chống path traversal)
        alt thư mục
            D->>FS: EnsureDirectoryTree(staging\\rel)
        else file
            D->>FS: Create(staging\\rel, kNew)
            D->>PR: Read dữ liệu → Write
            D->>FS: SetTimes
        end
    end
    D->>D: Kiểm tra: hết chunk, đủ EntryCount, không dư byte
    D->>FS: MoveIntoPlace: Move (hoặc MoveReplace nếu --overwrite)
    D->>FS: SetTimes thư mục (sâu nhất trước)
    D-->>M: kOk + ExtractResult (warnings)
    M-->>U: In tóm tắt, exit 0
```

### 5.3. Một lỗi đi từ thư viện ngoài tới mã thoát

Ví dụ: `MiniWinrar encrypt nothere.txt ...` gặp file không tồn tại.

```mermaid
sequenceDiagram
    autonumber
    participant M as main.cpp
    participant E as EncryptToMwr
    participant FS as Win32FileSystem
    participant API as Win32 API
    participant WE as WinError
    participant ER as core/Error

    M->>E: EncryptToMwr(...)
    E->>FS: Stat(input, meta)
    FS->>API: GetFileAttributesExW / CreateFileW
    API-->>FS: FALSE, GetLastError() = 2
    FS->>WE: SetWin32Error(kNotFound, "Cannot open '...'", 2)
    WE->>API: FormatMessageW(2)
    WE->>ER: SetError(kNotFound, "Cannot open '...' (Win32 error 2: The system cannot find the file specified.)")
    ER-->>WE: kNotFound
    WE-->>FS: kNotFound
    FS-->>E: kNotFound
    E-->>M: kNotFound (lời nhắn giữ nguyên trong thread_local)
    M->>ER: LastErrorMessage()
    M->>M: ExitCodeOf(kNotFound) = 3
    Note over M: stderr: "Error: Cannot open ..." — exit 3
```

Mỗi tầng chỉ **chuyển tiếp** mã lỗi (`if (rc != ErrorCode::kOk) { return rc; }`), không gọi `SetError` lần nữa, nên lời nhắn gốc không bị ghi đè.

---

## 6. Sơ đồ hoạt động: kiểm tra một entry khi giải mã

`ValidateEntryPath` chặn đường dẫn nguy hiểm **trước** khi ghi bất cứ thứ gì.

```mermaid
flowchart TD
    A([Entry record đã giải mã]) --> B{"Path là UTF-8 hợp lệ<br/>và không rỗng?"}
    B -- không --> X[["SetError(kInvalidData,<br/>'Unsafe entry path')"]]
    B -- có --> C["Tách theo '/' thành các đoạn"]
    C --> D{"Mỗi đoạn: khác rỗng, '.', '..',<br/>không có ký tự cấm, không là tên<br/>dành riêng (CON, NUL, COM1...)?"}
    D -- không --> X
    D -- có --> E{"Archive một file?"}
    E -- có --> F{"Là file và chỉ 1 đoạn?"}
    F -- không --> Y[["kInvalidData: unexpected entry"]]
    F -- có --> OK
    E -- không --> G{"index == 0?"}
    G -- có --> H{"Là thư mục và 1 đoạn?"}
    H -- không --> Z[["kInvalidData: first entry must be root folder"]]
    H -- có --> I["top_name = đoạn đầu"] --> OK
    G -- không --> J{"≥ 2 đoạn và đoạn đầu<br/>SameName(top_name)?"}
    J -- không --> Q[["kInvalidData: entry outside root"]]
    J -- có --> OK(["relative = Join(các đoạn) → kOk"])
```

---

## 7. Sơ đồ trạng thái

### 7.1. `ChunkWriter`

```mermaid
stateDiagram-v2
    [*] --> Collecting : tạo (pending rỗng, index 0)
    Collecting --> Collecting : Append(data)<br/>ghi các chunk đầy, giữ ≥ 1 byte
    Collecting --> Finished : Finish()<br/>Seal(is_final = true)
    Finished --> Finished : Finish() lần nữa (không làm gì)
    Finished --> Error : Append()<br/>kInternalError
    Collecting --> Error : lỗi Seal / Write
    Error --> [*]
    Finished --> [*]
```

### 7.2. File đầu ra khi mã hóa và giải mã

```mermaid
stateDiagram-v2
    state "Mã hóa" as Enc {
        [*] --> Tmp : Create(output.tmp)
        Tmp --> Tmp : ghi header + chunk
        Tmp --> Output : MoveReplace → Keep()
        Tmp --> Removed : lỗi → destructor TempFileGuard xóa .tmp
        Output --> [*]
        Removed --> [*]
    }
    state "Giải mã" as Dec {
        [*] --> Staging : EnsureDirectory(.mwr-extract-xxxx, ẩn)
        Staging --> Staging : ghi từng entry
        Staging --> Placed : mọi chunk + entry hợp lệ → MoveIntoPlace
        Staging --> Cleaned : lỗi bất kỳ → destructor StagingGuard RemoveTree
        Placed --> [*]
        Cleaned --> [*]
    }
```

Nhờ vậy lỗi giữa chừng (sai key, file bị sửa, hết dung lượng đĩa) không để lại file dở dang ở thư mục đích.

---

## 8. Bảng tra: sơ đồ ↔ file code

| Sơ đồ | File |
| --- | --- |
| §2, §3 | `MiniWinrar/app/main.cpp`, `MiniWinrar/MiniWinrar.vcxproj` |
| §4.1 | `MiniWinrar/core/FileSystem.h/.cpp`, `MiniWinrar/bricks/win32fs/Win32FileSystem.h/.cpp` |
| §4.2 | `MiniWinrar/core/Compression.h`, `MiniWinrar/bricks/zlib/DeflateCodec.*`, `MiniWinrar/bricks/store/StoreCodec.*` |
| §4.3 | `MiniWinrar/core/Crypto.h`, `MiniWinrar/bricks/cng/CngRandom.*`, `CngAesCbcHmac.*`, `CngRsa.*`, `CngCommon.*` |
| §4.4 | `MiniWinrar/core/KeyStore.h`, `MiniWinrar/bricks/folderkeystore/FolderKeyStore.*` |
| §4.5 | `MiniWinrar/core/Components.h/.cpp` |
| §4.6 | `MiniWinrar/core/FileFormat.h/.cpp`, `Metadata.h`, `Encryptor.h`, `Decryptor.h`, `KeyId.h` |
| §4.7, §5.1, §5.2, §6, §7 | `MiniWinrar/core/Encryptor.cpp`, `MiniWinrar/core/Decryptor.cpp` |
| §4.8, §5.3 | `MiniWinrar/core/Error.h/.cpp`, `MiniWinrar/platform/windows/WinError.*`, `MiniWinrar/bricks/zlib/DeflateCodec.cpp` |
| §4.9 | `MiniWinrar/core/Bytes.h/.cpp`, `MiniWinrar/platform/windows/WinHandles.h` |
