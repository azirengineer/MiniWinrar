# UML diagrams of `MiniWinrar`

English · [Tiếng Việt](../vi/UML.md) · [Documentation index](../README.md)

This document draws the code in `MiniWinrar/` in UML (Unified Modeling Language). The diagrams are written in [Mermaid](https://mermaid.js.org/); GitHub and VS Code (Markdown Preview Mermaid extension) render them directly.

The diagrams match the code as of TASK_ANALYSIS v2.1 (C++14, `ErrorCode` + module `core/Error`). Types are abbreviated: `wstring` is `std::wstring`, `unique_ptr~T~` is `std::unique_ptr<T>`, `&` is a reference. Out parameters come last in the parameter list.

## Contents

1. [UML notation used here](#1-uml-notation-used-here)
2. [Package diagram: layers and dependency direction](#2-package-diagram-layers-and-dependency-direction)
3. [Component diagram: assembly in `app/main.cpp`](#3-component-diagram-assembly-in-appmaincpp)
4. [Class diagrams](#4-class-diagrams)
   - 4.1 [File system](#41-file-system)
   - 4.2 [Compression](#42-compression)
   - 4.3 [Cryptography and keys](#43-cryptography-and-keys)
   - 4.4 [Key store](#44-key-store)
   - 4.5 [Algorithm registry and `Components`](#45-algorithm-registry-and-components)
   - 4.6 [Data structures](#46-data-structures)
   - 4.7 [Encryption / decryption pipeline (internal classes)](#47-encryption--decryption-pipeline-internal-classes)
   - 4.8 [Error module and error translators](#48-error-module-and-error-translators)
   - 4.9 [Utilities: byte views, secrets, RAII handles](#49-utilities-byte-views-secrets-raii-handles)
5. [Sequence diagrams](#5-sequence-diagrams)
   - 5.1 [`MiniWinrar encrypt`](#51-miniwinrar-encrypt)
   - 5.2 [`MiniWinrar decrypt`](#52-miniwinrar-decrypt)
   - 5.3 [An error travelling from an external library to the exit code](#53-an-error-travelling-from-an-external-library-to-the-exit-code)
6. [Activity diagram: checking an entry during decryption](#6-activity-diagram-checking-an-entry-during-decryption)
7. [State diagrams](#7-state-diagrams)
   - 7.1 [`ChunkWriter`](#71-chunkwriter)
   - 7.2 [Output file during encryption and decryption](#72-output-file-during-encryption-and-decryption)
8. [Lookup table: diagram ↔ code file](#8-lookup-table-diagram--code-file)

---

## 1. UML notation used here

| Notation | UML name | Meaning in C++ code |
| --- | --- | --- |
| `<<interface>>` | Interface | A class with only `virtual ... = 0` functions, e.g. `IFileSystem` |
| `A ..\|> B` (hollow arrow, dashed) | Realization | `class A : public B` where `B` is an interface |
| `A --\|> B` (hollow arrow, solid) | Generalization (inheritance) | `class A : public B` where `B` is a normal class or an extended interface |
| `A *-- B` (filled diamond) | Composition | `A` holds `B` as a member; `B` lives and dies with `A` |
| `A o-- B` (hollow diamond) | Aggregation | `A` holds a pointer / reference to `B` but does not own it |
| `A ..> B` (dashed arrow) | Dependency | `A` uses `B` (parameter, local variable, creates `B`) |
| `+` / `-` | Visibility | `public` / `private` |
| `<<struct>>`, `<<enum>>` | Stereotype | Notes the kind of type |
| Lifeline, message | Sequence diagram | Each column is an object; each arrow is a function call, in time order from top to bottom |

---

## 2. Package diagram: layers and dependency direction

An arrow `A --> B` means "A may `#include` B". No other include is allowed.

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
    subgraph CORE["core/ (standard C++ only)"]
        IF["Interfaces<br/>FileSystem, Compression, Crypto, KeyStore"]
        PIPE["Pipeline<br/>Encryptor, Decryptor, FileFormat"]
        UTIL["Utilities<br/>Error, Bytes, Utf8, Time, KeyId, Metadata, Components"]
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

| Package | May `#include` | May not `#include` |
| --- | --- | --- |
| `core/` | C++ standard library, `core/` | `windows.h`, `zlib.h`, any brick |
| `platform/windows/` | `core/`, Windows SDK | bricks |
| `bricks/win32fs`, `bricks/cng` | `core/`, `platform/windows/` | other bricks, `zlib.h` |
| `bricks/zlib` | `core/`, `zlib.h` | Windows SDK, other bricks |
| `bricks/store`, `bricks/folderkeystore` | `core/` only | everything else |
| `app/` | everything | — |

---

## 3. Component diagram: assembly in `app/main.cpp`

`struct Bricks` holds (composition) every brick. `Assemble()` registers the algorithms in the `AlgorithmRegistry`. Each command creates a `FolderKeyStore`, then gathers references into `Components` to pass to the pipeline. The pipeline only sees interfaces.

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

    main_cpp *-- Bricks : static, lives until exit
    main_cpp ..> Options
    main_cpp ..> FolderKeyStore : created per command
    main_cpp ..> Components : creates
    main_cpp ..> EncryptSettings : creates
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

## 4. Class diagrams

### 4.1. File system

`Win32FileSystem` is the only brick that calls the Win32 file API. The read/write streams are internal classes of `Win32FileSystem.cpp`; outside code only sees `IReadStream` / `IWriteStream` through `unique_ptr`.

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
    Win32FileSystem ..> Win32ReadStream : OpenRead() creates
    Win32FileSystem ..> Win32WriteStream : Create() creates
    IFileSystem ..> CreateMode
    IFileSystem ..> DirectoryEntry
    IFileSystem ..> FileMetadata
    FileSystemHelpers ..> IFileSystem
    FileSystemHelpers ..> IReadStream
```

### 4.2. Compression

Each codec (`ICompressionCodec`) is a factory: it creates a new compressor or decompressor for every `.mwr` file. `id()` is the `CompressionAlgo` byte in the Header.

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
    DeflateCodec ..> DeflateCompressor : creates
    DeflateCodec ..> InflateDecompressor : creates
    StoreCodec ..> StoreCompressor : creates
    StoreCodec ..> StoreDecompressor : creates
```

### 4.3. Cryptography and keys

There are two groups of algorithms:

- **Cipher suite**: encrypts each chunk with the session key. `ICipherSuite` → `IChunkCipher`, `id()` = the `SymAlgo` byte.
- **Key wrap**: uses an RSA pair to wrap the session key into the Header. `IKeyFactory` → `IPublicKey` / `IPrivateKey`, `id()` = the `KeyWrapAlgo` byte.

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
    ICipherSuite ..> IChunkCipher : creates
    IChunkCipher ..> SealedChunk
    IKeyFactory ..> IPublicKey : creates
    IKeyFactory ..> IPrivateKey : creates
    CngAesCbcHmacSuite ..> AesCbcHmacCipher : creates
    CngRsaKeyFactory ..> RsaPublicKey : creates
    CngRsaKeyFactory ..> RsaPrivateKey : creates
```

Notes:
- `AesCbcHmacCipher` splits the 64-byte session key into EncKey (AES-256) and MacKey (HMAC-SHA256). The MAC covers the Header, the chunk index and the final-chunk flag, so reordered or truncated chunks are detected.
- Shared CNG helpers (`OpenAlgorithm`, `SystemRandom`, `Sha256`, `CheckLength`) live in `bricks/cng/CngCommon`.

### 4.4. Key store

The pipeline only needs to **get** keys, so it depends only on `IKeyProvider`. The `MiniWinrar keys ...` commands need management operations too, so they use `IKeyStore`, which extends `IKeyProvider`.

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

On disk each key is a folder: `<root>\<keyid>\public.pem`, `private.pem` (only for your own key pairs) and `key.info`.

### 4.5. Algorithm registry and `Components`

`AlgorithmRegistry` holds pointers (aggregation) to the registered bricks. During decryption it looks up the 3 ID bytes from the Header to find the matching bricks.

```mermaid
classDiagram
    class AlgorithmRegistry {
        -vector~ICompressionCodec*~ compressions_
        -vector~ICipherSuite*~ ciphers_
        -vector~IKeyFactory*~ key_wraps_
        +Add(ICompressionCodec&) ErrorCode
        +Add(ICipherSuite&) ErrorCode
        +Add(IKeyFactory&) ErrorCode
        +FindCompression(uint8 id) ICompressionCodec* (null if none)
        +FindCompression(string name) ICompressionCodec* (null if none)
        +FindCipher(uint8 id) ICipherSuite* (null if none)
        +FindKeyWrap(uint8 id) IKeyFactory* (null if none)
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

`Add()` returns `kInvalidArgument` if an ID or name is already registered.

### 4.6. Data structures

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
    FileFormat ..> HeaderInfo : reads / writes
    FileFormat ..> FileMetadata : reads / writes
```

Byte layout of the Header and entry record: see [FORMAT_SPEC.md](FORMAT_SPEC.md).

### 4.7. Encryption / decryption pipeline (internal classes)

These classes are defined only in `Encryptor.cpp` / `Decryptor.cpp` and appear in no header, so other files cannot use them. Their helper functions are declared `static` (visible only in that file). Outside code only sees `EncryptToMwr`, `DecryptMwr`, `ReadArchiveInfo` and `ValidateEntryPath`.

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
        +destructor() deletes the .tmp file unless Keep()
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
        +destructor() deletes the staging folder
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

Notes:
- **Data flow during encryption:** entry record + file data → `ICompressor::Feed` → `ChunkWriter::Append` → `IChunkCipher::Seal` → `IWriteStream::Write`. Decryption runs the other way: `ChunkReader::Next` (`Open` = check the MAC, then decrypt) → `IDecompressor::Decompress` → `PlainReader::Read`.
- `ChunkWriter` always keeps at least 1 byte in `pending_`, so the final chunk (`is_final` flag) is never empty.

### 4.8. Error module and error translators

`core/Error` knows nothing about Windows or zlib. Each external library has its own translator, placed in the layer allowed to `#include` that library.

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
        +DefaultErrorMessage(ErrorCode) const char* (string literal)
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

| `ErrorCode` | Default message | Exit code |
| --- | --- | --- |
| `kOk` | Success | 0 |
| `kInvalidArgument` | Invalid argument | 1 |
| `kInvalidData`, `kCompressionFailure` | Invalid or damaged data / Compression failed | 2 |
| `kNotFound` | Not found | 3 |
| `kAuthFailure`, `kCryptoFailure` | Authentication failed… / Cryptographic operation failed | 4 |
| `kIoFailure` | Input/output error | 5 |
| `kInternalError` | Internal error (a bug in MiniWinrar) | 6 |

### 4.9. Utilities: byte views, secrets, RAII handles

```mermaid
classDiagram
    class BasicByteView~T~ {
        -T* data_
        -size_t size_
        +data() T* (first byte)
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
        +destructor() wipes with SecureZero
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
        +Put() Pointer* (receives a new handle)
        +Release() Pointer
        +Reset(Pointer) void
    }
    ByteView ..> BasicByteView~T~
    MutableByteView ..> BasicByteView~T~
    SecretBytes ..> MutableByteView
    ByteReader *-- ByteView
```

Concrete `UniqueHandle` types (`platform/windows/WinHandles.h`):

| Alias | Traits | Released with |
| --- | --- | --- |
| `UniqueFile` | `FileHandleTraits` | `CloseHandle` |
| `UniqueFind` | `FindHandleTraits` | `FindClose` |
| `UniqueAlgorithm` | `AlgorithmHandleTraits` | `BCryptCloseAlgorithmProvider` |
| `UniqueKey` | `KeyHandleTraits` | `BCryptDestroyKey` |
| `UniqueHash` | `HashHandleTraits` | `BCryptDestroyHash` |
| `UniqueLocalMemory` | `LocalMemoryTraits` | `LocalFree` |

---

## 5. Sequence diagrams

### 5.1. `MiniWinrar encrypt`

To keep the diagram short, the `ErrorCode` checks are not drawn. After every call, a result other than `kOk` is returned immediately; `TempFileGuard` then deletes the `.tmp` file.

```mermaid
sequenceDiagram
    autonumber
    actor U as User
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
    E->>FS: ScanInput: Stat, List (recursive)
    E->>R: Fill(session_key)
    E->>PK: Wrap(session_key, enc_session_key)
    E->>E: BuildHeader(header_info, header)
    E->>FS: Create(output.tmp, kReplace, out)
    Note over E,FS: TempFileGuard watches the .tmp file
    E->>FS: out.Write(header)
    E->>CS: CreateCipher(session_key, header, cipher)
    E->>CC: CreateCompressor(compressor)
    loop each entry
        E->>E: BuildEntryRecord(meta, record)
        E->>W: compressor.Feed(record) → Append
        opt entry is a file
            loop each block read from the file
                E->>FS: OpenRead / Read
                E->>W: compressor.Feed(data) → Append
                W->>W: Seal(index, false, chunk) → Write
            end
        end
    end
    E->>W: compressor.Finish → Append, Finish()
    W->>W: Seal(index, true, last chunk) → Write
    E->>FS: out.Close()
    E->>FS: MoveReplace(output.tmp, output)
    Note over E: temp_guard.Keep()
    E-->>M: kOk + EncryptResult
    M-->>U: Print summary, exit 0
```

### 5.2. `MiniWinrar decrypt`

This order keeps things safe:

- Each chunk's **MAC is checked before** it is decrypted.
- Every entry is written into a hidden staging folder. Only when the whole file has passed every check is the result moved into place.

```mermaid
sequenceDiagram
    autonumber
    actor U as User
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
    D->>REG: FindCipher / FindKeyWrap / FindCompression (IDs in the Header)
    alt ID not registered
        REG-->>D: nullptr
        D-->>M: SetError(kInvalidData, "Unsupported ...")
    end
    D->>KS: LoadPrivate(header.key_id, key)
    D->>SK: Unwrap(enc_session_key, session_key)
    D->>D: cipher_suite.CreateCipher(session_key, raw_header, cipher)
    D->>FS: EnsureDirectoryTree(root), EnsureDirectory(staging)
    Note over D,FS: StagingGuard deletes staging on error
    loop ForEachEntry
        D->>CR: Next(plaintext, has_chunk)
        CR->>CR: Open(index, is_final) checks the MAC, then decrypts
        D->>PR: Read entry record → ParseEntryRecord
        D->>D: ValidateEntryPath (blocks path traversal)
        alt folder
            D->>FS: EnsureDirectoryTree(staging\\rel)
        else file
            D->>FS: Create(staging\\rel, kNew)
            D->>PR: Read data → Write
            D->>FS: SetTimes
        end
    end
    D->>D: Check: no chunks left, EntryCount reached, no extra bytes
    D->>FS: MoveIntoPlace: Move (or MoveReplace with --overwrite)
    D->>FS: SetTimes on folders (deepest first)
    D-->>M: kOk + ExtractResult (warnings)
    M-->>U: Print summary, exit 0
```

### 5.3. An error travelling from an external library to the exit code

Example: `MiniWinrar encrypt nothere.txt ...` hits a missing file.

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
    E-->>M: kNotFound (message kept in thread_local)
    M->>ER: LastErrorMessage()
    M->>M: ExitCodeOf(kNotFound) = 3
    Note over M: stderr: "Error: Cannot open ..." — exit 3
```

Each layer only **forwards** the error code (`if (rc != ErrorCode::kOk) { return rc; }`) without calling `SetError` again, so the original message is not overwritten.

---

## 6. Activity diagram: checking an entry during decryption

`ValidateEntryPath` blocks dangerous paths **before** anything is written.

```mermaid
flowchart TD
    A([Decrypted entry record]) --> B{"Path is valid UTF-8<br/>and not empty?"}
    B -- no --> X[["SetError(kInvalidData,<br/>'Unsafe entry path')"]]
    B -- yes --> C["Split at '/' into segments"]
    C --> D{"Each segment: not empty, '.', '..',<br/>no forbidden characters, not a<br/>reserved name (CON, NUL, COM1...)?"}
    D -- no --> X
    D -- yes --> E{"Single-file archive?"}
    E -- yes --> F{"A file with 1 segment?"}
    F -- no --> Y[["kInvalidData: unexpected entry"]]
    F -- yes --> OK
    E -- no --> G{"index == 0?"}
    G -- yes --> H{"A folder with 1 segment?"}
    H -- no --> Z[["kInvalidData: first entry must be root folder"]]
    H -- yes --> I["top_name = first segment"] --> OK
    G -- no --> J{"≥ 2 segments and first segment<br/>SameName(top_name)?"}
    J -- no --> Q[["kInvalidData: entry outside root"]]
    J -- yes --> OK(["relative = Join(segments) → kOk"])
```

---

## 7. State diagrams

### 7.1. `ChunkWriter`

```mermaid
stateDiagram-v2
    [*] --> Collecting : created (pending empty, index 0)
    Collecting --> Collecting : Append(data)<br/>writes full chunks, keeps ≥ 1 byte
    Collecting --> Finished : Finish()<br/>Seal(is_final = true)
    Finished --> Finished : Finish() again (no-op)
    Finished --> Error : Append()<br/>kInternalError
    Collecting --> Error : Seal / Write error
    Error --> [*]
    Finished --> [*]
```

### 7.2. Output file during encryption and decryption

```mermaid
stateDiagram-v2
    state "Encryption" as Enc {
        [*] --> Tmp : Create(output.tmp)
        Tmp --> Tmp : write header + chunks
        Tmp --> Output : MoveReplace → Keep()
        Tmp --> Removed : error → TempFileGuard destructor deletes .tmp
        Output --> [*]
        Removed --> [*]
    }
    state "Decryption" as Dec {
        [*] --> Staging : EnsureDirectory(.mwr-extract-xxxx, hidden)
        Staging --> Staging : write each entry
        Staging --> Placed : all chunks + entries valid → MoveIntoPlace
        Staging --> Cleaned : any error → StagingGuard destructor RemoveTree
        Placed --> [*]
        Cleaned --> [*]
    }
```

So a failure half-way (wrong key, modified file, disk full) leaves no partial files in the target folder.

---

## 8. Lookup table: diagram ↔ code file

| Diagram | File |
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
